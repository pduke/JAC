# JAC Protocol

**JSON Automation Console (JAC 2.0)**  
Working draft 0.1 — November 29, 2026  
Original JAC design: Paul Duke, 2012–2013

## 1. Purpose

JAC provides a general-purpose graphical user interface for an embedded application. The application creates and manages the interface by sending JSON messages to a console. The console renders controls and returns user actions and requested information. Application-specific logic resides in the application, not the console.

This first draft inventories the recovered JAC 1.0 functionality as the starting point for JAC 2.0. Examples describe the intended interface as recovered from source; known implementation defects and unresolved design choices are identified separately. No new wire commands are introduced here.

## 2. Communications

The application and console communicate bidirectionally. Original transport: Bluetooth serial. Planned JAC 2.0 transports: USB serial, Bluetooth and TCP/IP. The message vocabulary is independent of the transport.

- Each message is one JSON object followed by a newline (LF).
- JSON object fields use uppercase names. `EXE` identifies the command or event.
- Original messages use string values, including numeric values and states.
- `ID` identifies a control. Use unique positive decimal integer strings for addressable controls; a text label can omit `ID` or use `"0"` if it will not be updated.
- Examples show one object per line; the newline terminator is implicit.
- JSON strings must be correctly escaped. Encoding, maximum message size, validation and error behavior for JAC 2.0 remain to be specified. The old AVR buffer sizes are implementation constraints, not protocol limits.

### Direction notation

- **A → C:** application to console.
- **C → A:** console to application.

## 3. Screen construction and common parameters

A screen is a vertically arranged sequence of horizontal rows. Controls are appended in message order. `BLANK` clears the screen and establishes an initial row. `NEWLINE` begins another row; `ADDSPACE` and `ADDLINE` insert separate rows and start a new control row. Radio groups are nested containers.

| Parameter | Meaning | Values / notes |
|---|---|---|
| `EXE` | Command or event | See command reference |
| `ID` | Control identifier | Unique positive integer string for addressable controls |
| `TEXT` | Label, text or value | JSON string |
| `GRAVITY` | Text/control alignment | `LEFT`, `CENTER`, `RIGHT`; native default `LEFT` |
| `WEIGHT` | Relative layout weight | Nonnegative decimal string; original Android uses wrap-content plus weighted remaining space, not exact percentage width |
| `SIZE` | Relative font size | `SMALL`, `MEDIUM`, `LARGE`; native default `MEDIUM` |
| `HEIGHT` | Spacer or divider height | Numeric string; original header describes pixels |
| `STATE` | Switch or button event state | `ON`, `OFF`, or button event `CLICKED` |
| `CHECKED` | Checkbox state | `YES`, `NO` |
| `SELECTED` | Radio button state | `YES`, `NO` |
| `LEVEL` | Slider position | Integer string, normally 0 through `MAX` |
| `MAX` | Slider maximum | Nonnegative integer string |
| `LENGTH` | Edit field maximum character count | Positive integer string |
| `TYPE` | Edit input type | See section 5.3 |
| `ORIENTATION` | Radio group arrangement | `HORIZONTAL`, `VERTICAL`; default horizontal |
| `INDEX` | Selection list position | Zero-based integer string |
| `TIMEZONE` | Requested timezone | Documented in original header, not implemented by recovered clock handler |

In the command tables below, **Fields** lists functional inputs; **Layout** lists applicable layout fields. Native controls generally default missing layout fields, while the original Java spinner constructor explicitly reads all three layout fields. Supply the full spinner layout fields for compatibility. Exact required/default field rules for JAC 2.0 are pending review.

## 4. Screen and text commands

All commands in this section are A → C. No explicit reply is defined by the original implementation.

| EXE | Fields | Function |
|---|---|---|
| `BLANK` | — | Clear/recreate the screen |
| `NEWLINE` | — | Start a new row |
| `ADDSPACE` | `HEIGHT` | Insert vertical space |
| `ADDLINE` | `HEIGHT` | Insert a horizontal divider |
| `TOAST` | `TEXT` | Display a temporary message |
| `ADDTEXT` | `TEXT`, optional `ID`; layout: `GRAVITY`, `WEIGHT`, `SIZE` | Add a text label or display value |
| `SETTEXT` | `ID`, `TEXT` | Replace text of an existing addressable label |

