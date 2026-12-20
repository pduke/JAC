# JAC Android — Bluetooth Classic SPP

Development update 09 adds the first native Bluetooth transport, using the
existing Linux and AVR clients unchanged. The first physical hardware
acceptance passed on December 19, 2026. USB
serial, BLE and an in-app discovery/pairing interface are not part of this
increment.

## Architecture

Android is the outgoing RFCOMM connector. Select a paired device by its
Bluetooth address; Android resolves the standard Serial Port Profile UUID
`00001101-0000-1000-8000-00805F9B34FB` through its native SDP/RFCOMM APIs.
JAC uses `BluetoothDevice.createRfcommSocketToServiceRecord`; no reflection,
channel-number entry, insecure fallback, virtual TTY or baud rate is used
by the Android console. Pairing and discovery of new devices are handled
by Android's Bluetooth settings. List selection includes paired Classic,
dual-mode and unknown-type devices (not LE-only devices); a listing is not
a guarantee that the peer provides SPP.

On Android 12/API 31 and later, JAC asks for Nearby devices permissions
(CONNECT and SCAN) when the operator selects a paired device or connects.
SCAN permits cancelling any ongoing system discovery before connecting;
this increment does not scan for location or request location permission.
Earlier supported versions use the legacy Bluetooth permissions. Bluetooth
hardware is optional; TCP is available without it. No permissions are
requested merely to use TCP.

The existing independent Session worker still owns protocol framing,
CONNECT/DATETIME, screen state, ACTION replies, diagnostic logging and
five-second reconnect policy. Bluetooth sockets expose blocking streams.
A Java-only bridge performs blocking connect/read and write on separate
daemon threads, supplies nonblocking byte progress to Session, bounds
receive buffering to sixteen 4096-byte chunks plus in-flight chunks,
and permits only one outstanding write of up to 4096 bytes. Write progress
is acknowledged only after the stream accepts and flushes the bytes.
The worker checks for cancellation and a 20-second connect deadline;
closing the socket aborts blocking operations. Manual disconnect uses the
existing best-effort 250 ms output drain. Peer receipt is not guaranteed.
Actual link loss is handled like TCP loss; no special sleep behavior is
introduced.

