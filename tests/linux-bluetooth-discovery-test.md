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
legacy PIN entry and keyboard passkey entry/display were not implemented
at the December 11 milestone. See the Phase 6 legacy PIN update below.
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


## Legacy PIN pairing — Phase 6 Linux update 02

Older Bluetooth Classic serial modules, including many HC-05/HC-06
breakouts, may use legacy PIN authentication instead of numeric comparison.
The tested HC-06 reported `LegacyPairing: yes` in BlueZ and advertised the
name JAC-BM328. A December 19 terminal pairing with `bluetoothctl` using
the KeyboardOnly agent and PIN 1234 succeeded; the operator then verified
Linux JAC calculator operation through that link. The initial graphical
pairing implementation lacked a PIN-entry method.

### Pairing for the first time

1. Power the module, connect its UART to the microcontroller and make sure
   another phone or computer is not already connected to it. On the
   Linux console open Connection / Device and select Bluetooth.
2. Click Scan, select the correct module name/address, and click Pair.
3. If asked for a legacy PIN, enter the module's configured PIN.
   For a module still using its factory setting, try **1234 first**.
   If pairing is rejected, retry manually with **0000 second**. These are
   common defaults, not universal passwords. If neither works, check the
   particular module's manual or its configured PIN. Do not reset the
   module just to guess a PIN.
4. If JAC instead displays a six-digit numeric comparison, verify it
   against the remote device where applicable and confirm only when
   appropriate. Do not enter 1234/0000 as a substitute for a modern passkey.
5. When Paired is shown, use channel 0 (Auto/SDP) and Connect. The
   module's UART baud rate must already match the AVR; the PIN has no
   relationship to baud or JAC JSON mode. Later connections normally
   reuse the bond saved by BlueZ. JAC does not store or automatically
   submit the PIN.

The temporary Agent1 uses the discovery result's LegacyPairing hint to
choose KeyboardOnly for legacy peers and the previous DisplayYesNo
capability otherwise. It responds to the actual
[BlueZ Agent1 request](https://github.com/bluez/bluez/blob/master/doc/org.bluez.Agent.rst):
RequestPinCode returns a string (including any leading zeros),
RequestPasskey returns a six-digit SSP passkey as an unsigned integer,
and RequestConfirmation/RequestAuthorization retain explicit approval.
The entry was originally masked in update 02; update 03 displays the
typed PIN/passkey as ordinary text. The field is cleared after reply,
cancellation or rejection; JAC never records it in its configuration
or diagnostic log. Bluetooth
device trust is not changed. Keyboard/display-only peripherals outside
the normal JAC SPP pairing use cases are not covered.

### Terminal fallback

If pairing in JAC fails, close JAC and other Bluetooth discovery windows,
disconnect any phone from the module, then run:

```sh
cd ~ &&
bluetoothctl --agent=KeyboardOnly
```

At the interactive prompt, use `default-agent`, `devices`, and
`pair ADDRESS` (replace ADDRESS with the module's hardware address).
If it does not appear in the device list, use `scan on` first. Enter the
configured PIN when the agent requests it. Use `info ADDRESS` to check
Paired: yes, then `quit` before reopening JAC. If a scan continues after
quitting, another desktop process may still own a discovery session.
Do not remove other working device pairings. For a deployed installation,
avoid leaving a module on a well-known factory PIN.

### Regression checklist

- Run `make -C consoles/Linux test-bluetooth-pairing`. The 31 checks cover
  request classification, capability selection, preservation of the PIN
  string, and bounds/validation of six-digit passkeys. The Agent1 XML was
  also checked for the expected request and reply signatures.
- On the i5, deliberately remove only the BM328 test bond when ready to
  test graphical first-time pairing. Scan and Pair from JAC, enter the
  known PIN 1234, verify successful pairing and then connect the calculator.
- Try a wrong PIN, cancel before submission, retry, and close JAC during a
  prompt. Verify only the correct PIN succeeds, the entry is cleared,
  Diagnostics does not contain the typed PIN, and controls recover.
- Restart and connect to the paired module without another PIN prompt.
- Pair a suitable previously unpaired modern Pi and verify the existing
  numeric confirmation/authorization behavior; verify ordinary paired Pi
  connections remain functional.
- Verify manual Disconnect and automatic reconnect policies on existing
  links. Serial and TCP transports must remain unchanged.

The host tests passed during update preparation. The operator subsequently
verified graphical PIN pairing from Linux JAC on the i5, normal calculator
operation, and very fast reconnection to the bonded BM328.

## Paired-device connection guard — Phase 6 Linux update 03

For Bluetooth, Connect on both the Device and Diagnostics pages is
available only when BlueZ reports the selected address paired on the
first powered adapter (the same adapter policy as Scan). A known address
alone, or an old scan result, is insufficient. The asynchronous GIO
ObjectManager cache observes external pairing, unpairing and adapter
changes without rescanning or blocking GTK. A previously paired saved
address can connect automatically after startup; an unpaired address
does not start an automatic connection or retry loop. Temporary loss
of the adapter can still recover with automatic connection enabled.
A live or pending connection can be cancelled normally.

The PIN/passkey entry displays the actual characters, including leading
zeros; there is no change to PIN validation, user confirmation or storage.

### Update 03 regression checklist

- Run `make -C consoles/Linux test-bluetooth-pairing` (41 checks).
- With auto-connect off, disconnect from the BM328 and remove only that
  test pairing. Scan and select the module: both Connect buttons should
  be disabled and Pair should be available. Manual entry of an unpaired
  Bluetooth address must not enable Connect either.
- Pair in JAC, enter 1234 visibly (0000 is the second common factory default
  if 1234 is rejected). Once BlueZ reports Paired, both Connect buttons
  should enable. Confirm the calculator works through each.
- Disconnect; restart JAC with the saved paired address, without a scan.
  Verify manual connection and with auto-connect selected, startup
  connection. Verify previously paired Pi devices continue to work.
- While idle, remove the BM328 bond externally, then pair externally;
  both Connect buttons should follow the actual bond without rescanning.
  Restart with an unpaired saved address and auto-connect enabled; verify
  no connection attempt occurs and pairing remains available.
- Check adapter off/on, manual Disconnect and automatic reconnect
  following a link loss. Repeat serial and TCP smoke tests.

The update 03 host helpers, log retention and socket tests passed.
GUI compilation and physical pairing-state regression are pending.