```json
{"EXE":"BLANK"}
{"EXE":"ADDTEXT","TEXT":"JAC Demo","GRAVITY":"CENTER","WEIGHT":"1.0","SIZE":"LARGE"}
{"EXE":"NEWLINE"}
{"EXE":"ADDSPACE","HEIGHT":"10"}
{"EXE":"ADDLINE","HEIGHT":"2"}
{"EXE":"ADDTEXT","ID":"100","TEXT":"Ready"}
{"EXE":"SETTEXT","ID":"100","TEXT":"Running"}
{"EXE":"TOAST","TEXT":"Configuration saved"}
```

## 5. Interactive controls

Create, read and modify commands are A → C. `ACTION` messages are C → A. A read request generally returns the same `ACTION` envelope used for user events. There is no separate request correlation identifier in the original protocol.

### 5.1 Switch

| EXE | Fields | Function / response |
|---|---|---|
| `ADDSWITCH` | `ID`, `TEXT`, `STATE`; layout: `GRAVITY`, `WEIGHT`, `SIZE` | Create ON/OFF switch |
| `GETSWITCH` | `ID` | Return `ACTION` with `ID`, `STATE` |
| `SETSWITCH` | `ID`, `STATE` | Set state |

```json
{"EXE":"ADDSWITCH","ID":"1","TEXT":"Power","STATE":"OFF","GRAVITY":"RIGHT","WEIGHT":"1.0","SIZE":"LARGE"}
{"EXE":"GETSWITCH","ID":"1"}
{"EXE":"SETSWITCH","ID":"1","STATE":"ON"}
```

User change or intended read response:

```json
{"EXE":"ACTION","ID":"1","STATE":"ON"}
```

`STATE` is `ON` or `OFF`. Original programmatic state changes may trigger checked-change callbacks. The getter has a source defect (section 10).

### 5.2 Checkbox

| EXE | Fields | Function / response |
|---|---|---|
| `ADDCHECK` | `ID`, `TEXT`, `CHECKED`; layout: `GRAVITY`, `WEIGHT`, `SIZE` | Create checkbox |
| `GETCHECK` | `ID` | Return `ACTION` with `ID`, `CHECKED` |
| `SETCHECK` | `ID`, `CHECKED` | Set checked state |

```json
{"EXE":"ADDCHECK","ID":"2","TEXT":"Blink","CHECKED":"NO","GRAVITY":"LEFT","WEIGHT":"0.0","SIZE":"MEDIUM"}
{"EXE":"GETCHECK","ID":"2"}
{"EXE":"SETCHECK","ID":"2","CHECKED":"YES"}
```

User change or intended read response:

```json
{"EXE":"ACTION","ID":"2","CHECKED":"YES"}
```

`CHECKED` is `YES` or `NO`. Original programmatic changes may trigger callbacks. The getter has a source defect (section 10).

### 5.3 Edit field

| EXE | Fields | Function / response |
|---|---|---|
| `ADDEDIT` | `ID`, `TEXT`, `LENGTH`, `TYPE`; layout: `GRAVITY`, `WEIGHT`, `SIZE` | Create a single-line editable field |
| `GETEDIT` | `ID` | Return `ACTION` with `ID`, `TEXT` |
| `SETEDIT` | `ID`, `TEXT` | Replace editable text |

```json
{"EXE":"ADDEDIT","ID":"3","TEXT":"10","LENGTH":"3","TYPE":"INTEGER","GRAVITY":"RIGHT","WEIGHT":"0.0","SIZE":"LARGE"}
{"EXE":"GETEDIT","ID":"3"}
{"EXE":"SETEDIT","ID":"3","TEXT":"25"}
```

Read response:

```json
{"EXE":"ACTION","ID":"3","TEXT":"25"}
```

Original edit fields do not automatically send changes while the user types. An application can provide a button to request the completed value with `GETEDIT`.

| TYPE | Intended input | Recovered Android behavior |
|---|---|---|
| `TEXT_NORMAL` | Ordinary text | No explicit type handler; default input |
| `TEXT_UPPER` | Uppercase text | Header definition only; no explicit uppercase enforcement |
| `INTEGER` | Unsigned integer | Numeric input mode |
| `SIGNED_INTEGER` | Signed integer | Numeric input with sign |
| `DECIMAL` | Unsigned decimal | Numeric input with decimal point |
| `SIGNED_DECIMAL` | Signed decimal | Numeric input with sign and decimal point |
| `PASSWORD` | Masked text | Explicit Java handler; absent from AVR header |

