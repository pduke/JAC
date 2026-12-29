# JAC Android — Phase 6D/E, native GUI and presentation

Development milestone, not a release. The complete source checkout includes
Android updates 01–11. The independent screen command model, native Android
renderer, TCP session and protocol remain the foundation.

Supported application requests in this milestone:

- BLANK, NEWLINE, ADDSPACE, ADDLINE
- ADDTEXT, SETTEXT
- ADDBUTTON, SETBUTTON, GETBUTTON
- ADDSWITCH, SETSWITCH, GETSWITCH
- ADDCHECK, SETCHECK, GETCHECK
- ADDEDIT, SETEDIT, GETEDIT
- ADDSEEK, SETSEEK, GETSEEK
- SETSTYLE, SETTITLE, GETCONSOLE
- DATETIME (existing session implementation)

All creation/SET commands are silent except the specified GET responses.
Momentary button presses produce ACTION containing ID alone; GETBUTTON
produces ACTION with ID and TEXT. Shared ID registry; optional ID for text;
positive decimal IDs; no unsolicited events on creation or SET. Styles
are validated before mutation. BLANK invalidates old control instances;
a bounded 256-entry queue marshals operator presses to the session worker,
which checks the active instance token before sending. The session and model
survive activity recreation on rotation and are discarded on disconnect.
The renderer uses immutable snapshots, rebuilds when structure changes, and
updates existing values, text and style properties in place for SET requests.
Update 11 adds Android Switch, CheckBox, EditText and SeekBar controls. Edit
values are available to GETEDIT during typing; only changed, completed edits
send ACTION. Types and Unicode-code-point limits are validated by the model.
Password entries are masked separately from LOG policy. Sliders use signed
integer bounds, model-owned values and native touch interaction; LIVE:OFF
emits on release, LIVE:ON coalesces intermediate events at RATE and reports
the final value. For integer ranges wider than a native SeekBar's integer
span, touch positions are quantized while protocol GET/SET remain exact.
Control instance tokens and SET epochs invalidate stale queued events;
creation and SET do not generate ACTION. Editing, slider preview and
completion are distinct model operations, so GET sees the latest value.
Colors, radio groups, lists, time zone lists and remaining services are
subsequent compatibility work.

Horizontal allocation follows the Linux minimum-constrained relative
weight algorithm: natural-width unweighted controls, weighted controls and
spacers, no wrapping, and horizontal scrolling per row when the minimum
width exceeds the viewport. Vertical allocation uses native weighted rows
inside a fill-viewport vertical ScrollView; precise sizing, native button
minimums, font metrics, colors and cross-device layout still need physical
verification. Native Android button ripple feedback is retained.
GETCONSOLE dimensions reflect the shared page viewport in Android dp,
not the physical screen resolution. Unknown or not-yet-implemented
requests increment the error counter. Update 07 provides full optional communications logging, error handling
and export; see [Diagnostics](DIAGNOSTICS.md).
Initial model safety limits: 1024 rows and 1024 items per screen, with
a 256-entry operator action queue. These Android-specific limits are
development safeguards, not new wire protocol limits.

The communication settings now distinguish empty host and invalid port.
The host hint is descriptive rather than a sample IP address.

## Compact presentation (updates 05–06)

The 48 dp expanded toolbar has the connection and activity LEDs at the
left, the 16 sp client-supplied title in the middle, and navigation icons
at the right in Linux order: Application, Application Log, Diagnostics, Connection / Device.
The rightmost chevron hides or restores both navigation icons and the
bottom status line, matching the updated Linux console. The 32 dp compact
toolbar retains the LEDs, title and chevron. The choice is saved across
launches; first launch defaults to expanded. Toggling does not rebuild
the client screen, navigate away from the selected page or reconnect.
The status line shows the connection state at the left and total errors
at the right (green for zero, red for nonzero). The detailed connection
status also remains on the Connection / Device page. Selection is
highlighted and each icon has a tooltip and accessibility label. The
navigation icons use the same GNOME Adwaita symbolic artwork names as Linux JAC. Source SVGs,
attribution, and the CC BY-SA 3.0 US license are included separately from
the MIT-licensed application code.

The 12 dp connection lamp (C) is 50% larger in diameter than the 8 dp
TX and RX lamps. It is green when the JAC handshake is complete,
red when disconnected, and amber while connecting, waiting, retrying, or
disconnecting. TX is amber and RX blue when the corresponding transport
reports positive byte progress; otherwise they are gray. Each direction has
an independent 150 ms retriggerable hold, including partial messages.
Queuing a message alone does not trigger a lamp. Diagnostic message counters
retain their existing meanings.

