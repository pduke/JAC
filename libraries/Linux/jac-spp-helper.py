#!/usr/bin/python3
# JAC - JSON Automation Console | Paul Duke | SPDX-License-Identifier: MIT
# Linux-only BlueZ service registration and pairing. Never handles JSON.
import array
import os
import signal
import socket
import sys

try:
    import dbus
    import dbus.service
    from dbus.mainloop.glib import DBusGMainLoop
    from gi.repository import GLib
except ImportError:
    sys.stderr.write('Bluetooth SPP requires python3-dbus and python3-gi on the target.\n')
    sys.exit(1)

BLUEZ = 'org.bluez'
PROPS = 'org.freedesktop.DBus.Properties'
SPP = '00001101-0000-1000-8000-00805f9b34fb'
PROFILE = '/org/jac/SerialPort'
AGENT = '/org/jac/HeadlessPairing'


class Rejected(dbus.DBusException):
    _dbus_error_name = 'org.bluez.Error.Rejected'


class Canceled(dbus.DBusException):
    _dbus_error_name = 'org.bluez.Error.Canceled'


class Service(dbus.service.Object):
    def __init__(self, owner):
        super().__init__(owner.bus, PROFILE)
        self.owner = owner

    @dbus.service.method('org.bluez.Profile1', in_signature='', out_signature='', sender_keyword='sender')
    def Release(self, sender=None):
        self.owner.check_sender(sender)
        self.owner.registered = False
        self.owner.loop.quit()

    @dbus.service.method('org.bluez.Profile1', in_signature='oha{sv}', out_signature='', sender_keyword='sender')
    def NewConnection(self, device, fd, properties, sender=None):
        # Take ownership even if the request is rejected.
        stream = fd.take()
        try:
            self.owner.check_sender(sender)
            if self.owner.peer is not None or not self.owner.paired(device):
                raise Rejected('Only one previously paired peer may connect')
            rights = array.array('i', [stream])
            if self.owner.control.sendmsg([b'C'], [(socket.SOL_SOCKET, socket.SCM_RIGHTS, rights)]) != 1:
                raise Rejected('Cannot deliver RFCOMM connection')
            self.owner.peer = str(device)
            print('SPP connected:', device, file=sys.stderr, flush=True)
        except (OSError, dbus.DBusException) as error:
            raise Rejected(str(error)) from error
        finally:
            os.close(stream)

    @dbus.service.method('org.bluez.Profile1', in_signature='o', out_signature='',
                         async_callbacks=('reply', 'error'), sender_keyword='sender')
    def RequestDisconnection(self, device, reply, error, sender=None):
        self.owner.check_sender(sender)
        if self.owner.peer != str(device):
            reply()
            return
        if self.owner.disconnect_reply is not None:
            error(Rejected('Disconnect already pending'))
            return
        try:
            self.owner.control.send(b'D')
        except OSError as exc:
            error(Rejected(str(exc)))
            return
        self.owner.disconnect_reply = (reply, error)
        self.owner.disconnect_timer = GLib.timeout_add_seconds(3, self.owner.disconnect_timeout)


