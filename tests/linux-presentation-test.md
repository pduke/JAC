# Linux console — Phase 6 common operator presentation

## Build (Debian 12 / GTK 4.8+)

From the development repository:

```sh
cd ~/Documents/WebSites/gethub/JAC/consoles/Linux &&
make &&
make test-compact test-log-retention &&
./jac
```

The optional manual development tools are NOT built into this binary. To
exercise widget suites, command staging, and simulated info/errors:

```sh
cd ~/Documents/WebSites/gethub/JAC/consoles/Linux &&
make dev &&
./.build/dev/jac
```

This separate executable uses its own application ID and
`$XDG_CONFIG_HOME/jac-dev/config.json` (normally
`~/.config/jac-dev/config.json`). The normal console continues to use
`~/.config/jac/config.json` (or the configured XDG directory). Do not
connect both consoles to one client at the same time. Neither program
has the old Ctrl+J shortcut.

## Operator acceptance

1. Start the normal console with automatic connection disabled. If no
   toolbar preference exists, the navigation/status line starts visible.
   Connection / Device is selected. The three LEDs and the normal GTK
   window controls are visible. The LEDs are steady red when disconnected,
   amber when connecting/waiting, green after DATETIME, with gray idle
   TX/RX and amber/blue actual activity. The C indicator is 50% larger.
2. Use the title bar chevron to hide and restore the navigation and
   bottom status line on each page. Verify the chevron remains available,
   the current page and client title do not change, and Ctrl+J does not
   toggle the toolbar. Close/restart with each mode; verify persistence
   (JSON key `compact_toolbar`) and existing geometry/transport settings.
3. Open Diagnostics. Only Log communications, Ignore errors, Clear,
   Save and Connect/Disconnect appear above the scrolling log. The
   independent error counter is in the footer. There are no staging,
   simulated-error or test-suite controls in the normal binary.
4. Connect the calculator through TCP/IP, serial/USB CDC and RFCOMM SPP.
   Verify Compact and Verbose, Info and Easy as π, activity indicators,
   reconnect after a loss, and manual disconnect. The successful handshake
   selects Application. The Diagnostics Connect/Disconnect button operates
   the same session even with the toolbar hidden. Verify the old
   application screen is cleared after disconnection and title restored.
   Test a pending connection, including Disconnect to cancel it. Connection
   events must not alter the operator's chosen toolbar visibility.
5. Enable Log communications. INFO, accepted RX and queued TX display
   with millisecond timestamps and readable verbose JSON, even on Compact
   transport. Long messages wrap without 2048-character truncation. Scroll
   up while new messages arrive and confirm the log does not jump to the
   tail; return to the end to resume following. Save a snapshot, cancel a
   second save, and compare the exported text to the selected log entries.
   The snapshot is taken when Save is clicked. Clear removes entries but
   not the error count; double-click the footer error count to reset it.
6. Turn traffic logging off: INFO and errors still log. Enable Ignore
   errors: errors continue counting but are omitted from the log. Verify
   both preferences after restart, including with auto-connect enabled.
   Use the developer testing steps below for deterministic malformed
   requests, redaction, long messages and repeated errors.
7. Check window resizing and normal minimize, maximize, restore and close
   controls. On Connection / Device, the closed serial/Bluetooth dropdown
   ellipsizes long names, without truncating the underlying saved value.
   At very narrow widths fixed buttons may still require a larger window.
8. Exercise serial disconnect/reconnect with the ATmega328P, TCP with the
   i5 Linux calculator and Bluetooth with existing paired clients. Compare
   the experience to the Android operator console.

## Developer-only regression

Run the separate developer executable. In Diagnostics select Console
presentation, Paint Screen and exercise GETCONSOLE at different sizes.
Verify SETTITLE (including empty title), invalid old SETMODE and missing
TITLE errors, and unchanged toolbar state. The local test screen and
title are restored after a live disconnect. Check the separate preference
file and ensure normal operator preferences are not overwritten.

