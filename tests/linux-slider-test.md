# JAC 1.0 — Slider and diagnostics tests

**Phase 6:** For the local manual commands and test suites in this procedure,
build and run the separate developer console (`make dev` and
`./.build/dev/jac` from `consoles/Linux`). The normal operator executable
does not contain these controls. Do not run both consoles against the same
client. See [Linux presentation](linux-presentation-test.md).

Author: Paul Duke · Created: 2026-11-30 · License: MIT

The Communications entry is now editable with a drop-down of predefined
requests from the display, interactive, edit and slider tests. Selecting a
request must not send it until Enter or Send REQ is used. Edit the selected
request or type a new one. Successful manual requests are remembered for this
session (up to 100 additional entries); ADDEDIT/SETEDIT requests carrying TEXT
are not remembered. Built-in cases use dummy values only.

## Build a slider screen

Select and send these requests in order from the dropdown:

```json
{"REQ":"BLANK"}
{"REQ":"ADDTEXT","TEXT":"Slider Test","SIZE":"LARGE"}
{"REQ":"NEWLINE"}
{"REQ":"ADDSEEK","ID":"21","MIN":"-100","MAX":"100","LEVEL":"0","LIVE":"ON","RATE":"10","WEIGHT":"1.0"}
{"REQ":"NEWLINE"}
{"REQ":"ADDSEEK","ID":"22","MIN":"0","MAX":"255","LEVEL":"100","LIVE":"OFF","WEIGHT":"1.0"}
```

On Application, drag slider 21 slowly and quickly; observe intermediate TX
messages (up to about 10 per second, plus final release) with signed integer
LEVEL values. Drag slider 22 and hold before releasing: no intermediate TX;
release produces one final changed value. Releasing without a change produces
no event. Check keyboard arrows and moving outside the slider before release.
Try a fast drag then immediately switch tabs or clear the screen: no stale
messages should be emitted after BLANK. There is no automatic numeric label;
a future AVR demo can update its own ADDTEXT/ADDEDIT display from ACTION.

```json
{"REQ":"SETSEEK","ID":"21","LEVEL":"-50"}
{"REQ":"GETSEEK","ID":"21"}
{"REQ":"GETSEEK","ID":"22"}
```

SET must be silent; GET returns the current level after its RX entry. Example:

```json
{"REP":"ACTION","ID":"21","LEVEL":"-50"}
```

## Diagnostics

```json
{"REQ":"SETSEEK","ID":"21","LEVEL":"101"}
{"REQ":"ADDSEEK","ID":"23","MIN":"100","MAX":"0"}
{"REQ":"ADDSEEK","ID":"23","RATE":"0"}
{"REQ":"ADDSEEK","ID":"23","LIVE":"MAYBE"}
{"REQ":"GETSEEK","ID":"999"}
```

Each generates one error with its request and no reply. Disable Log
communications: errors should still include their complete original request JSON. Enable
Ignore errors: repeat an error, verify no new log entry but counter increments.
Test info must still log. Disable Ignore errors, verify errors resume. Test a
malformed JSON request: error summary and complete original request.

Create a protected field, then send an invalid SET (edit the dropdown as needed):

```json
{"REQ":"ADDEDIT","ID":"7","TYPE":"PASSWORD","LENGTH":"2"}
{"REQ":"SETEDIT","ID":"7","TEXT":"dummy-rejected"}
```

Verify error JSON contains the actual dummy-rejected TEXT value. Save
log and verify the complete error request appears there as well. Successful protected edit messages must still be redacted. Do not use real secrets in manual mode.

Repeat previous display, interactive and edit tests. Color commands are
specified but not implemented yet. Physical communications are still absent.

### Rejected request diagnostics

With Ignore errors unchecked, send `{"REQ":"ADDTEXT"` (missing brace), `{"REQ":"GETSWITCH","ID":99}` (unquoted ID), and `{"REQ":"ADDEDIT","TYPE":"PASSWORD","TEXT":"dummy-secret"` (missing brace). Each should add one error and the complete original request. The dummy secret must appear in the error only. Also send `{"REQ":"BLANK"}xyz` and verify that xyz is visible. Test error should include a clearly simulated GETSWITCH request. Repeat with Log communications disabled and then Ignore errors enabled.
