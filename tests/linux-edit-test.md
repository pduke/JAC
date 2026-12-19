# Linux console edit-field tests

**Phase 6:** For the local manual commands and test suites in this procedure,
build and run the separate developer console (`make dev` and
`./.build/dev/jac` from `consoles/Linux`). The normal operator executable
does not contain these controls. Do not run both consoles against the same
client. See [Linux presentation](linux-presentation-test.md).

Use only dummy values in manual test mode: the manual REQ entry itself is visible on screen. Enable Log communications. Send each JSON object separately.

## Create fields

```json
{"REQ":"BLANK"}
{"REQ":"ADDTEXT","TEXT":"Edit field test","SIZE":"LARGE"}
{"REQ":"NEWLINE"}
{"REQ":"ADDEDIT","ID":"1","TEXT":"hello","LENGTH":"12"}
{"REQ":"NEWLINE"}
{"REQ":"ADDEDIT","ID":"2","TYPE":"TEXT_UPPER","LENGTH":"8"}
{"REQ":"NEWLINE"}
{"REQ":"ADDEDIT","ID":"3","TYPE":"INTEGER","TEXT":"500","LENGTH":"4"}
{"REQ":"NEWLINE"}
{"REQ":"ADDEDIT","ID":"4","TYPE":"SIGNED_INTEGER","TEXT":"-12"}
{"REQ":"NEWLINE"}
{"REQ":"ADDEDIT","ID":"5","TYPE":"DECIMAL","TEXT":"1.25"}
{"REQ":"NEWLINE"}
{"REQ":"ADDEDIT","ID":"6","TYPE":"SIGNED_DECIMAL","TEXT":"-1.25"}
{"REQ":"NEWLINE"}
{"REQ":"ADDEDIT","ID":"7","TYPE":"PASSWORD","TEXT":"dummy-secret","LENGTH":"16"}
{"REQ":"NEWLINE"}
{"REQ":"ADDEDIT","ID":"8","TYPE":"INTEGER","TEXT":"1234","LOG":"NO"}
{"REQ":"NEWLINE"}
{"REQ":"ADDEDIT","ID":"9","TYPE":"PASSWORD","TEXT":"dummy-visible","LOG":"YES"}
```

Application tab: verify all nine fields. Type lowercase letters in field 2; expect uppercase. Try letters, signs and decimal points in numeric fields; only the permitted syntax should remain. Try excess characters and paste invalid input. Test deletion, replacing selected text, moving the caret and entering a negative decimal. A temporary sign or decimal point alone is allowed during typing but reverts to the last committed value on completion. Empty values are allowed. Length is counted in Unicode characters (not bytes); this implementation limits LENGTH to 1..8192. Numeric fields use ASCII digits and a decimal point, not locale-specific separators.

Change field 3 to 750 and press Enter. Expect exactly one TX ACTION with ID 3 and TEXT 750. Move away afterward; no duplicate. Change a different field and leave it without pressing Enter; expect one ACTION. Focus an unchanged field and leave; no ACTION. Change a password and complete editing; the TX TEXT is redacted.

## GET and SET

```json
{"REQ":"SETEDIT","ID":"3","TEXT":"600"}
{"REQ":"GETEDIT","ID":"3"}
{"REQ":"SETEDIT","ID":"7","TEXT":"dummy-new"}
{"REQ":"GETEDIT","ID":"7"}
{"REQ":"GETEDIT","ID":"8"}
{"REQ":"GETEDIT","ID":"9"}
```

SET changes the field silently. GET returns ACTION after RX. Expected diagnostic replies:

```json
{"REP":"ACTION","ID":"3","TEXT":"600"}
{"REP":"ACTION","ID":"7","TEXT":"[REDACTED]"}
{"REP":"ACTION","ID":"8","TEXT":"[REDACTED]"}
{"REP":"ACTION","ID":"9","TEXT":"dummy-visible"}
```

The RX ADDEDIT and SETEDIT TEXT values for protected fields are also redacted. The LOG:YES password is still masked on the Application tab. Field 8 is not masked. Save the diagnostic log and verify that dummy-secret, dummy-new and the protected value from field 8 do not occur as TEXT values. The underlying unredacted reply is constructed but no transport exists yet.

## Negative cases

```json
{"REQ":"SETEDIT","ID":"3","TEXT":"abcd"}
{"REQ":"SETEDIT","ID":"3","TEXT":"12345"}
{"REQ":"ADDEDIT","ID":"7","TEXT":"dummy-rejected"}
{"REQ":"ADDEDIT","ID":"10","LOG":"MAYBE","TEXT":"dummy-rejected"}
{"REQ":"ADDEDIT","ID":"10","TYPE":"BAD"}
{"REQ":"ADDEDIT","ID":"10","LENGTH":"0"}
{"REQ":"GETEDIT","ID":"99"}
{"REQ":"GETSWITCH","ID":"7"}
```

Expect error descriptions with complete original request JSON and increments to the error counter. Error entries intentionally include protected or ambiguous values; use dummy secrets only. Successful protected requests and replies remain redacted. Existing controls remain unchanged. Disable Log communications and repeat a GET and an invalid SET; only the error appears. Finally BLANK and recreate ID 7 as normal text; its old redaction policy must not carry over.

```json
{"REQ":"BLANK"}
{"REQ":"ADDEDIT","ID":"7","TEXT":"public-test"}
{"REQ":"GETEDIT","ID":"7"}
```

Repeat the existing display and interactive-control tests to verify no regression.