class PairAgent(dbus.service.Object):
    def __init__(self, owner):
        super().__init__(owner.bus, AGENT)
        self.owner = owner

    @dbus.service.method('org.bluez.Agent1', in_signature='', out_signature='', sender_keyword='sender')
    def Release(self, sender=None):
        self.owner.check_sender(sender)
        self.owner.agent_registered = False
        self.owner.loop.quit()

    @dbus.service.method('org.bluez.Agent1', in_signature='', out_signature='', sender_keyword='sender')
    def Cancel(self, sender=None):
        self.owner.check_sender(sender)
        print('Pairing cancelled; retry from JAC.', file=sys.stderr, flush=True)

    @dbus.service.method('org.bluez.Agent1', in_signature='ou', out_signature='',
                         async_callbacks=('reply', 'error'), sender_keyword='sender')
    def RequestConfirmation(self, device, passkey, reply, error, sender=None):
        self.owner.check_sender(sender)
        if (not self.owner.pairing
                or not str(device).startswith(self.owner.adapter + '/dev_')):
            error(Rejected('Pairing unavailable for this adapter'))
            return
        reply()
        print(f'Pairing {device}: automatically accepted passkey {int(passkey):06d}.',
              file=sys.stderr, flush=True)

    @dbus.service.method('org.bluez.Agent1', in_signature='o', out_signature='', sender_keyword='sender')
    def RequestAuthorization(self, device, sender=None):
        self.owner.check_sender(sender)
        if (not self.owner.pairing
                or not str(device).startswith(self.owner.adapter + '/dev_')):
            raise Rejected('Pairing unavailable for this adapter')
        print(f'Pairing {device}: automatically authorized.', file=sys.stderr, flush=True)

    @dbus.service.method('org.bluez.Agent1', in_signature='os', out_signature='', sender_keyword='sender')
    def AuthorizeService(self, device, uuid, sender=None):
        self.owner.check_sender(sender)
        if str(uuid).lower() != SPP or not self.owner.paired(device):
            raise Rejected('Only paired SPP peers are authorized')



