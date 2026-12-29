# JAC Protocol

**JSON Automation Console (JAC 1.0)**  
Working draft 0.22 — December 21, 2026\
Original JAC design: Paul Duke, 2012–2013

## 1. Purpose and design requirements

JAC is a lightweight, general-purpose graphical interface system for local or remote client applications. A client defines and manages its interface at runtime by sending JSON messages to the console. The console renders native controls and returns user actions and requested information. Application-specific logic remains with the client.

Clients may run on microcontrollers, single-board computers or general-purpose computers, with or without an existing graphical interface. JAC may serve as the primary interface or as a supplementary engineering, maintenance, instrumentation or field-data collection panel. JAC is not a web application framework or a replacement for a full web server. No application-specific GUI software is required on the console.

- Develop JAC 1.0 as the first official open-source release. Backward compatibility with the original 2012–2013 JAC prototype is not required. The original source remains in `legacy/JAC-0.1/` for reference.
- Target memory-constrained devices, particularly the ATmega328P (32 KB flash, 2 KB SRAM). Leave resources available for the application itself.
- Keep layout, control state, list management, diagnostics and other console responsibilities on the console.
- Favor flash-resident constants, incremental transmission, small receive buffers and optional library functionality. Avoid unnecessary dynamic allocation on small devices. Measure actual memory consumption during development.
- Develop official native AVR C, Arduino C/C++ and Linux C client libraries, sharing a portable C core where practical. The Linux client library must not depend on GTK or a graphical desktop. Libraries are optional conveniences; any application implementing the protocol can be a client. Adapt the original AVR blink demonstration and develop multiple Uno demonstrations.
- Support transport-independent messaging over USB serial, Bluetooth and TCP/IP.

## 2. Message format and framing

Each message is a flat JSON object followed by a single LF (`0x0A`). No nested objects or arrays are used. Every field value is a JSON string, including numeric and Boolean-like values. Proper JSON string escaping is required. Field names and command names are uppercase. The former `EXE` field is retired.

| Identifier | Direction |
|---|---|
| `REQ` | Client → JAC |
| `REP` | JAC → client |

Every object contains exactly one of these direction identifiers. The names identify direction, not whether the message is solicited. Object field order is immaterial. Examples below omit the terminating LF for readability.

```json
{"REQ":"SETSWITCH","ID":"1","STATE":"ON"}
{"REQ":"GETSWITCH","ID":"1"}
{"REP":"ACTION","ID":"1","STATE":"ON"}
```

Messages are processed in receive order. Communication is asynchronous and does not require routine acknowledgments or transaction numbers. The Linux console accepts LF and CRLF, ignores empty lines, and limits each incoming JSON message to 65,536 bytes (excluding the line ending). An overlong line or embedded NUL is rejected once and discarded through the next LF. Incomplete input and any remaining queued output are discarded on disconnection; orderly closure attempts to drain output first. Input must be valid UTF-8. The console must not assume unlimited receive capacity on the embedded device.

A DATETIME exchange establishes application-level readiness on every new transport connection. BLANK remains an ordinary request without an acknowledgment. USB serial uses the user-configured driver settings (default 115200 8N1, no flow control). The console ignores otherwise valid non-DATETIME requests until the exchange succeeds; the optional Linux developer console’s local test mode is unaffected.

### 2.1 Connection lifecycle notifications

After a successful transport open (including automatic reconnection), the console queues `{"REP":"CONNECT"}`. It repeats CONNECT at one-second intervals until a valid `{"REQ":"DATETIME"}` has been processed and the reply queued. Retries continue until synchronization, cancellation or transport failure; a blocked output queue is not filled with duplicate retries. Serial CONNECT is prefixed by an empty line to restore framing. The client must honor every CONNECT even when already running: suspend screen updates, request DATETIME, wait for its validated reply, then redraw current application state. Repeated CONNECT must not reset equipment state. DATETIME may also be requested during normal operation. Before an intentional disconnect or normal console shutdown the console attempts to send `{"REP":"DISCONNECT"}` as the final message. Both notifications carry no other fields. The Linux console makes a bounded best-effort output drain (up to 250 ms) before closing; delivery is not guaranteed. Unexpected connection loss cannot be reported over the failed link. The common streaming client callback reports `JAC_CONNECT` or `JAC_DISCONNECT` with ID zero, `JAC_END` and NULL after validating the entire line. No new wire commands or library API changes are introduced.

### 2.1 JSON communication mode

The operator selects **Verbose** or **Compact** (default) on the console's
Communications page. Save the selection with other connection settings. It
applies to both directions and all transports, including CONNECT, DATETIME,
automatic reconnect and DISCONNECT. Change mode only while disconnected;
the client must use the same mode. No detection or negotiation is required.

Compact messages retain the flat string-valued JSON format and LF framing.
Replace protocol field names and enumerated protocol values with their
permanent, globally unique two-uppercase-letter identifiers in
[`jac-client-keywords.h`](../libraries/common/jac-client-keywords.h).
The shared client library chooses its string representation at compile time;
there is no client-side conversion table or runtime translation. Applications
use the existing `JAC_*` constants and `jac_value_is()` for enumerated values.
The console expands incoming messages before dispatch and encodes outgoing
messages before transmission. TEXT, TITLE, TIMEZONE, numeric strings and
RGB values are not substituted; named HEIGHT values and style DEFAULT are
substituted. Known PLATFORM values have symbolic constants; additional
platform identifiers can be introduced by extending the dictionary.

```json
{"REQ":"SETSTYLE","ID":"12","FGCOLOR":"FFFFFF","BGCOLOR":"DEFAULT"}
{"RQ":"SS","ID":"12","FG":"FFFFFF","BG":"DF"}
```

