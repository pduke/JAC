# JAC 1.0 common C client core

Streaming transmission and reception. Platform adapters are maintained separately. Based on protocol draft 0.22. The application supplies `jac_write()` (0 for accepted byte, negative for error). `jac_read()` returns 0–255 or -1 when no byte is available. Calls are single-context, not reentrant. A successful write means the transport accepted the byte, not that the console processed it.

```c
jac_blank();
jac_send();
jac_addtext(0, "Temperature controller");
jac_size(JAC_LARGE);
jac_send();
jac_newline();
jac_send();
jac_addbutton(10, "Reset");
jac_weight(2);
jac_valign(JAC_CENTER);
jac_send();
```

ID 0 omits the optional ID for ADDTEXT and ADDCOLORDISPLAY; required IDs must be 1–65535. Weights are unsigned integers in this implementation; fractional weights can be represented by scaling the relative integer weights. Call modifiers only where the protocol allows them; do not repeat fields. Strings are NUL-terminated UTF-8. The writer escapes JSON quotes, backslashes and ASCII control characters, but does not validate UTF-8, field semantics or enforce the console's total line length. The caller must keep messages within the protocol limit. Each call returns 0 or -1; applications should check results. Transport errors latch until abort or reset. `jac_abort()` writes NUL and LF (the protocol rejects that line); it may produce a console error, and cannot undo a message already accepted. Use `jac_reset_tx()` only after the transport has been reset and incomplete messages discarded. No acknowledgment waits.

AVR builds keep protocol constants in program memory. `_P` variants accept `PSTR()` strings without copying them to SRAM. The Arduino C++ adapter supplies convenience overloads. Compile with `-ffunction-sections -fdata-sections` and link with `-Wl,--gc-sections` to discard unused functions. No heap or transmit buffer; one static byte of TX state plus bounded call stack (including five digits for unsigned or ten for signed integer conversion).

## Compact JSON mode

The default `JAC_CLIENT_COMPACT 0` is visible near the top of
`jac-client-keywords.h`. Define `JAC_CLIENT_COMPACT=1` when compiling the common core (or use
`make COMPACT=1`). The shared dictionary is `jac-client-keywords.h`.
The native common build remains verbose. The Arduino distribution changes
its packaged header to Compact (1) and rejects external mode definitions.
Arduino IDE users select Verbose only by editing that installed header.
Use the same JSON mode on the console.
Only the selected protocol strings are compiled into the library; no runtime
translation or extra buffer is required. The C command API is unchanged.
Use symbolic `JAC_*` values, not literal enumeration strings; compare received
state and platform values with `jac_value_is(value, JAC_OFF)` or
`jac_value_is(value, JAC_LINUX)` and equivalent constants. User text remains
literal. `make COMPACT=1 test` exercises compact TX/RX using independent wire
fixtures. `make test` retains the existing verbose regression suite.

## Host test from repository root

```sh
make -C libraries/common test
make -C libraries/common size
```

The test uses a mock byte transport, checks output before and after `jac_send()`, and covers all 41 commands, escaping, optional fields, misuse and transport error recovery. The receive API uses generic REP ACTION messages that identify a control by ID rather than by its type. Connection lifecycle notifications use the same callback.

## Complete transmit API

See `jac-client.h` for all 41 command functions and optional modifiers. Creation functions taking a text argument accept an empty string for no label. `jac_setradiogroup(id, 0)` clears selection by sending an empty SELECTED string. Slider values use signed 32-bit integers within the protocol range (INT32_MIN is rejected). Other numeric arguments, including list indexes, are unsigned 16-bit. HEIGHT takes a string such as "SMALL" or "2". All string-taking functions have AVR `_P` variants. The application is responsible for using modifiers only with appropriate commands and checking return values.

```c
jac_addseek(40);
jac_min(-100);
jac_max(100);
jac_level(0);
jac_send();

/* Set the title only; navigation is controlled locally by the operator. */
jac_settitle("Motor controller");
jac_send();
```

Build and test from `libraries/common` using `make`, `make test`, `make size`, and `make clean`. The archive is `.build/libjacclient.a`; `make clean` removes temporary output. The Arduino adapter is available in `../Arduino`.

## Control styles

```c
jac_addbutton(5, "AC");
jac_fgcolor("FFFFFF");
jac_bgcolor("AA3333");
jac_bordercolor("FFFFFF");
jac_send();
jac_setstyle(5);
jac_bgcolor(JAC_DEFAULT);
jac_send();
```

