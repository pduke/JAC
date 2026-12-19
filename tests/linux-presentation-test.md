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