The console uses readable verbose JSON for routine diagnostics and local
manual testing in the optional Linux developer build, in both modes,
with the existing password redaction rules.
Compact input that cannot be decoded is reported using its offending wire
text; errors after successful decoding show the expanded request. The
65,536-byte limit applies to incoming wire messages and their expanded form.
Compact mode is not encryption. Do not reuse or renumber assigned identifiers.
Physical hardware testing and actual flash and traffic savings are pending.

## 3. Screen construction and layout

The client application initiates screen construction. It clears the application area with `BLANK` and sends controls in layout order. The application may rebuild its screen at any time.

| Message | Parameters | Function |
|---|---|---|
| `REQ: BLANK` | None | Clear application screen and establish initial row |
| `REQ: NEWLINE` | Optional `WEIGHT` | Finish current row and begin next row |
| `REQ: ADDSPACE` | Optional `HEIGHT` or `WEIGHT` | Insert vertical space or weighted horizontal space |
| `REQ: ADDLINE` | Optional `HEIGHT` | Insert horizontal divider |

Controls are arranged left to right, top to bottom. `ADDSPACE` without `WEIGHT` and `ADDLINE` occupy separate rows and begin a new control row. `ADDSPACE` with `WEIGHT` inserts a horizontal spacer in the current row; `HEIGHT` and `WEIGHT` are mutually exclusive on this command. The console maintains the layout; the application need not retain a screen model.

### 3.1 Common parameters

| Parameter | Meaning | Default |
|---|---|---|
| `ID` | Screen-wide unique control identifier, including group IDs and radio button IDs | Required for interactive controls; optional for static text |
| `TEXT` | Label or displayed value | Empty string on creation |
| `GRAVITY` | `LEFT`, `CENTER`, `RIGHT` alignment | `LEFT` |
| `WEIGHT` | Relative layout allocation (nonnegative finite decimal string) | `0` (natural size) |
| `VALIGN` | `TOP`, `CENTER`, `BOTTOM`, `FILL` | `CENTER` |
| `SIZE` | `SMALL`, `MEDIUM`, `LARGE` text size | `MEDIUM` |

Use positive decimal integer strings for IDs, as in the original draft. Layout parameters apply where listed in the command tables. Existing `GRAVITY` behavior is retained; no new horizontal alignment modifier is needed.

### 3.1.1 Proportional layout

- Controls with zero or omitted WEIGHT retain natural size. Positive weights allocate the remaining horizontal space in proportion to their relative values, subject to minimum usable sizes. Weights are relative, not percentages: 1, 2, 1 is equivalent to 0.25, 0.5, 0.25.
- Weighted ADDSPACE inserts a flexible horizontal spacer with zero intrinsic width. Equal spaces on either side center a natural-width control; a space before a control moves it toward the right edge.
- NEWLINE WEIGHT applies to the row being finished, not the next row. Positive row weights allocate extra vertical space proportionally; zero or omitted weights retain natural row height. A row's natural height accommodates its tallest control.
- VALIGN controls vertical alignment within the allocated row; FILL occupies the available row height where the widget permits. Radio groups are treated as a single row item.
- Recalculate layout when the window changes size. Never automatically wrap rows, overlap controls or scale fonts. Show horizontal and vertical scrollbars only when required. Preserve minimum usable sizes.
- General explicit WIDTH and HEIGHT modifiers are deferred; existing spacer/divider HEIGHT and edit LENGTH remain supported.
- No embedded screen model or layout calculation is required. These optional fields are interpreted entirely by the console.

Implementation status: proportional allocation and VALIGN implemented in Linux; desktop validation passed; Raspberry Pi regression validation pending. Weighted buttons and lists fill their horizontal allocation when GRAVITY is omitted; an explicit GRAVITY retains alignment within the allocated slot. Fixed-shape controls may retain their intrinsic shape.

### 3.2 HEIGHT

Both spacer and divider accept named text line heights or nonnegative numeric logical-pixel values.

| Value | Interpretation |
|---|---|
| `SMALL` | Line height of SMALL text |
| `MEDIUM` | Line height of MEDIUM text |
| `LARGE` | Line height of LARGE text |
| `2` | Two logical pixels |
| `10` | Ten logical pixels |

The console translates logical pixels to physical display pixels. This permits compact layouts without tying them to a particular display density. `ADDSPACE` defaults to `MEDIUM`; `ADDLINE` defaults to `1`. For a named-height divider, draw a thin horizontal line centered in the allocated space; a numeric-height divider permits a compact line of the requested thickness. Exact rendering of named dividers is a console implementation detail.

```json
{"REQ":"BLANK"}
{"REQ":"ADDTEXT","TEXT":"JAC Blink Demo","SIZE":"LARGE","GRAVITY":"CENTER","WEIGHT":"1.0"}
{"REQ":"NEWLINE"}
{"REQ":"ADDSPACE","HEIGHT":"SMALL"}
{"REQ":"ADDLINE","HEIGHT":"2"}
```

## 4. Display elements

| Request | Required fields | Optional fields |
|---|---|---|
| `ADDTEXT` | None | `ID`, `TEXT`, `GRAVITY`, `WEIGHT`, `VALIGN`, `SIZE`, `FGCOLOR`, `BGCOLOR`, `BORDERCOLOR` |
| `SETTEXT` | `ID`, `TEXT` | None |

`ADDTEXT` creates a title, label, status indicator or other display value. An ID is necessary only if the application will reference the element later. `SETTEXT` replaces the displayed text without rebuilding the screen. Neither command produces a reply.

