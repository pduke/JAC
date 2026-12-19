# Linux color controls test

**Phase 6:** For the local manual commands and test suites in this procedure,
build and run the separate developer console (`make dev` and
`./.build/dev/jac` from `consoles/Linux`). The normal operator executable
does not contain these controls. Do not run both consoles against the same
client. See [Linux presentation](linux-presentation-test.md).

Select **Color controls** in Communications, click **Paint screen**, and switch to Application. The screen contains two pickers (51, 52), a circular indicator (53), a box (54), and a small static indicator.

1. Check that painting produces no TX ACTION messages or errors.
2. Open picker 51 (LIVE OFF), adjust the color, and cancel. Its swatch must remain red; no ACTION should be logged. Open again, change color and accept; exactly one ACTION with the accepted RGB value should appear. Accepting the unchanged color must not produce an event.
3. Open picker 52 (LIVE ON), use the custom color editor to drag across a range of hues. Confirm several intermediate ACTION messages in the Communications log after closing. Updates are coalesced to at most 10 per second except for final acceptance/restoration. Accept and confirm the last message matches the swatch; reopen, change color, and cancel. The swatch and last reported value must restore the original color. Closing via the window close button must behave like Cancel.
4. Select GETCOLOR for each picker. Expect an ACTION with a six-digit uppercase COLOR value. Select SETCOLOR for each; swatches change without TX. GET again to confirm.
5. Select SETCOLORDISPLAY for 53 and 54; indicators change without TX. Try lowercase hex manually (accepted and normalized). Check circle, box, and static indicator.
6. Try the deliberate invalid COLOR, wrong control type, duplicate ID, invalid RATE, invalid SHAPE and missing ID requests in the dropdown. Check error count and complete offending JSON. Disable communications logging and repeat one error; enable Ignore errors and repeat again.
7. Repaint repeatedly; ensure no stale color state or timers. Run All controls and verify existing controls still work. Close JAC after a color selection, reopen, and repaint.

Example expected GET reply after setting picker 51 to blue:

```json
{"REP":"ACTION","ID":"51","COLOR":"0000FF"}
```

The color chooser is modal. In future transport tests, SETCOLOR received during a dialog closes the chooser and applies the supplied value without ACTION; BLANK closes any active chooser and cancels pending preview updates.
