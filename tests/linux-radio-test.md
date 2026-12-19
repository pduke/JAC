# Linux radio group test

**Phase 6:** For the local manual commands and test suites in this procedure,
build and run the separate developer console (`make dev` and
`./.build/dev/jac` from `consoles/Linux`). The normal operator executable
does not contain these controls. Do not run both consoles against the same
client. See [Linux presentation](linux-presentation-test.md).

Select Radio groups and Paint screen. Expect no errors or unsolicited TX during painting. Group 61 is horizontal, with Medium (63) initially selected; group 65 is vertical and initially empty.

- Click Slow: expect `{"REP":"ACTION","ID":"61","SELECTED":"62"}` only.
- Click Automatic: expect group 65, selected 67; group 61 remains unchanged.
- GETRADIOGROUP returns selected ID or an empty string for no selection.
- SETRADIOGROUP changes selection silently; empty SELECTED clears it silently.
- Test cross-group selection, GET on a member, GETCHECK/SETCHECK on a member, duplicate ID, unknown group, and ADDRADIOBUTTON after NEWLINE: each must report an error without changing selection.
- Repaint repeatedly, then exercise All controls regression suite.
- Revisit Color controls error tests when convenient.
