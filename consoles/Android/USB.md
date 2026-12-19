# JAC Android — USB serial

Update 10 introduces the third native Android transport. JAC acts as a
USB **host** and talks to a USB serial device; it does not create an
Android serial gadget or rely on a Linux tty device. The C client source,
JSON protocol, application screen renderer, CONNECT/DATETIME handshake,
diagnostics and session machinery are shared with the existing transports.

## Driver and connection setup

JAC uses the MIT-licensed
[usb-serial-for-android](https://github.com/mik3y/usb-serial-for-android)
library, pinned to 3.12.0. The first Android build must fetch that version
from JitPack. The upstream default prober supports USB CDC ACM and common
FTDI, CP210x, CH34x and PL2303 USB-to-UART adapters. Actual compatibility
depends on the particular device and phone; no custom VID/PID overrides
are supplied in this increment. See the
[Android USB host documentation](https://developer.android.com/develop/connectivity/usb/host)
for the permission model.

For the first test, use the existing 16 MHz ATmega328P calculator built
for 115200 baud and Compact JSON, previously tested over an HC-06 bridge.

1. Install the updated debug APK over ADB, then disconnect the phone from
   the development computer.
2. Disconnect the HC-06 from the AVR UART. Plug a compatible USB-to-TTL
   serial adapter into the phone through a USB-C OTG/host adapter.
   Observe the correct logic voltages, crossed TX/RX and common ground.
   Power the target appropriately; do not connect two independent supply
   outputs together or allow both the HC-06 and USB adapter to drive RX.
3. In JAC, open Connection / Device and choose **USB serial**. Tap
   **Select USB device** and select the adapter/port. If the list is empty,
   check the OTG connection, the phone's OTG setting if present, and
   whether the adapter is supported and adequately powered.
4. Use 115200 baud, 8 data bits, no parity, 1 stop bit, no flow control,
   Compact JSON. Tap Connect and grant Android's USB device permission.
5. Confirm the calculator appears and operates correctly. Exercise
   Info, Easy as π and the Diagnostics Connect/Disconnect shortcut.

The baud field accepts 300–4000000; the actual supported rates, data
bits, parity and stop bits depend on the selected driver and hardware.
Flow choices are None, RTS/CTS, DTR/DSR, and inline XON/XOFF; driver-
reported unsupported flow modes are rejected, not silently changed.
DTR and RTS are asserted on open if supported and not owned by the
selected hardware flow mode. This may reset boards such as some Arduinos
or signal an open CDC connection.

## Port identity and permission

The chosen VID/PID and port index plus display name are persisted, not
the temporary USB device path. TCP and Bluetooth preferences remain
independent. If more than one attached adapter provides the same
VID/PID and port index, JAC rejects the ambiguous connection rather
than guessing. Use one such adapter at a time in this initial version.

Permission is granted by Android for the attached USB device. Permission
may need to be requested again after removal or reinsertion. Denial,
permission timeout, unsupported configuration or ambiguous identity stop
automatic retries so the user can correct the issue and tap Connect.
Temporary loss or absence of the selected port is handled by the normal
five-second reconnect policy if enabled. Manual Disconnect cancels retries.
An attached device is enumerated again on each attempt. Just plugging in
an adapter does not launch JAC; the operator's existing startup and
reconnect preferences control the session.

The USB connection uses the existing bounded blocking-stream bridge;
the session checks for device removal periodically as well as handling
driver errors. No foreground service is added and loss of process or
USB host power/permission can end a connection.

## Physical demonstration — December 19, 2026

The operator reported successful operation of the updated Android console
on the OnePlus 11 with the ATmega328P calculator through a USB-to-UART
adapter. Together with the preceding TCP/IP and Bluetooth demonstrations,
this verifies initial communication on all three transports. The specific
adapter chipset and the results of individual detach/permission tests were
not recorded; these are not implied by the successful connection.

## Update 10 acceptance checklist

- Build APK with the pinned dependency and install it on the OnePlus.
- Connect to the AVR via the USB-to-TTL adapter at 115200 8N1.
- Check both connection buttons, communication log, visible LED activity
  and calculator operation. Check manual disconnect.
- Unplug/replug with auto-reconnect enabled; grant permission if asked.
  Repeat with auto-reconnect disabled and verify manual Connect.
- Deny permission, confirm no repeated automatic prompts, then retry.
- Restart JAC and verify port selection, baud and other parameters.
- Test native CDC ACM on an Arduino or Pico and other available USB
  adapters later. Verify the chosen settings with each physical device.
- Return to TCP and Bluetooth; verify previously saved endpoint settings
  and normal calculator operation on each.

All 1049 host checks passed during preparation; the 214 USB-specific
checks cover logical port identity and serial configuration, and the
session tests cover stopping retries for configuration errors. The Android APK was subsequently installed and the initial USB calculator
demonstration reported successful. The remaining physical checklist is
open. The 1.0 release is not declared.
