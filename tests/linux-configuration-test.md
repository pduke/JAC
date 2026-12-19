# Linux configuration — initial UI test

Historical initial UI increment: it did not open a serial port and Connect
was intentionally disabled. For current operator behavior see
[Linux presentation](linux-presentation-test.md).

1. Open Configuration; check defaults 115200, 8 data bits, no parity,
   one stop bit, no flow control, both automatic connection options off.
   Existing saved settings take precedence over defaults.
2. Plug in a USB serial device; verify that it appears automatically within
   a few seconds. When present, a persistent /dev/serial/by-id path is used.
   Unplug and reconnect the selected device; its selection should survive.
3. Change parameters, close JAC, and reopen it. Verify the saved values.
   Settings are saved under $XDG_CONFIG_HOME/jac/config.json (normally
   ~/.config/jac/config.json). Check the file if desired.
4. Verify slow red LED blinking on every page with navigation either hidden or visible.
5. Confirm navigation, manual diagnostics and application layout still work.

Next increment: termios transport, RX framing, TX queue, disconnect handling,
connection state LED colors, diagnostics integration, 64 KiB receive limit.