```json
{"REQ":"ADDTEXT","TEXT":"Temperature"}
{"REQ":"ADDTEXT","ID":"10","TEXT":"72 F","SIZE":"LARGE"}
{"REQ":"SETTEXT","ID":"10","TEXT":"73 F"}
```

### 4.1 Control styles

`FGCOLOR` specifies text color, `BGCOLOR` specifies the control background, and `BORDERCOLOR` specifies a visible control border. All three are optional on `ADDTEXT` and `ADDBUTTON`. Values are exactly six RGB hexadecimal digits without a prefix (uppercase canonical, lowercase accepted), or `DEFAULT` to use the current console theme. Omission on creation uses the theme. The style is console-side, persists through text changes, and is discarded when the control is removed. Other controls do not yet support these fields. Border thickness and geometry are console-defined; labels without native borders acquire a visible border only while the override is active. Screen-wide colors are deferred.

| Request | Required fields | Optional fields |
|---|---|---|
| `SETSTYLE` | `ID`, at least one style field | `FGCOLOR`, `BGCOLOR`, `BORDERCOLOR` |

`SETSTYLE` changes only the supplied properties of an existing text or button control. `DEFAULT` clears the corresponding override without changing other properties. All fields must be valid before any style is changed; invalid colors and unexpected fields produce INVALIDPARAM, missing fields MISSINGPARAM, unknown IDs UNKNOWNID, and unsupported controls INVALIDCONTROL. No reply or ACTION is generated on success. Native focus and interaction indicators remain console-specific. Applications specifying colors should choose readable foreground/background combinations.

```json
{"REQ":"ADDBUTTON","ID":"5","TEXT":"AC","FGCOLOR":"FFFFFF","BGCOLOR":"AA3333"}
{"REQ":"ADDTEXT","ID":"6","TEXT":"0.000","FGCOLOR":"99FF99","BGCOLOR":"202020"}
{"REQ":"SETSTYLE","ID":"5","BGCOLOR":"337744"}
{"REQ":"SETSTYLE","ID":"5","BGCOLOR":"DEFAULT"}
{"REQ":"SETSTYLE","ID":"5","BORDERCOLOR":"FFFFFF"}
{"REQ":"SETSTYLE","ID":"5","BORDERCOLOR":"DEFAULT"}
```

## 5. Interactive controls

All interactive controls require a unique ID. Creation and SET commands do not generate unsolicited ACTION messages. GET requests return an ACTION message with the requested value. Common layout defaults are defined in section 3.1. Optional creation fields need not be transmitted when defaults suffice.

### 5.1 Switches

| Request | Required fields | Optional fields |
|---|---|---|
| `ADDSWITCH` | `ID` | `TEXT`, `STATE`, `GRAVITY`, `WEIGHT`, `VALIGN`, `SIZE` |
| `SETSWITCH` | `ID`, `STATE` | None |
| `GETSWITCH` | `ID` | None |

`STATE` is `ON` or `OFF`; initial default is `OFF`. User changes and GET responses report the state.

```json
{"REQ":"ADDSWITCH","ID":"1","TEXT":"Power"}
{"REP":"ACTION","ID":"1","STATE":"ON"}
{"REQ":"SETSWITCH","ID":"1","STATE":"OFF"}
{"REQ":"GETSWITCH","ID":"1"}
{"REP":"ACTION","ID":"1","STATE":"OFF"}
```

### 5.2 Checkboxes

| Request | Required fields | Optional fields |
|---|---|---|
| `ADDCHECK` | `ID` | `TEXT`, `STATE`, `GRAVITY`, `WEIGHT`, `VALIGN`, `SIZE` |
| `SETCHECK` | `ID`, `STATE` | None |
| `GETCHECK` | `ID` | None |

Checkboxes use the same `STATE`, `ON` and `OFF` convention as switches, replacing the old `CHECKED` and `YES`/`NO` values. Default state is `OFF`. Checkboxes are independent of one another.

```json
{"REQ":"ADDCHECK","ID":"2","TEXT":"Red"}
{"REP":"ACTION","ID":"2","STATE":"ON"}
{"REQ":"SETCHECK","ID":"2","STATE":"OFF"}
{"REQ":"GETCHECK","ID":"2"}
{"REP":"ACTION","ID":"2","STATE":"OFF"}
```

### 5.3 Buttons

| Request | Required fields | Optional fields |
|---|---|---|
| `ADDBUTTON` | `ID` | `TEXT`, `GRAVITY`, `WEIGHT`, `VALIGN`, `SIZE`, `FGCOLOR`, `BGCOLOR`, `BORDERCOLOR` |
| `SETBUTTON` | `ID`, `TEXT` | None |
| `GETBUTTON` | `ID` | None |

A button is momentary and has no persistent state. A press reports only the ID; the old `STATE: CLICKED` is removed. GET returns the button label, distinguishable from a press by the presence of `TEXT`.

```json
{"REQ":"ADDBUTTON","ID":"5","TEXT":"Save"}
{"REP":"ACTION","ID":"5"}
{"REQ":"SETBUTTON","ID":"5","TEXT":"Save Settings"}
{"REQ":"GETBUTTON","ID":"5"}
{"REP":"ACTION","ID":"5","TEXT":"Save Settings"}
```

### 5.4 Editable text fields

| Request | Required fields | Optional fields |
|---|---|---|
| `ADDEDIT` | `ID` | `TEXT`, `TYPE`, `LENGTH`, `GRAVITY`, `WEIGHT`, `VALIGN`, `SIZE`, `LOG` |
| `SETEDIT` | `ID`, `TEXT` | None |
| `GETEDIT` | `ID` | None |

