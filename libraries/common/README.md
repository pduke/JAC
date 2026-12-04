# JAC common C client core — increment 2

Streaming transmission only. No receiver or platform adapter yet. Based on protocol draft 0.15; no console changes. The application supplies `jac_write()` (0 for accepted byte, negative for error). `jac_read()` is reserved for the next increment. Calls are single-context, not reentrant. A successful write means the transport accepted the byte, not that the console processed it.

```c
jac_blank();
jac_send();
jac_addtext(0, "Temperature controller");
jac_size("LARGE");
jac_send();
jac_newline();
jac_send();
jac_addbutton(10, "Reset");
jac_weight(2);
jac_valign("CENTER");
jac_send();
```

ID 0 omits the optional ID for ADDTEXT and ADDCOLORDISPLAY; required IDs must be 1–65535. Weights are unsigned integers in this increment; fractional weights can be represented by scaling the relative integer weights. Call modifiers only where the protocol allows them; do not repeat fields. Strings are NUL-terminated UTF-8. The writer escapes JSON quotes, backslashes and ASCII control characters, but does not validate UTF-8, field semantics or enforce the console's total line length. The caller must keep messages within the protocol limit. Each call returns 0 or -1; applications should check results. Transport errors latch until abort or reset. `jac_abort()` writes NUL and LF (the protocol rejects that line); it may produce a console error, and cannot undo a message already accepted. Use `jac_reset_tx()` only after the transport has been reset and incomplete messages discarded. No acknowledgment waits.

AVR builds keep protocol constants in program memory. `_P` variants accept `PSTR()` strings without copying them to SRAM. Arduino C++ convenience overloads will be supplied with the adapter. Compile with `-ffunction-sections -fdata-sections` and link with `-Wl,--gc-sections` to discard unused functions. No heap or transmit buffer; one static byte of TX state plus bounded call stack (including five digits for unsigned or ten for signed integer conversion). AVR compilation and measurement are pending.

## Host test from repository root

```sh
gcc -std=c99 -Wall -Wextra -Werror -Os -ffunction-sections -fdata-sections \
    -I libraries/common libraries/common/jac.c tests/client-tx-test.c \
    -Wl,--gc-sections -o /tmp/jac-tx-test
/tmp/jac-tx-test
```

The test uses a mock byte transport, checks output before and after `jac_send()`, and covers all 40 commands, escaping, optional fields, misuse and transport error recovery. The receive design must account for generic REP ACTION messages that identify a control by ID rather than by its type. No new wire fields are introduced in this increment.

## Complete transmit API

See `jac.h` for all 40 command functions and optional modifiers. Creation functions taking a text argument accept an empty string for no label. `jac_setradiogroup(id, 0)` clears selection by sending an empty SELECTED string. Slider values use signed 32-bit integers within the protocol range (INT32_MIN is rejected). Other numeric arguments, including list indexes, are unsigned 16-bit. HEIGHT takes a string such as "SMALL" or "2". All string-taking functions have AVR `_P` variants. The application is responsible for using modifiers only with appropriate commands and checking return values.

```c
jac_addseek(40);
jac_min(-100);
jac_max(100);
jac_level(0);
jac_send();

jac_setmode("APPLICATION");
jac_title("Motor controller");
jac_send();
```

Build and test from `libraries/common` using `make`, `make test`, `make size`, and `make clean`. The receive parser and platform adapters remain pending.
