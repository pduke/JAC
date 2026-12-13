# JAC 1.0 — Manual test suites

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
7. Exercise SETMODE APPLICATION with a custom title on the live screen. Lose
   the connection; development navigation must return, with the prior test
   title restored. The remote may set presentation again on reconnect.
8. Close the console while connected (with a parked test screen), and while
   disconnected. Check for GTK warnings or crashes.

Transient dialogs and toasts are dismissed on a screen transition. Scroll
position and application-only presentation are not preserved; test control
values are retained. On December 10, 2026, the developer confirmed the
updated console working on paul-i5, including TCP and RFCOMM live/test
screen switching, and subsequent USB gadget and UART regression tests.
The individual transient-dialog, cancellation, presentation and shutdown
edge cases above have not all been separately confirmed.

## CONNECT/DATETIME handshake (all transports)

With a transport open but no responding client, verify that the connection
indicator blinks, status says Waiting for DATETIME, and manual testing is
locked. Observe repeated CONNECT notifications about one second apart,
including after ten seconds without a response. Send a valid SETTEXT before
DATETIME and verify no controls or UNKNOWNID errors result. Send an invalid
DATETIME request (e.g. an unexpected field) and verify it does not finish the
handshake. Send a valid DATETIME request and verify the reply is queued,
retries stop, the indicator becomes green and Application is selected.
Send BLANK and draw a screen, then request DATETIME again during normal
operation and verify it does not clear the screen. Cancel while waiting and
verify retry stops and manual testing returns. Repeat over serial, TCP/IP and
Bluetooth, including automatic reconnect and application mode. Physical UART adapter recovery with the new handshake passed on December 12 using the GTK console. The full checklist and post-change physical checks of the other transports remain open; earlier transport tests passed before the handshake change.