| TYPE | Input |
|---|---|
| `TEXT_NORMAL` | Ordinary text (default) |
| `TEXT_UPPER` | Uppercase text |
| `INTEGER` | Unsigned integer |
| `SIGNED_INTEGER` | Signed integer |
| `DECIMAL` | Unsigned decimal |
| `SIGNED_DECIMAL` | Signed decimal |
| `PASSWORD` | Masked text |

`LENGTH` specifies the maximum character count, including signs, decimal points, and all other characters (Unicode characters, not bytes). Omitting it imposes no application-specified limit; implementation safety limits still apply. Applications on small devices should supply a practical limit. The console enforces input type and length, and the application validates received values before use. Password masking and diagnostic log suppression are independently configurable; neither encrypts communications between JAC and the AVR.

Send an ACTION only when editing is completed (Enter or leaving the field) and the value has changed. Do not send individual keystrokes or duplicate completion events. GET retrieves current contents even while editing. Returned values always use `TEXT`, including numbers.

```json
{"REQ":"ADDEDIT","ID":"7","TEXT":"500","TYPE":"INTEGER","LENGTH":"4"}
{"REP":"ACTION","ID":"7","TEXT":"750"}
{"REQ":"SETEDIT","ID":"7","TEXT":"600"}
{"REQ":"GETEDIT","ID":"7"}
{"REP":"ACTION","ID":"7","TEXT":"600"}
```

#### 5.4.1 Password masking and diagnostic logging

`TYPE` and `LOG` are independent creation-time parameters. `TYPE: PASSWORD` masks characters displayed during entry; the actual unmasked value is returned to the application in `TEXT` on an ACTION or GETEDIT reply. `LOG` controls routine communications diagnostic visibility of the actual edit-field contents, not transmission or display behavior. It is available for every edit-field type.

| TYPE | LOG omitted | LOG explicitly YES | LOG explicitly NO |
|---|---|---|---|
| PASSWORD | Redact | Show actual value | Redact |
| All other input types | Show actual value | Show actual value | Redact |

Only `YES` and `NO` are valid LOG values. Explicit LOG overrides the default. The console maintains the effective policy with the control; SETEDIT does not change it. The AVR need not maintain a separate logging state.

```json
{"REQ":"ADDEDIT","ID":"7","TYPE":"PASSWORD","LOG":"NO"}
{"REQ":"ADDEDIT","ID":"8","TYPE":"INTEGER","LENGTH":"6","LOG":"NO"}
{"REQ":"ADDEDIT","ID":"9","TYPE":"PASSWORD","LOG":"YES"}
```

The third example intentionally enables plaintext diagnostic logging while retaining visual masking; applications should use this override only when appropriate. LOG is a console diagnostic policy, not a transport security mechanism. See Section 8.2 for mandatory redaction behavior.

### 5.5 Sliders

| Request | Required fields | Optional fields |
|---|---|---|
| `ADDSEEK` | `ID` | `MIN`, `MAX`, `LEVEL`, `LIVE`, `RATE`, `GRAVITY`, `WEIGHT`, `VALIGN` |
| `SETSEEK` | `ID`, `LEVEL` | None |
| `GETSEEK` | `ID` | None |

| Parameter | Default | Meaning |
|---|---|---|
| `MIN` | `0` | Minimum signed integer position |
| `MAX` | `100` | Maximum signed integer position |
| `LEVEL` | MIN | Current signed integer position |
| `LIVE` | `ON` | ON sends changes during movement; OFF sends final change on release |
| `RATE` | `10` | Maximum continuous updates per second |

The console coalesces intermediate changes to honor RATE and always transmits the final changed position (final release may bypass the rate limit). Keyboard adjustments are discrete completed changes when LIVE is OFF. Linux initial implementation limits RATE to 1–1000 and signed slider positions to -2147483647 through 2147483647, with MIN strictly less than MAX. No fractional positions initially. GET reports the current position. SET produces no unsolicited event.

```json
{"REQ":"ADDSEEK","ID":"8","MIN":"100","MAX":"1000","LEVEL":"500","LIVE":"ON"}
{"REP":"ACTION","ID":"8","LEVEL":"750"}
{"REQ":"SETSEEK","ID":"8","LEVEL":"600"}
{"REQ":"GETSEEK","ID":"8"}
{"REP":"ACTION","ID":"8","LEVEL":"600"}
```

### 5.5.1 Color picker (implemented in Linux; runtime testing pending)

| Request | Required fields | Optional fields |
|---|---|---|
| `ADDCOLOR` | `ID` | `COLOR`, `LIVE`, `RATE`, `SIZE`, `GRAVITY`, `WEIGHT`, `VALIGN` |
| `SETCOLOR` | `ID`, `COLOR` | None |
| `GETCOLOR` | `ID` | None |

COLOR is six hexadecimal RGB digits (canonical uppercase, no prefix); default `000000`. Use the platform's native color selection interface where practical. LIVE defaults to OFF; RATE defaults to 10 updates per second. With LIVE OFF, acceptance reports changed color once; cancel produces no event. With LIVE ON, report changed colors while adjusting, coalesce intermediate values and send the final changed value. If canceled, restore the original color and report that restoration if a different color was sent. GET reports the current value. SET changes color without an unsolicited ACTION. Transparency is deferred. Lowercase hexadecimal input is accepted and replies are uppercase. RATE accepts 1–1000 updates per second, as for sliders. While a live dialog is open, GET returns the preview color; with LIVE OFF it returns the committed color. SET closes an active dialog and supersedes its selection without ACTION; BLANK cancels pending preview updates and closes the dialog.

