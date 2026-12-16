# Linux Bluetooth device discovery — JAC 1.0

This increment adds a Bluetooth Classic scan and device selection to the
Linux console. The scan uses BlueZ on the system D-Bus via existing GIO
support; no BlueZ development headers or additional link libraries are needed.
A powered controller and permission to use BlueZ are required. The first
powered adapter (in object-path order) is used for discovery. Adapter selection
is not yet exposed. A private bus connection owns the ten-second discovery
session; the GTK thread remains responsive. The returned list includes cached
and discovered public-address devices, so listing a device does not establish
that it is reachable or provides RFCOMM/SPP. Scanning itself performs no pairing.

## Hardware verification (pending)

1. Start the existing native Bluetooth smoke test on a previously paired Pi:
   `~/LibrarySmokeTest --bluetooth 1 /dev/gpiochip0 17`.
2. Open JAC, select Bluetooth in Configuration, and click Scan. Verify that
   navigation remains responsive, Scan is temporarily disabled, and results
   appear after approximately ten seconds (D-Bus setup/cleanup can add time).
3. Select pi-zero-1; confirm its address fills the existing address entry.
   Verify the channel remains 1. Connect and operate the LED and counter.
4. Disconnect, restart JAC, and verify the saved address/channel are retained.
   Scan again; the entry matching the saved address should be selected.
5. Edit the address manually; verify the old selection clears and normal
   address validation and manual connection still work.
6. Scan twice; check that results replace the previous list without appending
   duplicates. Try switching to Serial/TCP while scanning; verify the scan
   cannot change their connection settings. Close JAC during a scan and verify
   its discovery session is released. Other applications may still be scanning.
7. With Bluetooth unavailable or powered off, click Scan; verify a readable
   error, responsive UI, and the ability to use Serial/TCP as before.
8. Verify automatic connect/reconnect, automatic application page selection, and page navigation
   remain unchanged. Test native Bluetooth link loss separately.

This section records the initial direct-channel implementation; standard SPP is now described in the Linux client README.

## Pairing from JAC — December 11, 2026

Discovery, selection, Pair using terminal authentication agents on both
computers, and subsequent native RFCOMM communication were physically verified
with a replacement desktop Bluetooth adapter. Authentication rejection,
expired device objects and confirmation timeouts were observed before success.

### Graphical pairing confirmation (verified December 11, 2026)

JAC now registers a temporary application-specific BlueZ Agent1 using a private
D-Bus connection, without replacing the default system agent. It supports
Secure Simple Pairing numeric comparison and explicit pairing authorization;
legacy PIN entry and keyboard passkey entry/display are not implemented.
No passkey is automatically approved and Trusted is not automatically set.
The selected device is rediscovered if necessary, and the discovery session
remains active until pairing finishes. If the device cannot be located, the
expired selection is removed; other cached results are refreshed by Scan.
The dialog permits explicit cancellation. Pairing can take up to two minutes
plus discovery/setup and cleanup. Short errors appear in Configuration and
technical details are logged in Diagnostics. No client changes are required.

1. Quit the desktop bluetoothctl agent (JAC uses its own agent).
2. On the Pi, keep the Bluetooth agent running, with pairable and discoverable
   enabled. Start LibrarySmokeTest --bluetooth 1 /dev/gpiochip0 17.
3. Use an unpaired adapter or deliberately remove only the test pairing on
   both peers. Scan, select the Pi, and click Pair. Wait for the JAC dialog.
4. Compare the passkeys on JAC and the Pi terminal; confirm both only if they
   match. Verify the paired label and disabled Pair button; Connect and test.
5. Repeat with an intentional rejection, cancellation, and timeout; ensure
   the dialog closes, controls recover, and no pairing is silently accepted.
6. Let an unpaired scan result expire before clicking Pair; verify JAC
   rediscovers it or shows a short error and removes the expired selection.
7. Verify normal serial/TCP operation and previously paired connections.

The graphical confirmation dialog and successful connection were verified
on December 11 with a terminal agent on the Pi. Rejection, cancellation,
timeout and stale-selection edge cases remain pending.

For the new headless SPP service and automatic channel discovery, see
[Standard Bluetooth SPP](../libraries/Linux/README.md#standard-bluetooth-spp).

The current standard SPP client automatically accepts pairing throughout its
lifetime, without a separate startup option or local confirmation. The above
terminal-agent instructions are historical tests of the console agent. Use the
current Linux client README for the final end-to-end test.