Android APIs: [RFCOMM connection](https://developer.android.com/reference/android/bluetooth/BluetoothDevice#createRfcommSocketToServiceRecord(java.util.UUID)),
[BluetoothSocket](https://developer.android.com/reference/android/bluetooth/BluetoothSocket),
[Bluetooth permissions](https://developer.android.com/develop/connectivity/bluetooth/bt-permissions).

## First physical test

On a Linux peer with the current JAC development library and its SPP helper
installed, run the existing calculator from its directory:

```bash
cd ~/Documents/WebSites/gethub/JAC/libraries/Linux/examples/jcalc-linux &&
./jcalc-linux --bluetooth
```

On a Raspberry Pi where the executable and helper have been copied to the
home directory, use instead:

```bash
cd "$HOME" &&
./jcalc-linux --bluetooth
```

The Linux peer needs a powered Bluetooth controller, BlueZ, and the existing
Python D-Bus/GI helper dependencies. See the
[Linux SPP setup and prerequisites](../../libraries/Linux/README.md#standard-bluetooth-spp).
The headless helper automatically accepts pairing while the application is
running; use an appropriate trusted test environment and stop the client
when finished. Do not start a manual RFCOMM listener.

1. In JAC's Connection / Device page select Bluetooth as the transport.
2. Tap Bluetooth settings; enable Bluetooth and pair with the Linux host
   while the calculator is running. Confirm pairing on the phone when
   prompted, then return to JAC.
3. Tap Select paired device, allow nearby-device access, and select the
   Linux host. Keep JSON mode Compact for a normal Linux package.
4. Tap Connect with automatic reconnect initially disabled. Expect the
   normal CONNECT/DATETIME exchange and calculator UI. Use the log to
   inspect transport failure details if connection fails.
5. Test arithmetic, Easy as π, Info, manual disconnect/reconnect and
   preserved calculator state. Close and reopen JAC, verify the saved
   transport and device. Repeat with auto reconnect and client restart.
6. Disable Bluetooth during a connection; verify recovery and cancellation.
   Regress TCP/IP, including saved host/port, without Bluetooth permission.
7. With navigation collapsed and auto reconnect disabled, disconnect;
   reconnect directly from Diagnostics and verify the application page
   reappears without expanding navigation. Test both Connect buttons.
8. Repeat against Pi 4, Pi Zero W, i5 and the AVR calculator with an HC-05 or HC-06
   SPP bridge (correct UART logic levels and baud configured).
   Pico 2 W and Classic-capable ESP32 native wireless client work is separate.

## Verification

Host tests exercise the same session over nonblocking TCP and over real
blocking loopback TCP streams, including both wire modes, reconnect and
operator actions. The bridge also has deterministic tests for bounded
chunks, blocked writes, write failure, receive ordering, EOF, connect
timeout and cancellation. No simulated test verifies actual RFCOMM,
Android permission UI or discoverability; these require the physical
phone and supported Bluetooth peer. On December 19, 830 host checks
passed (439 protocol, 51 screen, 316 TCP/stream/session, 24 bridge).
The host compiler used Java 17 source/target settings on OpenJDK 21;
the normal project scripts retain their Java 17 release checks. The
pinned Android SDK build and deployment were subsequently exercised by
the operator on the OnePlus. See the physical observations below.

## Physical Android Bluetooth demonstrations — December 19, 2026

The operator connected the native Android console (update 09) running on
the OnePlus 11, Android 16/API 36, to four separate physical calculator
clients. Basic SPP connection and calculator operation were reported
successful on all four. The existing protocol and client source did not
change; the AVR was rebuilt to match its bridge's UART rate.

| Client | SPP implementation | Observed result |
| --- | --- | --- |
| Raspberry Pi 4 (pi4-3) | Onboard Bluetooth, Linux BlueZ and JAC SPP helper | Passed; recovered an initially unpowered/busy controller |
| Raspberry Pi Zero W | Onboard Bluetooth, Linux BlueZ and JAC SPP helper | Passed |
| Intel i5-12600K (Debian 12) | USB Bluetooth adapter, Linux BlueZ and JAC SPP helper | Passed after toggling the cranky adapter off and back on |
| ATmega328P (16 MHz) | JY-MCU HC-06 UART-to-SPP bridge, Linvor V1.5 | Passed at 115200 baud, Compact JSON |

On pi4-3 the operator initially received “No powered Bluetooth adapter”
and BlueZ reported Busy when trying to power it on. After unblocking
Bluetooth and restarting its service, powering on succeeded. The
calculator then connected. Diagnostic and recovery commands, run on the
Pi (do not restart Bluetooth while another needed Bluetooth session is
active):

```bash
cd "$HOME" &&
sudo rfkill unblock bluetooth &&
sudo systemctl restart bluetooth &&
sleep 3 &&
bluetoothctl power on &&
bluetoothctl show
```

On the tested OnePlus, after one initial irregular disconnect observation,
the Bluetooth calculator session was repeatedly available when returning
from another app or after phone sleep. This is an operator observation,
not a guarantee that Android always preserves Bluetooth in the
background. Earlier TCP sleep testing had observed a real disconnect
and normal recovery by handshake. No sleep-specific code was added for
either transport.

Detailed disconnect/cancellation, automatic reconnect after client restart,
simultaneous transport selection/persistence, permission denial, and broader
device/Android version regression remain open unless explicitly recorded
as completed. The new Diagnostics connection shortcut is implemented but
its full collapsed-navigation acceptance sequence has not been recorded
separately. Do not infer statistical reliability from these demonstrations.

## AVR with HC-06

Unlike the Linux client, the AVR does not run a Bluetooth stack: the
HC-06 provides a transparent serial byte stream. The Android connector
uses the same standard SPP UUID; its device selection requires no AVR
Bluetooth-specific protocol or code.

The module in the successful demonstration identified itself on UART as
`OKlinvorV1.5` in response to `AT+VERSION`, initially at 9600 baud.
For configuration use a 3.3 V logic USB-to-TTL adapter, common ground,
and the breakout's specified supply. The JY-MCU board is marked
3.6–6 V supply and 3.3 V logic. Do not feed 5 V into its UART inputs.
Disconnect the MCU and any active Bluetooth link during configuration.

CuteCom worked with 8 data bits, no parity, one stop bit, no flow control,
no line ending and zero character delay. Enter each entire command at
9600 baud:

```text
AT+VERSION
AT+NAMEJAC-BM328
AT+BAUD8
```

The last command sets the Linvor HC-06 to 115200 baud immediately; reopen
the serial port at 115200 and verify `AT` returns `OK`. Other
Bluetooth module firmware variants may use different AT commands.
See the [HC-06 manufacturer's command reference](https://www.wavesen.com/mysys/db_picture/news3/2015121885021101.pdf).
The ordinary HC-06 is already a peripheral/acceptor and the module must
not be connected to a Bluetooth peer when sending its AT commands.

For a 5 V AVR, a 1 kΩ series resistor from AVR TXD to module RXD with
2 kΩ from module RXD to ground makes a nominal 3.33 V divider. The module's
3.3 V TXD can normally drive the AVR RXD directly; use suitable level
translation if the actual voltage/logic requirements differ. Connect
grounds and avoid driving the UART simultaneously from the USB adapter.
Use only a breakout rated for the supply voltage; KEY and STATE are
not required for JAC.

The operator built the 16 MHz BM328 calculator using `COMPACT=1`,
`LTO=1`, a 128-byte UART ring and the 64-byte JSON receiver. The
previous 2 Mbaud configuration remains available for wired experiments.
See the [AVR calculator build and test notes](../../libraries/AVR/examples/jcalc-avr/README.md).

After programming and connecting the bridge, pair JAC-BM328 through
Android Bluetooth settings. For a factory-default legacy module try PIN
1234 first, then 0000 if rejected; use the configured PIN if changed. The
original Linvor module in our bench setup accepted 1234. Select the paired device inside JAC and Connect,
using Compact JSON. Keep the default PIN only for a controlled bench test;
choose an appropriate pairing configuration for actual installations.