```json
{"REQ":"ADDCOLOR","ID":"15","COLOR":"FF0000","LIVE":"ON","RATE":"20"}
{"REP":"ACTION","ID":"15","COLOR":"FF6600"}
{"REQ":"SETCOLOR","ID":"15","COLOR":"00FF00"}
{"REQ":"GETCOLOR","ID":"15"}
{"REP":"ACTION","ID":"15","COLOR":"00FF00"}
```

### 5.5.2 Color display (implemented in Linux; runtime testing pending)

| Request | Required fields | Optional fields |
|---|---|---|
| `ADDCOLORDISPLAY` | None | `ID`, `COLOR`, `SHAPE`, `SIZE`, `GRAVITY`, `WEIGHT`, `VALIGN` |
| `SETCOLORDISPLAY` | `ID`, `COLOR` | None |

Noninteractive filled indicator; ID is optional for static displays. COLOR defaults to `000000`. SHAPE is `CIRCLE` (default) or `BOX`. Standard SMALL/MEDIUM/LARGE sizes (default MEDIUM), alignment and weight apply. No ACTION on creation or update.

```json
{"REQ":"ADDCOLORDISPLAY","ID":"16","COLOR":"00FF00","SHAPE":"CIRCLE","SIZE":"MEDIUM"}
{"REQ":"SETCOLORDISPLAY","ID":"16","COLOR":"FF0000"}
```

### 5.6 Radio groups

A radio group provides mutually exclusive selection. The application addresses the group as a single variable. The console handles mutual exclusion, without sending deselection messages.

| Request | Required fields | Optional fields |
|---|---|---|
| `RADIOGROUP` | `ID` | `ORIENTATION`, `WEIGHT`, `VALIGN` |
| `ADDRADIOBUTTON` | `ID` | `TEXT`, `STATE`, `SIZE` |
| `SETRADIOGROUP` | `ID`, `SELECTED` | None |
| `GETRADIOGROUP` | `ID` | None |

`ORIENTATION` is `HORIZONTAL` (default) or `VERTICAL`. Radio buttons are appended to the current group. `STATE` defaults to `OFF`; `ON` establishes initial selection. `SELECTED` contains the ID of the selected member, while the message `ID` contains the group ID. The application neither queries nor sets individual button states after creation. Both user selection and GET report the group ID and selected member ID.

```json
{"REQ":"RADIOGROUP","ID":"10","ORIENTATION":"HORIZONTAL"}
{"REQ":"ADDRADIOBUTTON","ID":"11","TEXT":"Slow"}
{"REQ":"ADDRADIOBUTTON","ID":"12","TEXT":"Medium","STATE":"ON"}
{"REQ":"ADDRADIOBUTTON","ID":"13","TEXT":"Fast"}
{"REP":"ACTION","ID":"10","SELECTED":"13"}
{"REQ":"SETRADIOGROUP","ID":"10","SELECTED":"11"}
{"REQ":"GETRADIOGROUP","ID":"10"}
{"REP":"ACTION","ID":"10","SELECTED":"11"}
```

Initial Linux implementation (subject to testing and review): the group closes on the next successful non-radio construction command or NEWLINE; BLANK removes all groups. An empty `SELECTED` represents no selection and SETRADIOGROUP with an empty selection clears it. If multiple initial buttons specify ON, the last one wins.

### 5.7 Selection lists

| Request | Required fields | Optional fields |
|---|---|---|
| `ADDLIST` | `ID` | `GRAVITY`, `WEIGHT`, `VALIGN`, `SIZE` |
| `ADDLISTITEM` | `ID`, `TEXT` | None |
| `SETLIST` | `ID`, `INDEX` | None |
| `GETLIST` | `ID` | None |
| `GETLISTTEXT` | `ID` | None |

Lists replace the Android-specific spinner commands. Items receive sequential zero-based indexes. The first item becomes selected automatically without an ACTION. All item storage and management reside on the console. Selection is by index, not text. User changes and GETLIST return INDEX; GETLISTTEXT explicitly retrieves the selected item's text (also useful for console-populated lists).

```json
{"REQ":"ADDLIST","ID":"20"}
{"REQ":"ADDLISTITEM","ID":"20","TEXT":"Every minute"}
{"REQ":"ADDLISTITEM","ID":"20","TEXT":"Every hour"}
{"REQ":"ADDLISTITEM","ID":"20","TEXT":"Every day"}
{"REQ":"SETLIST","ID":"20","INDEX":"1"}
{"REQ":"GETLIST","ID":"20"}
{"REP":"ACTION","ID":"20","INDEX":"1"}
{"REQ":"GETLISTTEXT","ID":"20"}
{"REP":"ACTION","ID":"20","TEXT":"Every hour"}
```

The Linux implementation returns `INDEX` of `-1` and empty `TEXT` for an empty list. `SETLIST` requires an existing zero-based item index; negative or out-of-range indexes are rejected without changing the selection. Appending items preserves the current selection except when the first item is added. Duplicate item text is permitted because indexes identify items. These empty-list and invalid-index rules are provisional pending testing.

## 6. Events, responses and ordering

`REP: ACTION` is used for both unsolicited user events and responses to control GET requests. The application may use the same processing path for both.

| Control | User event payload | GET response payload |
|---|---|---|
| Switch | `ID`, `STATE` | Same |
| Checkbox | `ID`, `STATE` | Same |
| Button | `ID` | `ID`, `TEXT` |
| Edit | `ID`, `TEXT` | Same |
| Slider | `ID`, `LEVEL` | Same |
| Radio group | `ID`, `SELECTED` | Same |
| List | `ID`, `INDEX` | `ID`, `INDEX` or `TEXT` according to request |