All four pages share a retained, measured viewport; tab changes do not
recreate the application screen or request a redraw from the client.
Hidden diagnostic text is not reformatted on each refresh, unchanged labels
are not reassigned, and the configuration keyboard is dismissed when
leaving Connection / Device. Adjacent application buttons have a small 2 dp
gap, inside their weighted cells. Update 08 removes the duplicate
Diagnostics counter row and the informational text under Connect;
the bottom error counter remains the sole displayed count. The launcher
uses the existing JAC artwork in an adaptive icon. No changes to
protocol syntax or clients. Update 09 adds the shared Connect/Disconnect
button in Diagnostics and transport selection in Connection / Device;
Bluetooth pairing uses Android settings. See [Bluetooth](BLUETOOTH.md).
Update 10 adds USB serial with port selection, baud, data bits, stop bits,
parity and flow control. Only the selected transport fields are displayed;
USB settings persist independently of TCP/Bluetooth. See [USB serial](USB.md).

## Tests
From the development machine:
```bash
cd ~/Documents/WebSites/gethub/JAC/consoles/Android &&
sh tests/test-protocol.sh &&
sh tests/test-screen.sh &&
sh tests/test-session.sh &&
./gradlew assembleDebug
```
The independent Java tests cover command validation, style atomicity,
layout allocation, stale control invalidation, Android identification and
real TCP loopback ACTION/GETBUTTON/GETCONSOLE replies in both modes.
The session tests also check independent activity pulses, expiration,
reset, timer wraparound, backpressure and actual partial byte transfers.
The December 17, 2026 host run passed 433 protocol, 51 screen and
119 session checks (603 total). The native APK build, deployment and
calculator demonstration worked on the physical OnePlus 11. The operator
approved the update 06 appearance; systematic layout, accessibility,
LED timing, persistence, rotation and reconnect regression across Android
versions and screen sizes remain open.

## Physical jclock test (Update 11)

With jclock-avr Update 05 already verified on Linux, disconnect Linux and
connect Android via Bluetooth in Compact mode. Confirm the manual brightness
slider, Automatic day/night and 12-hour switches, both editable HH:MM fields,
day/night brightness sliders, Apply Brightness and Save Settings. Save must
receive two GETEDIT replies and report Settings saved. Check a scheduled
brightness transition without JAC attached, then reconnect. Check the same
APK with jcalc and test Verbose separately. Inspect Diagnostics for unexpected
errors, and verify native edit input, slider release, rotation and reconnect.
Host tests cover both wire modes; native Android compilation, presentation and
hardware acceptance for Update 11 remain to be verified.

## Physical calculator test

<img src="images/oneplus-calculator-update05.webp" alt="Actual OnePlus 11 screenshot of Android development update 05 connected to the Linux calculator" width="40%" align="right">

Use the existing Linux Calculator with Compact JSON and TCP port 50000.
Install the new debug APK and connect. The existing client should paint
its scientific calculator dynamically. Test arithmetic, scientific functions,
Easy as Pi, Info, DEG/RAD, reconnect and portrait/landscape rotation.
Check repeated Application/Diagnostics/Connection switching, the right
chevron toggle and restored preference after relaunch, the bottom status
and error counter, and the size and idle/active behavior of the three LEDs.
Confirm that both toggle directions preserve calculator values and do not
interrupt the session; test in portrait and landscape.
The app is a console, not an Android-specific calculator implementation.
No modifications to the Linux console, calculator or clients are required.
The screenshot records the actual update 05 demonstration; the update 06
toolbar subsequently moved the LEDs to the left, changed navigation order,
and added the chevron and footer.

<br clear="all">

Remaining work: remaining widget inventory and console services,
physical edit-widget masking/redaction and slider event acceptance, operational disconnected screen,
further presentation/accessibility and layout parity testing,
broader Bluetooth SPP physical regression and initial USB serial hardware
acceptance. The initial
SPP calculator demonstrations on four physical peers passed on December 19;
see [Bluetooth](BLUETOOTH.md).

## Application Log

The document icon opens the independent read-only, scrollable application
text log. Clear, Copy, Save and Share are operator actions. Screen redraws,
reconnects and activity rotation retain the text during console process
lifetime; terminating the process does not. Save important data before exit.
See protocol draft 0.22 for the 1 MiB UTF-8 retention boundary.


## Operator application themes (Phase 7)

Configuration / Connection & Device offers Normal, Dark and High Contrast. The selection persists in Android SharedPreferences under
`application_theme`. Normal restores the former native look; the remaining
themes color the application page, buttons, labels, divider lines, switches,
checkboxes, edit fields and sliders. Explicit client text/button colors
take precedence; DEFAULT inherits the selected palette. Changing a theme
updates appearance in-place, not the immutable screen model, tokens,
gesture state or session. Other console pages retain their existing theme.
No protocol or embedded application change is required.

Host theme tests verify names, fallback, palette defaults and explicit
client color precedence. The actual Android View rendering, preference
restoration and APK build require the Android development environment and
device acceptance; exercise all three themes on a connected JLOG or
calculator, return to Normal, restart, and verify no new protocol errors.
