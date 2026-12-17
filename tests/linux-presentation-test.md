# Linux console presentation test — draft 0.21

1. Start JAC with automatic connection disabled. Verify Communications opens,
   navigation and bottom status are hidden and all three LEDs are visible.
2. Press Ctrl+J to reveal controls; navigate all three pages. Press Ctrl+J
   again on each page: only visibility changes, never the current page.
   Hold the shortcut down: a single press must not repeatedly toggle.
   Ctrl+Alt+J must no longer toggle. Closing and reopening starts hidden.
3. In Diagnostics select Console presentation and Paint Screen. GETCONSOLE
   must return the allocated display dimensions and version. Resize and repeat.
4. Send valid SETTITLE requests (including empty title); verify the title only
   changes. Repeat with navigation hidden. Use the invalid requests in the
   suite to verify errors for missing TITLE, old SETMODE, unexpected MODE and
   GETCONSOLE with ID, without changing presentation or title.
5. Connect the calculator with controls hidden, then repeat with controls
   visible. Successful DATETIME selects Application; Info and Pi screens
   must not change the visibility. Disconnect manually and through physical
   device loss; exercise automatic reconnect, cancellation and failed
   connections. Visibility must remain exactly as the operator selected.
   The local test title is restored on disconnect, live title on reconnect.
6. Exercise serial, USB CDC, Bluetooth and TCP; check TX/RX LEDs and
   diagnostics. Normal titlebar window controls remain visible.
7. On Communications select a long serial device path. Shrink to the
   calculator's normal width; the closed dropdown should ellipsize while
   Connect/Disconnect remains accessible without unnecessary horizontal
   scrolling. Verify the tty path is shown first, followed by the hardware
   description. Open the dropdown and inspect complete labels. Resize wider
   again. Check the persistent by-id path in config.json is still unchanged.
8. Repeat with custom serial paths, every transport selector, long TCP host
   and Bluetooth device names, and JSON mode/baud selectors. Verify values
   are not truncated when saved, selected or used. At extreme widths the
   fixed buttons and minimum field sizes may still require scrolling.
9. With a fresh configuration (or one without log_communications), verify
   Log communications starts unchecked even on auto-connect. Enable it, close
   and reopen JAC; verify it stays checked and RX/TX messages are logged.
   Disable it and repeat; verify RX/TX are suppressed, connection events and
   errors still appear, and the error counter increments. Change a
   Communications setting and resize the window; verify both choices persist.
10. Repeat with the actual calculator on BM328 (Compact) and Nano (Verbose).
   Check rendering, calculations, Info, Easy as Pi and reconnect.
   Repeat on Linux/Pi targets before release. No ATmega168 hardware swap
   is needed for this increment.
11. With a fresh configuration (or one without ignore_errors), verify Ignore
    errors starts unchecked. Disconnect any client, clear the log, enable
    Ignore errors, and use Test error: the counter must increment but no
    error entry should appear. Test info must still log. Close and reopen JAC;
    verify Ignore errors remains checked, and repeat Test error. Disable
    Ignore errors, restart JAC, and verify Test error adds an error entry and
    increments the counter again. Verify the independently saved Log
    communications preference is unchanged. Change a Communications setting
    and resize the window; confirm both diagnostic preferences still persist.
    Repeat startup with auto-connect enabled; the restored Ignore errors
    setting must apply before connection errors can be logged.