- User changes generate ACTION according to control-specific rules.
- Creating or modifying controls programmatically never generates unsolicited ACTION, including implicit changes such as radio deselection or initial list selection.
- A valid GET produces a response even when the requested value has not changed.
- Commands are executed in receive order: a GET following a SET observes the updated state.
- No routine ACK messages, sequence numbers or transaction tracking are required.
- User events can interleave with GET responses; applications should not assume an ACTION is necessarily a reply to their most recent command.

## 7. Console services

### 7.1 Temporary notification

`TOAST` shows a transient message outside normal application layout. Required `TEXT`; optional `DURATION` in milliseconds, default `2000`. No response. Linux accepts durations of 1–60000 milliseconds; a new notification replaces the current one and restarts its timer. Notifications appear over the console, independent of the selected page.

```json
{"REQ":"TOAST","TEXT":"Settings saved","DURATION":"3000"}
```

### 7.2 Date and time

`DATETIME` requests console local date and time by default. Optional `TIMEZONE` requests another zone. Return separate numeric strings to avoid requiring the application to dissect a formatted date string.

```json
{"REQ":"DATETIME"}
{"REP":"DATETIME","YEAR":"2026","MONTH":"11","DAY":"30","HOUR":"14","MINUTE":"31","SECOND":"0","WEEKDAY":"1"}
{"REQ":"DATETIME","TIMEZONE":"America/Chicago"}
```

Year is four digits, month 1–12, day 1–31 as valid for the month, hour 0–23, minute and second 0–59, weekday 1–7 (Monday–Sunday). Time zone identifiers should match those offered by the console. Invalid zones are logged as errors. Linux accepts valid GLib time zone identifiers, including the offered names.

### 7.3 Time zone lists

`LISTTIMEZONES` populates an existing list identified by `ID` with console-supported time zone names. The application uses GETLISTTEXT to obtain the selected name, and may use it in DATETIME. No unsolicited ACTION during population.

```json
{"REQ":"ADDLIST","ID":"30"}
{"REQ":"LISTTIMEZONES","ID":"30"}
{"REQ":"GETLISTTEXT","ID":"30"}
{"REP":"ACTION","ID":"30","TEXT":"America/Chicago"}
{"REQ":"DATETIME","TIMEZONE":"America/Chicago"}
```

Linux replaces existing items, selects the first entry without an ACTION, and sorts unique names alphabetically. Names come from the installed system time zone table (`zone.tab`, falling back to `zone1970.tab`), plus UTC. If neither table is available the request fails without modifying the list.

### 7.4 Console presentation and identification

The client may change only the window title with `SETTITLE`. TITLE is
required (a string, including an empty string); no additional fields are allowed.
The request does not change the visible page, navigation visibility or bottom
status controls and produces no reply. The startup title is JAC followed by the installed console version. A live
connection starts with that title until the client sets its own; disconnection
restores the default title (or the previous local test title in the optional
Linux developer build).

Navigation and bottom status controls default to expanded if no preference
has been saved. The operator toggles them with the title bar chevron; the
preference persists and this does not change the visible page or send a
protocol message.
Connection, disconnection, reconnection and screen painting never change this
visibility choice. Connection and activity LEDs and normal window controls
remain visible. The existing handshake and automatic page selection are unchanged.

```json
{"REQ":"SETTITLE","TITLE":"Greenhouse Controller"}
{"RQ":"TT","TI":"Greenhouse Controller"}
```

The old SETMODE request and MODE field are unsupported and produce errors.
The retired compact codes MO, BZ, AN and AY are reserved and must not be reused.

`GETCONSOLE` requires no additional fields. Reply with PLATFORM, VERSION (console version), WIDTH and HEIGHT (current available application display area in logical pixels, excluding window decorations and development controls). The dimensions refer to the application page allocation, not the physical monitor or total scrollable content. Zero indicates a dimension not yet allocated. No unsolicited resize reports are sent.

```json
{"REQ":"GETCONSOLE"}
{"REP":"GETCONSOLE","PLATFORM":"LINUX","VERSION":"0.0.0.43","WIDTH":"640","HEIGHT":"400"}
```

Platform identifiers include LINUX, ANDROID, WINDOWS and MACOS. Client applications should tolerate additional platform identifiers in future.

## 8. Diagnostics and error handling

### 8.1 Errors

| Code | Meaning |
|---|---|
| `INVALIDJSON` | Malformed JSON message |
| `UNKNOWNREQ` | Unrecognized request |
| `MISSINGPARAM` | Required parameter missing |
| `INVALIDPARAM` | Invalid parameter value |
| `UNKNOWNID` | Referenced control does not exist |
| `DUPLICATEID` | ID already exists |
| `INVALIDCONTROL` | Command incompatible with control type |

The console logs errors locally rather than sending unsolicited error messages back to the client application. Discard a malformed message and resume at the next LF; no restart or reset should be required. Invalid commands should not corrupt the application screen. A failed GET does not produce a successful ACTION response; applications that depend on GET must tolerate a missing response.

Example console log:

```text
ERROR: UNKNOWNID — Control 99 does not exist. | Request: {"REQ":"SETSWITCH","ID":"99","STATE":"ON"}
```

### 8.2 Communications log

The console provides a developer-accessible log with incoming and outgoing messages, highlighted protocol errors, a Log communications toggle, clear, save to file and bounded storage. REQ and REP identify direction independently of log annotations. Logging must not compromise normal console operation.

