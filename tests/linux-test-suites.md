# JAC 1.0 — Manual test suites

**Phase 6:** For the local manual commands and test suites in this procedure,
build and run the separate developer console (`make dev` and
`./.build/dev/jac` from `consoles/Linux`). The normal operator executable
does not contain these controls. Do not run both consoles against the same
client. See [Linux presentation](linux-presentation-test.md).

Author: Paul Duke · Created: 2026-11-30 · License: MIT

1. Start JAC with auto-connect disabled. Verify Configuration (connection
   settings) is displayed and its navigation icon is highlighted. Select
   Diagnostics manually; Sliders is selected initially.
2. Click Paint screen. The real request processor receives BLANK followed by
   the selected suite's screen construction requests. Switch to Application.
3. Operate controls, return to Communications and select GET/SET or deliberate
   error requests from the editable dropdown. Enter or Send REQ submits them.
4. Change suites: the dropdown changes, but the screen does not change until
   Paint screen is clicked. Paint twice; no duplicate IDs or stale controls
   should remain. The log and error counter are not cleared by painting.
5. Type or paste an arbitrary request; successful non-sensitive commands can
   be reused in the current suite. Changing suites clears manual history.
6. Test All controls for regression testing; edit IDs are 41 and 47 there.
7. Test Error handling with Log communications off and Ignore errors on/off.
   Error entries include full original requests, possibly sensitive values.

The earlier individual test documents remain useful for additional cases.
The edit-field test uses dummy credentials only. No hardware is required.

## Live/test screen isolation (GTK console)

Use the same Application page throughout; no additional window or test-mode
switch is needed. The disconnected test screen is kept in memory until the
console exits. A successful connection starts with a blank live screen; a
failed or cancelled connection attempt does not change the test screen.
On successful connection (including automatic reconnection), the console
selects Application automatically. On manual disconnect or connection loss,
it selects Diagnostics automatically only if Application is visible.
Configuration and Diagnostics remain selected if already visible; the retained test screen is available
via the Application navigation button. Manual navigation remains available
between connection transitions. Failed or cancelled attempts do not switch pages.
On startup, Configuration (connection settings) is selected; successful auto-connect switches to
Application. On December 10, 2026, the developer confirmed the corrected
Configuration startup page and smoother navigation on paul-i5, following
confirmation that connection selects Application. Disconnect from Application selects Diagnostics by design. Startup with auto-connect, automatic reconnection
and application-mode transitions have not all been separately retested after
the navigation changes.

1. With no connection, paint All controls in Diagnostics, then set distinctive
   switch, edit, list and slider values. Note the values and control IDs.
2. Connect to the Linux smoke test over TCP. Verify Application is selected
   automatically and the live interface replaces
   the entire test screen, manual request entry/Paint Screen/simulated tests
   are disabled, and the remote application's controls work normally.
3. Disconnect from Application. Verify Diagnostics is selected automatically. Select
   Application manually and verify the original test controls and values return,
   no live controls remain, and manual testing is enabled. Operate the restored
   controls and verify ACTION replies appear locally in Diagnostics only.
4. Reconnect: the remote application redraws from its current state, with no
   test controls or stale ACTION replies sent to it. Repeat with a lost
   connection, including automatic reconnection. Also disconnect from
   Configuration and Diagnostics; verify the current page remains selected.
5. Repeat with serial and RFCOMM. Test a connection refused or cancelled
   attempt: the test screen must remain intact.
6. Disconnect while a live color chooser or slider interaction is active. The
   chooser must close and pending events must not reach the other screen.
   Repeat with a test chooser open and an automatic connection.
7. Exercise SETTITLE with a custom title on the live screen. Lose the
   connection; prior test title is restored and visibility remains unchanged.
   Reconnect; verify the new title and unchanged navigation visibility.
   Repeat with controls hidden and visible. The title bar chevron alone toggles visibility.
8. Close the console while connected (with a parked test screen), and while
   disconnected. Check for GTK warnings or crashes.

Transient dialogs and toasts are dismissed on a screen transition. Scroll
position is not preserved; test control values are retained. Navigation visibility is independent of connection state. On December 10, 2026, the developer confirmed the
updated console working on paul-i5, including TCP and RFCOMM live/test
screen switching, and subsequent USB gadget and UART regression tests.
The individual transient-dialog, cancellation, presentation and shutdown
edge cases above have not all been separately confirmed.

## CONNECT/DATETIME handshake (all transports)

