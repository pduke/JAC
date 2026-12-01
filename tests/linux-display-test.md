# Linux display command smoke test

Enter each line separately into Communications / Send REQ. Switch to Application to inspect the result.

```json
{"REQ":"BLANK"}
{"REQ":"ADDTEXT","TEXT":"JAC display test","SIZE":"LARGE","GRAVITY":"CENTER","WEIGHT":"1.0"}
{"REQ":"NEWLINE"}
{"REQ":"ADDLINE","HEIGHT":"2"}
{"REQ":"ADDTEXT","TEXT":"Temperature: "}
{"REQ":"ADDTEXT","ID":"10","TEXT":"72 F"}
{"REQ":"ADDSPACE","HEIGHT":"SMALL"}
{"REQ":"ADDTEXT","TEXT":"Ready","SIZE":"SMALL"}
{"REQ":"SETTEXT","ID":"10","TEXT":"73 F"}
```

Expected: centered title, divider, temperature on one row (updated to 73 F), spacing and small Ready label. No protocol replies. All successful commands logged if Log communications is enabled.

Negative tests (each adds one error without changing the application):

```json
{"REQ":"SETTEXT","ID":"99","TEXT":"missing"}
{"REQ":"ADDTEXT","ID":"10","TEXT":"duplicate"}
{"REQ":"ADDTEXT","SIZE":"HUGE"}
{"REQ":"ADDTEXT","ID":10}
{"REQ":"BLANK","REQ":"NEWLINE"}
{"REQ":"ADDEDIT","ID":"7","TYPE":"PASSWORD","TEXT":"secret-test-value"}
```

Also submit malformed JSON (e.g. `{"REQ":"ADDTEXT"`), then a valid command. Confirm the next message works. The unsupported ADDEDIT must not expose secret-test-value in the log. Disable Log communications and repeat a successful and a failed request: only the error should appear. Double-click the error count to reset. BLANK clears controls and IDs, not logs/errors.

Current limits: manual single-line input, 8192-byte requests, HEIGHT numeric range 0–4096, equal extra-width sharing for positive WEIGHT until proportional layout is implemented. No transport or interactive controls yet.