The Log communications toggle controls routine incoming REQ and outgoing REP traffic only. Connect/disconnect and informational events are always logged. Errors are logged independently of routine communications unless Ignore errors is checked (default unchecked). The Linux console persists both diagnostic preferences between sessions and restores them before auto-connect. Include the complete original offending request with every request-related error, including malformed syntax, trailing characters, unknown fields and protected edit-field values. Do not redact, normalize or truncate the request in an error entry. Invalid UTF-8 bytes may be represented as hexadecimal byte escapes for display. Ignore errors suppresses error entries and their JSON, not error counting, recovery, or informational entries. Bounded log retention still applies. Errors not associated with a request do not require a JSON payload. **Error logs can contain plaintext secrets, including in saved logs. Enable Ignore errors when this is unacceptable; it does not remove entries already recorded.** The Linux console increments its running error count for every detected error, including suppressed errors. 

#### 8.2.1 Edit-field log redaction (mandatory)

- Resolve the effective LOG policy before logging an ADDEDIT request, including any initial TEXT value. Do not log the raw request first.
- For an edit field with LOG:NO, replace its TEXT value with `[REDACTED]` in diagnostic copies of ADDEDIT, SETEDIT and all outgoing ACTION messages carrying its contents (both user events and GETEDIT replies). GETEDIT requests contain no field value and can be logged normally.
- Preserve direction, command, ID and other nonsensitive parameters. Redact only the diagnostic copy; the actual wire message and control contents remain unchanged.
- Apply redaction before storing, displaying, exporting or printing routine communications diagnostics and debug traces. Error entries are an explicit exception: preserve the entire rejected request as described in Section 8.2.
- Maintain the policy for the control's lifetime; clear it when BLANK removes the control or the console discards the application screen. A newly created control receives its own policy. LOG:YES does not override communications logging being disabled. Informational events must not disclose sensitive field values. Error entries explicitly bypass redaction.

Example diagnostic log (not wire traffic):

```text
RX: {"REQ":"ADDEDIT","ID":"7","TYPE":"PASSWORD","LOG":"NO","TEXT":"[REDACTED]"}
RX: {"REQ":"SETEDIT","ID":"7","TEXT":"[REDACTED]"}
TX: {"REP":"ACTION","ID":"7","TEXT":"[REDACTED]"}
RX: {"REQ":"GETEDIT","ID":"7"}
TX: {"REP":"ACTION","ID":"7","TEXT":"[REDACTED]"}
```

Password masking and log redaction do not encrypt serial, Bluetooth or TCP/IP communications. Sensitive values remain plaintext at the JAC protocol layer; transport security is separate.

### 8.3 Running error counter

The console displays a running error count in a corner of its own interface, visible even when the communications log is hidden or routine communications logging is disabled.

- Green when zero; red when nonzero. Always show the numeric count, not color alone.
- Increment for every detected protocol, connection or internal console error, regardless of communications logging state.
- Double-click (desktop) or double-tap (touch) to reset to zero.
- Resetting the counter does not clear the log.
- `BLANK` does not reset the counter.
- Counter is outside the application-defined screen and requires no embedded commands, storage or processing.

### 8.4 Security and communications

JAC does not provide built-in encryption, peer authentication, message integrity protection or access control. Its JSON messages are plaintext at the protocol layer. Password masking and routine diagnostic redaction are privacy features, not security mechanisms. Passwords and other sensitive values remain visible to anyone able to monitor unprotected traffic. Rejected requests can also appear unredacted in displayed or saved error logs (see Section 8.2).

Direct USB serial connections can reduce exposure by requiring access to the equipment. Bluetooth can support proximity-based operation, but range is not a security boundary; use appropriate pairing and encryption where supported. TCP/IP connections should be restricted to trusted networks or protected using established mechanisms such as VPNs or SSH tunnels. Do not expose an unprotected JAC endpoint directly to the public Internet. The Linux console implements serial (including USB serial), native Bluetooth Classic RFCOMM/SPP and TCP/IP.

Authentication, authorization, validation of operator commands and operational safety are the responsibility of the client application and deployment. JAC is not a security boundary or a safety-critical control system. The protocol intentionally leaves communications protection to the transport and deployment rather than imposing cryptographic overhead on resource-constrained clients.

### 8.5 Application Log

A separate, operator-owned, read-only text log receives application data.

```json
{"REQ":"LOGWRITE","TEXT":"2026-12-21 03:14\n"}
{"RQ":"LW","TX":"2026-12-21 03:14\n"}
```

The second example uses Compact JSON; permanent command code `LW` maps to
`LOGWRITE`. TEXT is required (empty is permitted); no ID or other fields
are accepted. Append the decoded UTF-8 text exactly, without adding a
timestamp, separator, newline, styling or reply. Multiple requests may
form one line. The client can only append; it cannot clear, read, save,
share or select the log page. These remain operator actions. The log
survives BLANK, screen changes, and connect/disconnect within the running
console, not console process termination. It is separate from communications
diagnostics. Routine communications diagnostics redact LOGWRITE TEXT;
rejected frames follow the existing unredacted error policy.

Both consoles support up to 1 MiB (1,048,576 UTF-8 bytes). A request that
would exceed the limit is rejected in full, preserving prior text; further
appends are rejected until the operator clears the log. The console displays
a visible full indication. Save and Copy export the exact retained text;
Android additionally supports Share; use Save/Share if the system clipboard cannot hold a large log. Because LOGWRITE has no acknowledgment,
a client must not treat transmission as confirmed storage or automatically
erase its own data after sending. The operator may clear the console log
before a new complete upload to avoid duplicates.

## 9. Future considerations (not initial implementation)

