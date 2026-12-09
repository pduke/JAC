# Linux serial test — JAC 1.0

First test the console without connecting a microcontroller: manual test suites, window geometry and settings must still work. Then upload `examples/SerialSmokeTest/SerialSmokeTest.ino` using the Arduino IDE. Close the IDE serial monitor before connecting JAC. Select the board's actual serial device and 115200 baud, 8 data bits, no parity, one stop bit, no flow control. Select Connect. The LED should turn steady green as soon as the driver opens. The microcontroller requests DATETIME until it receives a reply; then it paints the test screen. Observe the counter; use Reset counter and Board LED. Diagnostics should contain RX/TX and connection entries, with manual test controls disabled. Disconnect: screen stays visible, LED blinks red and manual tests become available. Reconnect, resetting the board if the sketch has already initialized. Check auto-connect and reconnect separately after the basic test succeeds. On permission errors check the user's serial device group (typically dialout on Debian) and log out/in after any membership change. The example is a smoke test, not the embedded JAC library or a robust reconnecting application.

Standalone transport test (no GTK needed), from repository root:

```
cc -Wall -Wextra -Werror -O2 tests/linux-serial-transport-test.c consoles/Linux/communications.c -lutil -o /tmp/jac-serial-test
/tmp/jac-serial-test
```

Tests use a local pseudo-terminal pair to verify input fragmentation, CRLF, blank lines, exact 64 KiB boundary, oversized and NUL-containing frame recovery, outgoing framing, disconnect detection and discarding stale queues. These do not validate physical hardware or GTK integration.

## Connection notifications (draft 0.16)

With the updated library smoke test loaded, verify that Diagnostics shows TX `{"REP":"CONNECT"}` on connect or auto-reconnect, and TX `{"REP":"DISCONNECT"}` on manual disconnect. Routine communications logging must be enabled. Manual diagnostics become available only after the orderly disconnect attempt completes. The smoke test ignores these replies and continues its existing behavior. Unexpected unplug cannot deliver DISCONNECT. Normal window close also attempts DISCONNECT. The pseudo-terminal transport test now verifies notification ordering and bounded output draining before closure; it does not prove delivery to physical hardware.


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
  to the same saved alias. Verify Cancel stops retrying.
- Switch back to a discovered physical device and verify its saved selection.

The standalone transport regression also exercises opening and reopening a
PTY using a symbolic-link alias. The aliases here are created by socat or the
test, not stored in the source repository.
