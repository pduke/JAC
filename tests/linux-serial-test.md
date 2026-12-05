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