Use Test error and Test info to check filtering and error counts with
both logging preferences, including across restarts. Use dummy values
only, never real secrets. Check invalid requests are logged in full when
Ignore errors is off and suppressed when on; successful sensitive edit
values remain redacted.

For a long accepted request, paste a JSON ADDTEXT with a text field
longer than 2048 characters (or use a local client). Confirm the full
value appears in the log and saved snapshot. Multiple long requests
must evict complete old entries rather than retaining partial lines.
The retention budget is 1000 complete entries and 1,048,576 Unicode
characters including separators; invalid input bytes in errors are
escaped. The independent C test covers count and character boundaries
and ring wraparound, not actual GTK scrolling or file chooser behavior.

Remaining widget procedures are in [Manual test suites](linux-test-suites.md).
Actual GTK build and physical operator/developer acceptance are pending.


## Application appearance

Phase 7 adds an eight-pixel content inset on each side and locally saved
application themes on both consoles: Normal (previous native appearance),
Dark and High Contrast. Linux stores the name as `application_theme`
in the existing config.json; missing/unknown names fall back to Normal.
The palette is scoped to the application page only. Android stores the
same preference name in SharedPreferences. No new wire commands.

Build and test on the i5 desktop:

```sh
make -C consoles/Linux test-theme test-theme-gtk
make -C consoles/Linux
```

The first test checks preference names, fallback and CSS selector scope;
the second parses the shipped CSS using the installed GTK runtime (requires
a graphical session or xvfb-run). For physical acceptance:

1. Connect a calculator or JLOG. Verify all three themes and the inset,
   including narrow windows, scrollbars, buttons, sliders, switches and edits.
2. Change the theme in Configuration and return to Application. Verify
   client screen data and connection are retained. Diagnostics, Application
   Log and Configuration should retain their native appearance.
3. Verify JLOG's selected blue navigation button remains blue with white
   text in all themes. Test ADDTEXT and ADDBUTTON explicit color styling
   and SETSTYLE DEFAULT in the developer suite. An explicit client color
   may clash with another theme; the operator can return to Normal.
4. Switch to Normal and confirm native defaults return. Restart with a
   nondefault selection and verify it persists. Exercise reconnect and, in
   developer mode, live/local page restoration.
5. Repeat the equivalent theme tests on Android.

The independent Linux theme, log-retention and Bluetooth pairing host
tests passed. Native GTK build, GTK CSS parsing, actual rendering and
Android SDK build remain pending on the development host.

Update 02 (December 29): after physical visual testing, the Blue palette
was removed from both consoles because it reduced the distinction of
JLOG's explicit blue selected-navigation button. Normal, Dark and High
Contrast remain unchanged. An unrecognized preference falls back to Normal.


Update 03 (December 29): Linux momentary application buttons now use 1 px
margins on each side (2 px between adjacent buttons), a 26 px content
minimum and 6 px vertical padding, 5 px corner radius, and semibold text.
This brings GTK button presentation closer to the Android console without
altering client SIZE, WEIGHT, GRAVITY, VALIGN, or explicit colors. It applies
to Normal, Dark and High Contrast; other widgets and console navigation
are unchanged. Recheck JLOG and calculator in each theme, including
small windows, proportional button widths, selected client button colors
and scrolling. Host theme/layout style checks passed; native GTK rendering
and compilation are pending.

## Console version (December 29)

Run `make -C consoles/Linux test-version`. Compare `jac --version` with
the right-aligned version on the Appearance heading in Configuration. The
heading must show only the number 0.0.0.43, in regular weight, and the command
must print JAC 0.0.0.43 without DISPLAY. Install the Android APK and check the
same heading and default title. Check the heading at narrow window widths,
including enlarged Android text. Check GETCONSOLE on both platforms.
Package metadata must agree with the displayed version.