On native AVR use `jac_fgcolor_P(PSTR("FFFFFF"))` and `jac_bgcolor_P(JAC_DEFAULT)`; Arduino supports `F("FFFFFF")` and `JAC_DEFAULT` directly. Styles are optional for ADDTEXT and ADDBUTTON. SETSTYLE requires an ID and at least one style modifier. The writer streams values without retaining colors or validating RGB semantics. Finish each request with `jac_send()` (Arduino's `jac_end()` is unrelated). Border colors use `jac_bordercolor()` or `jac_bordercolor_P()` on AVR; Arduino also accepts flash strings. `DEFAULT` removes the border override independently.

## Streaming receiver

Call `jac_poll()` regularly from the application loop. It drains available bytes without waiting for new ones. The platform supplies `jac_read()`; the application supplies one callback:

```c
void jac_receive(uint8_t action, uint16_t id, uint8_t field, const char *value)
{
    if (action == JAC_ACTION && id == 10 && field == JAC_END)
        reset_counter();
    if (action == JAC_ACTION && id == 20 && field == JAC_STATE)
        motor_on = jac_value_is(value, JAC_ON);
}
```

An ACTION contains a control ID and at most one value field. A button press has no value and is delivered as JAC_END with NULL. An ACTION is delivered only after a complete LF-terminated valid message. GET responses and unsolicited control events share the same callback and are distinguished by ID and field, not by the last transmitted request. The library does not maintain a control registry. Values retain their wire meanings (e.g. ON/OFF, six RGB hex digits, empty selection, -1 for an empty list index).

CONNECT and DISCONNECT are unsolicited notifications, delivered after validation with ID zero, JAC_END and NULL for each received message. They do not change library state. The console repeats CONNECT until a valid DATETIME exchange; applications must honor every CONNECT by requesting DATETIME and redrawing current state after the reply. DISCONNECT may be missed if the link fails.

DATETIME and GETCONSOLE have no ID (callback ID zero). Their fields arrive provisionally in wire order, with JAC_END and NULL confirming the complete message. Stage any needed values in application storage and only commit them at JAC_END. JAC_ERROR with JAC_END and NULL rejects the current message, including any provisional fields. A transport reset must also discard provisional values in the application; call jac_reset_rx() after disconnect to discard partial parser state. Callbacks may use the transmitter but must not call the receiver recursively. Copy any string that must outlive the callback.

The receiver accepts flat JSON string fields, checks message syntax, required fields, duplicate fields, REP-first and ID-before-payload ordering, UTF-8 and JSON escapes including surrogate pairs. It rejects unknown fields, embedded NUL, IDs outside 1–65535, and values larger than the buffer. It does not validate domain-specific values (e.g. calendar dates or slider ranges); applications should validate values before using them. The existing Linux console already emits the required order. Other console implementations must follow the same ordering. Errors are local callbacks, not transmitted replies. Bad lines are discarded through LF; blank lines and CRLF are accepted.

Default RX storage is 64 bytes including NUL, plus 19 bytes of parser state on the tested host object. Configure at library build time, e.g. `make clean && make CPPFLAGS=-DJAC_RX_SIZE=128 test size`. Minimum 12 bytes, maximum 65535 (subject to target memory). No heap or full-message buffer. Actual stack and AVR measurements remain pending. Host tests exercise all reply forms, fragmented input, malformed lines, escaping, buffer overflow, and recovery.

## Shared protocol strings

`jac-client-values.h` defines the 26 symbolic protocol values for alignment,
size/height, state, logging, edit type, indicator shape, orientation and
console mode. Their single maintained definitions, together with internal TX/RX
wire names, live in `jac-client-strings.c`; link that file with the TX/RX core.

Use the ordinary C API on memory-mapped targets (`jac_gravity(JAC_CENTER)`),
the `_P` API on native AVR (`jac_gravity_P(JAC_CENTER)`), or the Arduino
adapter's overload (`jac_gravity(JAC_CENTER)`). On AVR these are flash pointers,
not SRAM pointers: do not pass them to a native AVR RAM-string API or `strcmp`.
`jac_value_is(received, JAC_ON)` compares a received RAM string with a shared
constant on all targets, returning nonzero only on an exact match (NULL is false).
Ordinary application strings and `PSTR()`/`F()` remain supported.

Each AVR constant has its own `.progmem.data.*` section so repeated uses refer
to the same storage and `--gc-sections` can discard unreferenced strings.
`make -C libraries/AVR check-strings` verifies the final AVR demo ELF for the
six used public constants, selected common wire names and unused-constant
elimination. Actual memory usage must be measured on the AVR toolchain;
the host simulation does not model Harvard memory or AVR instructions.

Draft 0.21 removes the former SETMODE API. Use jac_settitle() (or jac_settitle_P() for AVR flash strings) followed by jac_send(). Recompile clients using the old API; the console rejects SETMODE and MODE.

## Application Log (draft 0.22)

```c
jac_logwrite("2026-12-21 03:14\n");
jac_send();
```

Use `jac_logwrite_P(PSTR("text\n"))` for AVR flash strings, or the Arduino
`jac_logwrite(F("text\n"))` overload on AVR. Each request appends exactly
the supplied text; include explicit newlines where needed. Send only after
DATETIME synchronization. No dynamic allocation, reply, or client-side
clear operation is added. A successful send does not confirm retention.

