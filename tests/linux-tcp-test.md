# Linux TCP/IP and recovery test

## Automated host regressions

From the repository root:

```sh
make -C libraries/Linux test
cc -Wall -Wextra -Werror -O2 tests/linux-serial-transport-test.c consoles/Linux/communications.c consoles/Linux/serial-baud.c -lutil -o /tmp/jac-serial-test
/tmp/jac-serial-test
cc -Wall -Wextra -Werror -O2 tests/linux-tcp-transport-test.c consoles/Linux/communications.c consoles/Linux/serial-baud.c -o /tmp/jac-tcp-test
/tmp/jac-tcp-test
```

The initial TCP GUI and Pi Zero connection passed on the project machines.
Native managed TCP and PTY recovery tests passed in the sandbox. On
December 10, 2026, the developer confirmed physical TCP recovery on the Pi
Zero, RFCOMM link recovery, USB gadget cable removal/reconnection and the
hardware UART regression. The checklist below remains useful for repeat
testing; individual GUI edge cases have not all been separately confirmed.

## GTK console and Pi Zero

1. Build the console and cross-build the Linux demo as documented in
   `libraries/Linux/README.md`. Stop previous demos. Copy the executable.
2. Start the demo with `--tcp 50000 /dev/gpiochip0 17` on the Pi. Select
   TCP/IP, hostname `pi-zero-1` (or its IPv4 address), port 50000 in JAC.
3. Connect. Verify LED green, diagnostics report TCP connection, the
   familiar screen paints, the counter increments, Reset works and the
   physical LED follows the switch. Confirm no serial settings are visible.
4. Turn the LED on, disconnect and wait several seconds. Confirm the demo
   process remains running and the physical LED stays on. Reconnect and verify
   a fresh screen with the LED on and a counter advanced by the elapsed time.
   Repeat, including closing and reopening the console. Start the demo with
   no console and verify the first screen shows a nonzero count after waiting.
   Kill the demo and verify the console detects the loss. With auto-reconnect
   enabled, restart the demo and verify the console reconnects.
5. Try a closed port and an invalid hostname; the GUI should remain
   responsive. Click Disconnect during a pending connection attempt; it must not subsequently
   attach. Close the console during a connection attempt; check for crashes.
6. Restart the console and check that TCP host, port and transport settings
   persist. Switch back to USB Serial and verify previous serial settings,
   custom device selection and a working serial demo. Repeat on GTK 4.8.
7. For TCP local loopback, run native LibrarySmokeTest with `--tcp 50000`
   and no GPIO arguments. Connect to `127.0.0.1`.

Do not expose TCP port 50000 to the public Internet. No authentication or
transport encryption is implemented.

## Serial and RFCOMM recovery

Start the demo with `/dev/rfcomm0` even before that device exists. Restore the
RFCOMM link using the Linux README instructions. The demo should open the
new device within about one second. Connect JAC and turn on the LED. Disconnect
and reconnect the console alone; verify a fresh screen with current state.
Explicitly release the host RFCOMM device with `sudo rfcomm release 0`,
wait several seconds, recreate the link and reconnect. Merely stopping the
rfcomm command may leave the link active while the console holds it open.
The application must remain running and the LED must remain on throughout.
Repeat with USB gadget serial or socat device replacement where practical.
