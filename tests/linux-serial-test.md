# Linux serial test — JAC 1.0

First test window geometry and settings without a microcontroller. For manual test suites use the separate developer executable (make dev; ./.build/dev/jac from consoles/Linux). Then upload the updated Arduino `libraries/Arduino/examples/LibrarySmokeTest/LibrarySmokeTest.ino` using the Arduino IDE. Close the IDE serial monitor before connecting JAC. Select the board's actual serial device and 115200 baud, 8 data bits, no parity, one stop bit, no flow control. Select Connect. The console connection indicator is amber while waiting for DATETIME and turns steady green after the console processes the request and queues its reply. The client then paints the test screen. Observe the counter; use Reset counter and Board LED. Diagnostics should contain RX/TX and connection entries, with any developer test controls disabled throughout the handshake and live session. Disconnect: the application screen is cleared, the LED turns red, and the optional developer executable restores its local test screen. Reconnect without resetting the board; the client should request DATETIME again and redraw its current values. Check auto-connect and reconnect separately. On permission errors check the user's serial device group (typically dialout on Debian) and log out/in after any membership change.

Standalone transport test (no GTK needed), from repository root:

```
cc -Wall -Wextra -Werror -O2 tests/linux-serial-transport-test.c consoles/Linux/communications.c consoles/Linux/serial-baud.c -lutil -o /tmp/jac-serial-test
/tmp/jac-serial-test
```

Tests use a local pseudo-terminal pair to verify input fragmentation, CRLF, blank lines, exact 64 KiB boundary, oversized and NUL-containing frame recovery, outgoing framing, disconnect detection and discarding stale queues. These do not validate physical hardware or GTK integration.

## Connection notifications (draft 0.17)

With the updated library smoke test loaded, verify that Diagnostics shows TX `{"REP":"CONNECT"}` on connect or auto-reconnect, and TX `{"REP":"DISCONNECT"}` on manual disconnect. Routine communications logging must be enabled. Manual diagnostics become available only after the orderly disconnect attempt completes. The updated smoke tests honor CONNECT and request DATETIME again before repainting. Unexpected unplug cannot deliver DISCONNECT. Normal window close also attempts DISCONNECT. The pseudo-terminal transport test now verifies notification ordering and bounded output draining before closure; it does not prove delivery to physical hardware.


## Custom serial devices and virtual serial cable

On Debian, install `socat` with `sudo apt install socat`. In a dedicated
terminal run:

```sh
socat -d -d pty,raw,echo=0,link=/tmp/jac-console pty,raw,echo=0,link=/tmp/jac-client
```

Keep socat running. In JAC Configuration, choose **Custom device...** in
Serial device, then enter `/tmp/jac-console` in the path field that appears.
Use 115200 baud, 8N1, no flow control, and Connect. The other endpoint
(`/tmp/jac-client`) is available for a client application. For a manual
smoke test, run `cat /tmp/jac-client` in one terminal and send a request
from another:

```sh
printf '%s\n' '{"REQ":"DATETIME"}' > /tmp/jac-client
```

Expect a DATETIME reply on the receiving terminal. Stop the cat process
before starting a real client so it does not consume the client's replies.
Disconnect the console before stopping socat.

The custom selection and exact path are saved in config.json (`custom_device`
and `device`). An absolute path to an existing character device is required
to enable Connect. The serial driver still validates termios settings when
opening it. Stable aliases are followed rather than replaced with their
current resolved PTY number. An absent custom path remains saved and becomes
available when it reappears; the usual retry interval applies to failed
connection attempts. The five-second discovery delay for automatically
listed devices is unchanged; explicitly entered paths do not use that delay.
Custom selection is disabled while connected or waiting for auto-reconnect.