`LENGTH` sets maximum input length and is used for sizing the original edit box. Input modes are not a substitute for application-side validation. Password masking does not encrypt messages; whether to retain this type is open.

### 5.4 Button

| EXE | Fields | Function / response |
|---|---|---|
| `ADDBUTTON` | `ID`, `TEXT`; layout: `WEIGHT`, `SIZE` | Create pushbutton |
| `GETBUTTON` | `ID` | Return `ACTION` with `ID`, `TEXT` (button label) |
| `SETBUTTON` | `ID`, `TEXT` | Change button label |

```json
{"EXE":"ADDBUTTON","ID":"4","TEXT":"SET","WEIGHT":"0.0","SIZE":"SMALL"}
{"EXE":"GETBUTTON","ID":"4"}
{"EXE":"SETBUTTON","ID":"4","TEXT":"SAVE"}
```

Click event and read response, respectively:

```json
{"EXE":"ACTION","ID":"4","STATE":"CLICKED"}
{"EXE":"ACTION","ID":"4","TEXT":"SAVE"}
```

The recovered native click handler uses `STATE: CLICKED`, not `CLICKED: YES` as stated in the AVR header. Compatibility choice pending.

### 5.5 Slider (seek bar)

| EXE | Fields | Function / response |
|---|---|---|
| `ADDSEEK` | `ID`, `LEVEL`, `MAX`; layout: `WEIGHT` | Create slider |
| `GETSEEK` | `ID` | Intended: return `ACTION` with `ID`, `LEVEL` |
| `SETSEEK` | `ID`, `LEVEL` | Set position |

```json
{"EXE":"ADDSEEK","ID":"5","WEIGHT":"1.0","LEVEL":"16","MAX":"50"}
{"EXE":"GETSEEK","ID":"5"}
{"EXE":"SETSEEK","ID":"5","LEVEL":"20"}
```

User movement or intended read response:

```json
{"EXE":"ACTION","ID":"5","LEVEL":"20"}
```

The native slider callback sends events for user-originated changes, not programmatic changes. The original dispatcher incorrectly routes `GETSEEK` to the setter; a separate getter function exists. See section 10.

### 5.6 Radio buttons

| EXE | Fields | Function |
|---|---|---|
| `RADIOGROUP` | `ORIENTATION`; layout: `WEIGHT` | Create a group of mutually exclusive radio buttons |
| `ADDRADIOBUTTON` | `ID`, `TEXT`, `SELECTED`; layout: `GRAVITY`, `WEIGHT`, `SIZE` | Append a radio button to the current group |

```json
{"EXE":"RADIOGROUP","ORIENTATION":"HORIZONTAL","WEIGHT":"1.0"}
{"EXE":"ADDRADIOBUTTON","ID":"10","TEXT":"Red","SELECTED":"YES","WEIGHT":"1.0","SIZE":"MEDIUM"}
{"EXE":"ADDRADIOBUTTON","ID":"11","TEXT":"Blue","SELECTED":"NO","WEIGHT":"1.0","SIZE":"MEDIUM"}
```

Selection changes may produce both deselection and selection events:

```json
{"EXE":"ACTION","ID":"10","SELECTED":"NO"}
{"EXE":"ACTION","ID":"11","SELECTED":"YES"}
```

Event order is not guaranteed by this draft. No dedicated radio read/set commands exist in the recovered dispatcher. The group itself has no wire ID; a new `RADIOGROUP` establishes the current group.

### 5.7 Selection list (spinner)

| EXE | Fields | Function / response |
|---|---|---|
| `ADDSPINNER` | `ID`; layout: `GRAVITY`, `WEIGHT`, `SIZE` | Create an empty selection list |
| `ADDSPINNERTEXT` | `ID`, `TEXT` | Append a list item |
| `SELECTSPINNERINDEX` | `ID`, `INDEX` | Select item by zero-based index |
| `SELECTSPINNERTEXT` | `ID`, `TEXT` | Select item by matching text |
| `SPINNERGETTEXT` | `ID` | Retrieve selected text |
| `SPINNERGETTIMEZONES` | `ID` | Append available host timezone identifiers |