- Native JSON numeric and Boolean types; measure parser and library memory costs before adopting.
- Additional formatting: border color, styles for other controls, bold, italic, additional sizes and screen-wide themes.
- Button long-press and separate press/release events.
- Fractional slider positions.
- Optional application-enabled error reporting.
- Image upload in small chunks, console-side image caching and SHOWIMAGE for logos or graphics.
- Color picker transparency.
- Protocol version negotiation, if a practical need emerges.
- Multiple saved connection profiles and general explicit control dimensions.

## 10. Remaining implementation details and validation

The Linux console implements the approved commands (including SETSTYLE; initial color, border and button interaction checks passed on paul-i5). Desktop layout and physical Arduino serial smoke tests, including automatic connection and reconnection, have passed. Native AVR, Arduino and Linux client libraries are implemented. The Linux console supports serial, native Bluetooth Classic RFCOMM/SPP and TCP/IP. Physical transport and recovery tests have passed; draft 0.17 handshake recovery was subsequently verified on hardware UART. Further platform and release validation remains open. The following are open details, not additional approved requirements:

- Validate UTF-8 and 64 KiB receive/message limits over physical hardware; determine embedded buffer sizing and flow control under load.
- Numeric ranges, invalid input policies, unknown or duplicate JSON fields, and optional-field validation.
- Verify proportional allocation, vertical alignment, minimum sizes and scrolling across displays.
- Radio group termination and empty selections; empty list responses, invalid indexes and time zone population behavior, as noted above.
- Console scheduling under load, slider/color rate limiting and handling disconnected or slow transports.
- Manual development test entry is editable with predefined requests and bounded session history; sensitive edit values are not retained in history.
- Verify edit-field masking and LOG defaults/overrides for every input type, initial values, SETEDIT, user ACTION and GETEDIT replies; verify that routine communications entries in displayed and saved logs contain no protected values and wire messages remain unchanged; verify that rejected requests appear in full in error entries. Test malformed messages, BLANK/ID reuse, and communications logging disabled. Verify RX/TX suppression while errors and connection events continue to be recorded; verify Ignore errors suppresses error entries but not counting.
- Memory measurements on the Uno and testing against the updated original AVR demo.
- License notices for preserved third-party legacy code must be retained; the new project license does not automatically relicense historical third-party components.

## 11. Source reference and revision history

Historical prototype source in `legacy/JAC-0.1/` includes:

- `AVR/libNoter/JSON_utility.h`
- `AVR/JACdemo/` and `AVR/BT_Thermostat/`
- `Android/JSONGUIConsole/jni/jsonGUI.c` and Android Java sources

These provide implementation reference, not a normative JAC 1.0 specification. Git history retains draft 0.1 and its original protocol inventory.

| Revision | Date | Description |
|---|---|---|
| 0.1 | 2026-11-29 | Recovered original protocol inventory and source discrepancies |
| 0.2 | 2026-11-30 | Consolidated design review (then called JAC 2.0; subsequently designated JAC 1.0): REQ/REP, common defaults, relative/numeric heights, unified states, simplified button events, edit completion, slider options, group-based radio selection, lists and console services, asynchronous events, diagnostics and error counter |
| 0.3 | 2026-11-30 | Independent edit-field password masking and LOG policy; mandatory diagnostic redaction and validation requirements |
| 0.4 | 2026-11-30 | Designated the first official release JAC 1.0; original 2012–2013 implementation designated the JAC prototype; no protocol changes |
| 0.5 | 2026-11-30 | Communications-only logging toggle; always log errors and connection events |
| 0.6 | 2026-11-30 | Rename historical prototype directory to JAC-0.1; no wire protocol changes |
| 0.7 | 2026-11-30 | Offending JSON in safe error diagnostics; Ignore errors; LENGTH clarification; slider RATE; approved color picker/display and live behavior; future image support |

| 0.8 | 2026-11-30 | Complete unredacted offending requests in error entries; routine communications redaction unchanged |

| 0.9 | 2026-12-01 | Implement Linux color picker and displays; clarify active-dialog behavior and RGB normalization |

| 0.10 | 2026-12-01 | Implement group-based radio controls and document provisional selection and group closure behavior |

| 0.11 | 2026-12-01 | Implement selection lists; document provisional empty-list and index validation behavior |

| 0.12 | 2026-12-01 | Implement console services; document Linux notification limits and time zone population behavior |

| 0.13 | 2026-12-02 | Approve proportional layout, weighted spaces and rows, VALIGN, overflow policy, SETMODE and GETCONSOLE; implementation staged |

| 0.14 | 2026-12-02 | Implement Linux serial transport and define framing, startup, connection loss and receive limits; hardware validation pending |
| 0.15 | 2026-12-02 | Broaden client scope, plan Linux C client library, document security limitations and update validation status; no wire protocol changes |
| 0.16 | 2026-12-04 | Add unsolicited CONNECT and DISCONNECT notifications; no new REQ commands |
| 0.17 | 2026-12-12 | Require CONNECT/DATETIME startup synchronization across transports |
| 0.18 | 2026-12-13 | Optional foreground/background/border colors on text and buttons; SETSTYLE and DEFAULT |
| 0.19 | 2026-12-13 | Allow title-only SETMODE; default to application mode on connection and development mode on disconnection |
| 0.20 | 2026-12-15 | Operator-selected verbose or compact JSON communication; permanent two-letter dictionary and compile-time client representation |
| 0.21 | 2026-12-15 | Replace SETMODE with SETTITLE; presentation controls belong exclusively to the operator |
| 0.22 | 2026-12-21 | Add operator-owned Application Log with append-only LOGWRITE (LW) |
