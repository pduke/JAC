# JAC 1.0 — Linux interactive control test

Author: Paul Duke · Created: 2026-11-30 · License: MIT

Enter each REQ individually in Communications with logging enabled. Clear the log first. All initial creation requests should produce RX only, no TX.

```json
{"REQ":"BLANK"}
{"REQ":"ADDTEXT","TEXT":"Interactive Control Test","SIZE":"LARGE","GRAVITY":"CENTER","WEIGHT":"1.0"}
{"REQ":"NEWLINE"}
{"REQ":"ADDSWITCH","ID":"1","TEXT":"Power"}
{"REQ":"NEWLINE"}
{"REQ":"ADDCHECK","ID":"2","TEXT":"Red"}
{"REQ":"ADDCHECK","ID":"3","TEXT":"Green","STATE":"ON"}
{"REQ":"NEWLINE"}
{"REQ":"ADDBUTTON","ID":"5","TEXT":"Save"}
```

On Application, turn Power on, check Red, uncheck Green, click Save. Expected TX in Communications:

```json
{"REP":"ACTION","ID":"1","STATE":"ON"}
{"REP":"ACTION","ID":"2","STATE":"ON"}
{"REP":"ACTION","ID":"3","STATE":"OFF"}
{"REP":"ACTION","ID":"5"}
```

Send these SET commands; verify they change the controls without TX:

```json
{"REQ":"SETSWITCH","ID":"1","STATE":"OFF"}
{"REQ":"SETCHECK","ID":"2","STATE":"OFF"}
{"REQ":"SETBUTTON","ID":"5","TEXT":"Save Settings"}
```

Send these GET commands:

```json
{"REQ":"GETSWITCH","ID":"1"}
{"REQ":"GETCHECK","ID":"2"}
{"REQ":"GETBUTTON","ID":"5"}
```

Each RX should precede its respective TX:

```json
{"REP":"ACTION","ID":"1","STATE":"OFF"}
{"REP":"ACTION","ID":"2","STATE":"OFF"}
{"REP":"ACTION","ID":"5","TEXT":"Save Settings"}
```

Try invalid requests, each should log one error and no TX, leaving the existing controls unchanged:

```json
{"REQ":"ADDTEXT","ID":"1","TEXT":"Duplicate"}
{"REQ":"GETCHECK","ID":"99"}
{"REQ":"GETBUTTON","ID":"1"}
{"REQ":"SETTEXT","ID":"1","TEXT":"Wrong type"}
{"REQ":"SETSWITCH","ID":"1","STATE":"YES"}
{"REQ":"ADDCHECK","TEXT":"Missing ID"}
{"REQ":"SETBUTTON","ID":"5"}
```

Disable communications logging, operate controls and send GET requests: no RX/TX should appear. Repeat an invalid request: error remains logged and counted. Re-enable logging. Send BLANK; all controls disappear. Recreate ID 1 and verify it works again. Re-run linux-display-test.md for regression coverage.

No physical transport yet: TX is generated locally and routed to diagnostics. Exact proportional WEIGHT allocation remains preliminary.
