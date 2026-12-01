# JAC 1.0 — Manual test suites

Author: Paul Duke · Created: 2026-11-30 · License: MIT

1. Open Communications. Sliders is selected initially.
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