class Owner:
    def __init__(self, control):
        DBusGMainLoop(set_as_default=True)
        self.control = control
        self.loop = GLib.MainLoop()
        self.bus = dbus.SystemBus(private=True)
        self.bluez = self.bus.get_name_owner(BLUEZ)
        self.manager = dbus.Interface(self.bus.get_object(BLUEZ, '/org/bluez'), 'org.bluez.ProfileManager1')
        self.agent_manager = dbus.Interface(self.bus.get_object(BLUEZ, '/org/bluez'), 'org.bluez.AgentManager1')
        self.service = Service(self)
        self.registered = False
        self.agent = None
        self.agent_registered = False
        self.adapter = None
        self.original = {}
        self.pairing = False
        self.peer = None
        self.disconnect_reply = None
        self.disconnect_timer = 0
        self.bus.add_signal_receiver(self.name_changed, signal_name='NameOwnerChanged',
                                     dbus_interface='org.freedesktop.DBus', bus_name='org.freedesktop.DBus',
                                     arg0=BLUEZ)

    def check_sender(self, sender):
        if sender != self.bluez:
            raise Rejected('Unexpected D-Bus sender')

    def paired(self, device):
        props = dbus.Interface(self.bus.get_object(BLUEZ, device), PROPS)
        return bool(props.Get('org.bluez.Device1', 'Paired', timeout=3))

    def start(self):
        objects = dbus.Interface(self.bus.get_object(BLUEZ, '/'), 'org.freedesktop.DBus.ObjectManager').GetManagedObjects(timeout=5)
        powered = sorted(str(path) for path, interfaces in objects.items()
                         if interfaces.get('org.bluez.Adapter1', {}).get('Powered', False))
        if not powered:
            raise RuntimeError('No powered Bluetooth adapter')
        self.manager.RegisterProfile(PROFILE, SPP, {
            'Name': dbus.String('JAC Serial Port'), 'Role': dbus.String('server'),
            'RequireAuthentication': dbus.Boolean(True),
            # Paired device policy is checked in NewConnection. No automatic
            # trust is granted; no service-level prompt for known peers.
            'RequireAuthorization': dbus.Boolean(False),
        }, timeout=5)
        self.registered = True
        if len(powered) != 1:
            raise RuntimeError('Bluetooth SPP requires exactly one powered adapter')
        self.adapter = powered[0]
        props = dbus.Interface(self.bus.get_object(BLUEZ, self.adapter), PROPS)
        current = objects[self.adapter]['org.bluez.Adapter1']
        self.original = {key: current[key] for key in ('Discoverable', 'Pairable', 'DiscoverableTimeout', 'PairableTimeout')}
        self.agent = PairAgent(self)
        self.agent_manager.RegisterAgent(AGENT, 'DisplayYesNo', timeout=5)
        self.agent_registered = True
        # Incoming pairing uses BlueZ's default agent while JAC runs.
        self.agent_manager.RequestDefaultAgent(AGENT, timeout=5)
        self.pairing = True
        props.Set('org.bluez.Adapter1', 'DiscoverableTimeout', dbus.UInt32(0), timeout=3)
        props.Set('org.bluez.Adapter1', 'PairableTimeout', dbus.UInt32(0), timeout=3)
        props.Set('org.bluez.Adapter1', 'Pairable', dbus.Boolean(True), timeout=3)
        props.Set('org.bluez.Adapter1', 'Discoverable', dbus.Boolean(True), timeout=3)
        print('SPP pairing enabled; incoming pairing is automatically accepted.',
              file=sys.stderr, flush=True)
        self.control.send(b'R')
        self.control.setblocking(False)
        GLib.io_add_watch(self.control.fileno(), GLib.IO_IN | GLib.IO_HUP | GLib.IO_ERR, self.control_ready)
        for sig in (signal.SIGINT, signal.SIGTERM):
            GLib.unix_signal_add(GLib.PRIORITY_DEFAULT, sig, self.stop)

    def control_ready(self, source, condition):
        if condition & (GLib.IO_HUP | GLib.IO_ERR):
            self.loop.quit()
            return False
        try:
            command = self.control.recv(1)
        except BlockingIOError:
            return True
        if command != b'X':
            self.loop.quit()
            return False
        self.peer = None
        if self.disconnect_timer:
            GLib.source_remove(self.disconnect_timer)
            self.disconnect_timer = 0
        if self.disconnect_reply:
            reply, _ = self.disconnect_reply
            self.disconnect_reply = None
            reply()
        print('SPP disconnected; waiting for a new connection.', file=sys.stderr, flush=True)
        return True

    def disconnect_timeout(self):
        self.disconnect_timer = 0
        if self.disconnect_reply:
            _, error = self.disconnect_reply
            self.disconnect_reply = None
            error(Canceled('Application did not acknowledge disconnect'))
        return False

    def end_pairing(self):
        self.pairing = False
        if self.original:
            # Restore adapter settings rather than leaving an indefinitely
            # discoverable headless device behind. Do not change Powered.
            props = dbus.Interface(self.bus.get_object(BLUEZ, self.adapter), PROPS)
            for key in ('Discoverable', 'Pairable', 'DiscoverableTimeout', 'PairableTimeout'):
                try:
                    props.Set('org.bluez.Adapter1', key, self.original[key], timeout=2)
                except dbus.DBusException as error:
                    print(f'Could not restore {key}: {error}', file=sys.stderr, flush=True)
            self.original.clear()
        if self.agent_registered:
            self.agent_registered = False
            try:
                self.agent_manager.UnregisterAgent(AGENT, timeout=2)
            except dbus.DBusException:
                pass
        if self.agent:
            self.agent.remove_from_connection()
            self.agent = None
        return False

    def name_changed(self, name, old, new):
        if new != self.bluez:
            self.loop.quit()

    def stop(self):
        self.loop.quit()
        return False

    def close(self):
        self.end_pairing()
        if self.registered:
            try:
                self.manager.UnregisterProfile(PROFILE, timeout=2)
            except dbus.DBusException:
                pass
        self.bus.close()
        self.control.close()


def main():
    if len(sys.argv) != 2:
        return 2
    control = socket.socket(fileno=int(sys.argv[1]))
    owner = None
    try:
        owner = Owner(control)
        owner.start()
        owner.loop.run()
        return 0
    except Exception as error:
        print(f'Bluetooth SPP: {error}', file=sys.stderr, flush=True)
        try:
            control.send(b'E')
        except OSError:
            pass
        return 1
    finally:
        if owner:
            owner.close()
        else:
            control.close()


if __name__ == '__main__':
    sys.exit(main())
