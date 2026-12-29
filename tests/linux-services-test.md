# Linux console services test

**Phase 6:** For the local manual commands and test suites in this procedure,
build and run the separate developer console (`make dev` and
`./.build/dev/jac` from `consoles/Linux`). The normal operator executable
does not contain these controls. Do not run both consoles against the same
client. See [Linux presentation](linux-presentation-test.md).

Select **Console services**, click **Paint screen**, and inspect the Application tab. The time zone list (ID 81) should contain sorted zone names, including UTC. Population must not generate TX.

On Communications, choose each request from the dropdown and send it:

- TOAST: visible without switching tabs; disappears after two seconds by default. Five-second test lasts about five seconds. A second toast replaces the first. No TX.
- GETCONSOLE: verify PLATFORM is LINUX and VERSION is `0.0.0.43`. Verify the default console window title is JAC 0.0.0.43 before an application supplies its own title.
- DATETIME: check local time, then UTC, Chicago and Tokyo against the system clock. Replies have REP DATETIME and seven string fields; weekday is Monday=1 through Sunday=7.
- Select a zone on Application; check ACTION INDEX, GETLIST and GETLISTTEXT. Copy the returned zone into a DATETIME request.
- LISTTIMEZONES again: replaces items and selects index zero, no duplicate list entries or unsolicited TX.
- Error cases: zero duration, missing TEXT, invalid zone and unknown list ID. Check full offending JSON, counter, and Ignore errors.
- All controls regression: repaint and check previous controls.

Transport is still simulated; TX is displayed in the local log.
