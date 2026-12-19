# Linux selection list test

**Phase 6:** For the local manual commands and test suites in this procedure,
build and run the separate developer console (`make dev` and
`./.build/dev/jac` from `consoles/Linux`). The normal operator executable
does not contain these controls. Do not run both consoles against the same
client. See [Linux presentation](linux-presentation-test.md).

Select **Selection lists** and click **Paint screen**. Expect no errors or outgoing ACTION messages from construction. Use the suite-specific dropdown for GET and SET requests.

| Test | Expected |
|---|---|
| List 71 initial selection | Every minute, index 0 |
| List 72 initial selection | Automatic, index 1 |
| Change list 71 to Every hour | One ACTION with ID 71 and INDEX 1; list 72 unchanged |
| GETLIST for 71 | ACTION with current INDEX |
| GETLISTTEXT for 71 | ACTION with current TEXT |
| SETLIST for 71 to 2 | Every day selected; no unsolicited TX |
| GETLIST for 73 before adding items | INDEX -1 |
| GETLISTTEXT for 73 before adding items | Empty TEXT |
| Append first item to 73 | First item selected without TX |
| Append Every week to 71 | Current selection preserved; new item index 3 |
| Invalid INDEX (99, -1, abc) | Error; selection unchanged |
| Missing TEXT, duplicate ID, unknown ID | Appropriate error with original request |
| Repaint | Original list contents and selections restored |
| All controls suite | Lists coexist with previous controls |

Example replies (after choosing Every hour):

```json
{"REP":"ACTION","ID":"71","INDEX":"1"}
{"REP":"ACTION","ID":"71","TEXT":"Every hour"}
```

LISTTIMEZONES will be implemented separately with console services.