```json
{"EXE":"ADDSPINNER","ID":"20","GRAVITY":"LEFT","WEIGHT":"1.0","SIZE":"MEDIUM"}
{"EXE":"ADDSPINNERTEXT","ID":"20","TEXT":"1 Min"}
{"EXE":"ADDSPINNERTEXT","ID":"20","TEXT":"5 Min"}
{"EXE":"SELECTSPINNERINDEX","ID":"20","INDEX":"1"}
{"EXE":"SELECTSPINNERTEXT","ID":"20","TEXT":"1 Min"}
{"EXE":"SPINNERGETTEXT","ID":"20"}
```

Selection event (C → A):

```json
{"EXE":"ACTION","ID":"20","INDEX":"1"}
```

Read response (C → A):

```json
{"EXE":"SPINNERGETTEXT","TEXT":"1 Min"}
```

The original read response omits the control ID. The original Java selection listener does not distinguish programmatic from user changes. Initial item population may also generate a selection callback. For timezone lists, the console supplies the identifiers from its host environment; ordering is not specified.

```json
{"EXE":"ADDSPINNER","ID":"21","GRAVITY":"LEFT","WEIGHT":"1.0","SIZE":"MEDIUM"}
{"EXE":"SPINNERGETTIMEZONES","ID":"21"}
{"EXE":"SELECTSPINNERTEXT","ID":"21","TEXT":"US/Central"}
```

## 6. Host services

### 6.1 Date and time

A → C:

```json
{"EXE":"DATETIME"}
```

C → A (illustrative Sunday date):

```json
{"EXE":"DATETIME","DATETIME":"2026-11-29,1,12:30:00"}
```

The recovered Java implementation returns `yyyy-MM-dd,weekday,kk:mm:ss` in the host local timezone. Weekday is 1 for Sunday through 7 for Saturday, with 0 possible if the localized day abbreviation is not recognized. The Java `kk` hour format is 1–24, including 24 at midnight. The header instead describes a space-separated date/time and an optional `TIMEZONE` argument; the recovered native handler does not read that argument. Both format and timezone support require a JAC 2.0 decision.

## 7. Console-originated messages

| EXE | Fields | Trigger / purpose |
|---|---|---|
| `SCREEN` | — | Request application to construct/reconstruct the interface |
| `ACTION` | `ID` plus `STATE`, `CHECKED`, `SELECTED`, `LEVEL`, `TEXT` or `INDEX` | Control event or read response, as defined above |
| `DATETIME` | `DATETIME` | Reply to clock request |
| `SPINNERGETTEXT` | `TEXT` | Reply to selected-text request |

```json
{"EXE":"SCREEN"}
```

The application responds to `SCREEN` by sending the commands necessary to construct its interface, normally beginning with `BLANK`. The console does not need prior knowledge of the application. There is no explicit screen-complete message in the recovered command dispatcher.

## 8. Example application exchange

The following illustrative exchange demonstrates the separation of UI and application logic. Prefixes indicating direction are explanatory, not transmitted.

```text
C → A  {"EXE":"SCREEN"}
A → C  {"EXE":"BLANK"}
A → C  {"EXE":"ADDTEXT","TEXT":"Blink rate","SIZE":"LARGE"}
A → C  {"EXE":"NEWLINE"}
A → C  {"EXE":"ADDSEEK","ID":"5","WEIGHT":"1.0","LEVEL":"16","MAX":"50"}
A → C  {"EXE":"ADDTEXT","ID":"100","TEXT":"16"}
C → A  {"EXE":"ACTION","ID":"5","LEVEL":"20"}
A → C  {"EXE":"SETTEXT","ID":"100","TEXT":"20"}
```

The application changes its own blink rate upon receiving the slider event and separately tells the console to update the displayed number. The console has no built-in knowledge of that relationship.

## 9. Command inventory

31 recognized application-to-console command names: 25 dispatched in native C and 6 handled in Java. Four console-to-application message names, two of which are also application commands.