GTK regression checklist:
- Verify the original discovered devices still appear and can be selected.
- Select Custom device..., enter an existing PTY alias, and verify Connect.
- Verify an empty, relative, missing or regular-file path cannot be connected.
- Restart JAC and verify the custom selection and path are restored.
- Test CONNECT/DISCONNECT and DATETIME over the PTY pair.
- With auto-reconnect enabled, stop and restart socat and verify reconnection
  to the same saved alias. Verify Disconnect stops retrying.
- Switch back to a discovered physical device and verify its saved selection.

The standalone transport regression also exercises opening and reopening a
PTY using a symbolic-link alias. The aliases here are created by socat or the
test, not stored in the source repository.

## Hardware UART session recovery (December 12, 2026)

The Pi Zero hardware UART remains open when the host USB serial adapter
is unplugged. In the latest buffered-transport hardware test, JAC reopened
the adapter and logged CONNECT, but the client continued sending SETTEXT
without repainting. USB gadget and TCP/IP regressions passed; Bluetooth
worked after the desktop reboot. The exact reason the initial CONNECT
was not effective remains unconfirmed.

The console now precedes serial CONNECT with an empty line to terminate a
partial incoming reply at the client. All transports retry CONNECT every
one second until a valid DATETIME request is processed and the reply queued.
Other valid requests are discarded while waiting; the indicator remains amber, developer manual testing remains locked, and Disconnect closes the transport.
The application page is selected only after the DATETIME exchange. No retry
limit or UNKNOWNID trigger is used. No retries accumulate behind a blocked
console output queue. The Linux demo already honors CONNECT; the AVR and
Arduino smoke tests now do so as well. The PTY test exercises a partial
reply and missed first notification; the console test checks the indefinite
retry timing and stop/restart policy. The operator confirmed physical UART recovery using the rebuilt GTK console on December 12. The exact reason the original single CONNECT failed remains unconfirmed. The following is the repeatable hardware test procedure: turn the LED on, unplug the host adapter, wait several
seconds and replug it without restarting the Pi application. Verify the new
live screen is rebuilt, the LED is still on, and the counter continued. Repeat
several times. Check the log for DATETIME, BLANK and, if needed, the CONNECT
retry. Repeat a normal disconnect/reconnect. Detailed retry timing and all edge cases were not individually reported during the successful hardware retest.

## High-speed UART

The Linux console also offers 1152000 baud using the native B1152000
termios setting. The pseudo-terminal regression verifies both configured
input and output speeds. Physical adapter support must be tested separately.
For BM168 at 18.432 MHz, build Calculator with BAUD=1152000,
JAC_UART_RX_SIZE=128 and LTO=1; keep 8N1 and no flow control.
Verify handshake, screen paints, rapid button input and reconnection.

December 14, 2026: physical BM168 testing at 18.432 MHz and 1152000 baud
with a 128-byte UART RX buffer succeeded in the operator's setup. Screen
painting was reported nearly instantaneous and the SRAM watermark was 268 B.
At 7.3728 MHz, 921600 baud failed the handshake with the default 64-byte
ring but worked with 128 bytes. The parser buffer stayed at 64 bytes.
These observations are not a sustained throughput or exhaustive adapter test.
See [Calculator results](../libraries/AVR/examples/Calculator/README.md).

The console also offers 250000, 500000, 1000000 and 2000000 baud for
16 MHz AVR experiments. Linux termios2 (BOTHER) is used for 250000 because
there is no standard B250000 constant on Linux; other rates use the
existing POSIX termios path. The PTY test checks driver-reported rates,
not actual USB adapter or microcontroller timing.

December 15, 2026: physical BM328 at 16 MHz passed calculator screen and
benchmark testing at 2000000 baud with Compact JSON and a 128-byte UART RX
ring. The classic Nano at the same clock frequency passed at 1000000 baud
with its standard 64-byte RX buffer but did not reliably synchronize at
2000000 baud, even with 128- and 256-byte RX allocations. These are individual
hardware test results, not verified sustained throughput or universal adapter
limits. See the [native AVR calculator results](../libraries/AVR/examples/Calculator/README.md#bm328-at-2000000-baud-december-15-2026).
