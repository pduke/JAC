# Linux TCP/IP initial test

## Automated host regressions

From the repository root:

```sh
make -C libraries/Linux test
cc -Wall -Wextra -Werror -O2 tests/linux-serial-transport-test.c consoles/Linux/communications.c -lutil -o /tmp/jac-serial-test
/tmp/jac-serial-test
cc -Wall -Wextra -Werror -O2 tests/linux-tcp-transport-test.c consoles/Linux/communications.c -o /tmp/jac-tcp-test
/tmp/jac-tcp-test
```

These passed in the native sandbox. The GTK and ARMv6 builds require the
project development machine; GUI and Pi behavior below are not yet verified.

## GTK console and Pi Zero

1. Build the console and cross-build the Linux demo as documented in
   `libraries/Linux/README.md`. Stop previous demos. Copy the executable.
2. Start the demo with `--tcp 50000 /dev/gpiochip0 17` on the Pi. Select
   TCP/IP, hostname `pi-zero-1` (or its IPv4 address), port 50000 in JAC.
3. Connect. Verify LED green, diagnostics report TCP connection, the
   familiar screen paints, the counter increments, Reset works and the
   physical LED follows the switch. Confirm no serial settings are visible.
4. Disconnect. The initial TCP demo should exit with a transport error;
   this is a known limitation pending generalized recovery. Restart the
   demo, reconnect and verify screen painting. Kill the demo and verify
   the console detects the loss. With auto-reconnect enabled, restart the
   demo and verify the console reconnects.
5. Try a closed port and an invalid hostname; the GUI should remain
   responsive. Cancel a pending connection attempt; it must not subsequently
   attach. Close the console during a connection attempt; check for crashes.
6. Restart the console and check that TCP host, port and transport settings
   persist. Switch back to USB Serial and verify previous serial settings,
   custom device selection and a working serial demo. Repeat on GTK 4.8.
7. For TCP local loopback, run native LibrarySmokeTest with `--tcp 50000`
   and no GPIO arguments. Connect to `127.0.0.1`.

Do not expose TCP port 50000 to the public Internet. No authentication or
transport encryption is implemented.