| Group | Count | Commands |
|---|---:|---|
| Screen and text | 7 | BLANK, NEWLINE, ADDSPACE, ADDLINE, TOAST, ADDTEXT, SETTEXT |
| Switch | 3 | ADDSWITCH, GETSWITCH, SETSWITCH |
| Checkbox | 3 | ADDCHECK, GETCHECK, SETCHECK |
| Edit | 3 | ADDEDIT, GETEDIT, SETEDIT |
| Button | 3 | ADDBUTTON, GETBUTTON, SETBUTTON |
| Slider | 3 | ADDSEEK, GETSEEK, SETSEEK |
| Radio | 2 | RADIOGROUP, ADDRADIOBUTTON |
| Selection list | 6 | ADDSPINNER, ADDSPINNERTEXT, SELECTSPINNERINDEX, SELECTSPINNERTEXT, SPINNERGETTEXT, SPINNERGETTIMEZONES |
| Host services | 1 | DATETIME |

## 10. Original implementation discrepancies and defects

| Area | Recovered evidence | JAC 2.0 disposition |
|---|---|---|
| Button event | Header says `CLICKED: YES`; native handler sends `STATE: CLICKED` | Review compatibility |
| Slider event | Header example says `CLICKED: YES`; native handler sends `LEVEL` | Use actual behavior as baseline |
| Radio event | Header example says `CHECKED`; native sends `SELECTED` | Use actual behavior as baseline |
| Spinner event | Header says `POSITION`; native sends `INDEX` | Use actual behavior as baseline |
| GETSEEK | Dispatcher invokes `exeSetSeek` rather than `exeGetSeek` | Correct in new implementation, subject to review |
| GETSWITCH / GETCHECK | Native getters delete incoming JSON reference before extracting ID; GETCHECK also deletes a view reference twice | Do not copy defect; test getters |
| DATETIME | Header and Java return formats differ; timezone argument unused | Decide canonical representation |
| Edit types | `TEXT_UPPER` has no explicit handler; `PASSWORD` exists only in Java | Decide supported types |
| SET events | Switch/check and spinner can emit callbacks for programmatic updates; slider suppresses them | Define consistent event policy |
| Weight | Header describes a percentage; native implementation uses Android layout weights | Specify portable layout semantics |
| Additional commands | Switch/check/button getters and setters exist in Android but are absent in AVR utility header | Include in library review |
| Response identity | Spinner text response omits ID; ACTION does not distinguish read response from user event | Review correlation requirements |

The original code also contains application-signature/package checks and platform-specific JNI reference management. These are implementation details, not protocol features, and need not be carried into the portable console.

## 11. Decisions pending for JAC 2.0

- Retain original command names or make deliberate naming changes before implementation.
- Keep string-valued fields or permit native JSON numbers and booleans.
- Define encoding, LF/CRLF acceptance, maximum message length, malformed-message handling and escaping.
- Specify required fields, defaults, valid ranges, duplicate/unknown IDs, and unknown commands.
- Specify portable layout behavior, especially weight, spacer units and font sizes.
- Decide whether programmatic updates send events and whether read responses need explicit correlation.
- Define date/time format, timezone support and supported edit types.
- Define connection/reconnection and screen-redraw lifecycle, and whether screen construction needs an explicit completion command.
- Decide whether a version/capability exchange, error messages or acknowledgments are necessary.
- Address transport security separately, particularly for TCP/IP and sensitive text fields.

These are discussion items, not approved changes. Original source remains unchanged.

## 12. Source references and verification status

Source archive: `JAC-Archive.zip`, recovered November 2026. Paths are relative to its `JAC-Archive/` root.

- `AVR/libNoter/JSON_utility.h` — AVR message definitions, examples, construction/parsing and serial utilities.
- `Android/JSONGUIConsole/jni/jsonGUI.c` — native command dispatcher, control implementations, event handlers and date/time response.
- `Android/JSONGUIConsole/src/app/QaR5SWZFLJ/jsonguiconsole/ControlActivity.java` — spinner commands, callbacks, edit input types, date/time formatting and newline termination.
- `Android/JSONGUIConsole/src/app/QaR5SWZFLJ/jsonguiconsole/MainActivity.java` — console SCREEN request.
- `AVR/JACdemo/JACdemo.c` and `AVR/BT_Thermostat/BT_Thermostat.c` — application examples for subsequent cross-check and regression testing.

This draft is based on static source inspection. The original Android application has not been built or executed for this analysis. The application examples have not yet been exhaustively cross-checked against every command. Intended behavior and known source discrepancies are explicitly identified. No JAC 2.0 implementation or compatibility tests have been completed.