With a transport open but no responding client, verify that the connection
indicator is steady amber, status says Waiting for DATETIME, and manual testing is
locked. Observe repeated CONNECT notifications about one second apart,
including after ten seconds without a response. Send a valid SETTEXT before
DATETIME and verify no controls or UNKNOWNID errors result. Send an invalid
DATETIME request (e.g. an unexpected field) and verify it does not finish the
handshake. Send a valid DATETIME request and verify the reply is queued,
retries stop, the indicator becomes green and Application is selected.
Send BLANK and draw a screen, then request DATETIME again during normal
operation and verify it does not clear the screen. Disconnect while waiting and
verify retry stops and manual testing returns. Repeat over serial, TCP/IP and
Bluetooth, including automatic reconnect and automatic application page selection. Physical UART adapter recovery with the new handshake passed on December 12 using the GTK console. The full checklist and post-change physical checks of the other transports remain open; earlier transport tests passed before the handshake change.

## Control styles (draft 0.18)

Select **Control styles** in Diagnostics and Paint Screen while disconnected. Check the green-on-dark label, white-on-red AC button, and unstyled adjacent button. Submit the listed SETSTYLE requests one at a time: verify green button background, independent foreground and background reset, label text changes preserving colors, and reset to the active theme. Invalid mixed colors must leave all properties unchanged; missing fields, unknown IDs, unsupported switch styling, a leading # and invalid BORDERCOLOR must produce errors. The valid ADDTEXT with ID 8 after the rejected creation must succeed. Verify button clicks and focus remain usable, then repaint and confirm no styles leak to other controls. Repeat in light and dark themes if available. Initial color rendering was confirmed on paul-i5; custom-background buttons lacked hover feedback. After the interaction-style fix, verify AC, Black and White buttons visibly change on mouse-over and while held down, then return to normal on release and pointer exit. Tab to each button and verify a visible keyboard focus outline; activate with Space. Repeat after changing AC to green, and after resetting both colors verify native theme feedback returns. Disabled appearance is console-side only; no protocol command currently disables these buttons. Interaction-style feedback was subsequently confirmed on paul-i5. Verify visible borders on AC and the label, dynamic border changes and independent DEFAULT resets, border-only styling on the default button without losing native hover/focus feedback, and rejection of invalid border colors and switch styling. On December 13, visible AC and label borders, dynamic AC border changes, independent DEFAULT border reset and retained mouse-over/pressed feedback were confirmed on paul-i5. Broader negative-case, keyboard-focus and theme checks remain to be explicitly recorded. Common, AVR and Arduino host regression suites passed after the border changes.


## Compact JSON communication (draft 0.20)

Run `make -C consoles/Linux test-compact` for dictionary uniqueness and
codec round-trip tests. `make test-embedded` exercises both client modes.
With BM168 at 18.432 MHz, 1152000 baud and 128-byte UART RX ring, compare
verbose and `COMPACT=1` builds using identical other parameters. Verify:

1. Compact is selected when no `json_mode` is saved. Explicitly saved Verbose remains selected.
2. JSON mode is visible for serial, TCP/IP and Bluetooth; change it only
   while disconnected, and verify the selected mode survives restart.
3. Compact CONNECT/DATETIME completes, all calculator screens paint and
   ACTION responses work. Check reconnection and orderly DISCONNECT.
4. Logs show readable full keywords and literal application text (including
   text identical to a compact code); password redaction is unchanged.
5. Mismatched client and console modes fail synchronization without changing
   the selected mode. Disconnect and select the correct mode to recover.
6. Disconnected local manual test messages still use verbose JSON. Verify
   verbose operation again with the matching verbose firmware.
7. Record linked memory usage, watermark, serial traffic and paint time.

Repeat compact handshake and representative commands on the other transports
as clients become available. Physical compact calculator tests passed on
BM168/BM328 at 1152000 baud and the Nano at 1000000 baud; the Nano used the
stock Arduino core and draft 0.21 default Compact library. The Nano's
2000000-baud handshake was unsuccessful even with larger UART buffers.
Automatic handshake retries recovered the Nano's startup at 1000000 baud.
A subsequent 16 MHz BM328 build at 2000000 baud with a 128-byte UART RX
ring passed physical calculator, Info and Pi screen testing; the correct
50-digit result took 177035 us. See the
[BM328 test configuration](../libraries/AVR/examples/jcalc-avr/README.md#bm328-at-2000000-baud-december-15-2026).
See the [Arduino calculator results](../libraries/Arduino/examples/jcalc-arduino/README.md).
Full GTK and remaining transport regression testing remain pending.
