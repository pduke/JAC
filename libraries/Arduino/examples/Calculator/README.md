# Arduino Scientific Calculator — draft 0.21

A self-contained JAC example for Arduino Uno and classic ATmega328P Nano (16 MHz).
This sketch uses the Arduino JACClient library, `Serial`, `setup()`,
`loop()` and `micros()`. It has its own copies of the calculator engine
and integer Pi benchmark; the native AVR examples remain separate.

## Repository build (Arduino CLI)

From `libraries/Arduino`:

```sh
make test-calculator
make EXAMPLE=Calculator FQBN=arduino:avr:uno
```

Confirm the Uno and its serial port with `arduino-cli board list`, disconnect
JAC, and upload using that port (example only):

```sh
make upload EXAMPLE=Calculator FQBN=arduino:avr:uno PORT=/dev/ttyACM0
```

Set the console to 115200 baud, 8N1, no flow control, Compact JSON. An ordinary Arduino IDE
build using the installed JACClient library defaults to Compact; open
File > Examples > JACClient > Calculator and select the actual board (Uno or Nano).
To choose Verbose in the IDE, edit the installed
`JACClient/src/jac-client-keywords.h` near the top: change
`#define JAC_CLIENT_COMPACT 1` to `#define JAC_CLIENT_COMPACT 0`. Recompile/upload and
select the matching console setting. Do not define the mode in a sketch or
compiler flags. To change UART speed, edit
`CALC_BAUD` in Calculator.ino independently. See the
[Arduino library instructions](../../README.md) for details.

The three screens provide the same scientific calculator, hardware information
and 10/25/50-digit Pi benchmark as the native AVR calculator. The Uno uses
Arduino's standard `micros()` timebase (4 us resolution at 16 MHz), rather
than reserving Timer1. Timings include interrupt activity. The AVR stack
watermark measures untouched bytes conservatively, assuming no heap use;
it is not the instantaneous free heap or stack size. No Arduino core buffer
sizes are changed. The initial targets are the Uno and classic ATmega328P Nano; the sketch
uses compiler board definitions to identify them. Other board metadata
and platform services will be adapted during their respective ports.

`make test-calculator` exercises the host mock for Uno and Nano in verbose and compact modes, including the staged distribution default.
## Physical Nano results — December 15, 2026

The standard Arduino IDE ZIP-library install, compile and upload workflow
passed on a classic ATmega328P Nano at 16 MHz, 115200 baud and Verbose JSON.
All three screens rendered correctly and the 50-digit Pi result was correct.

| Measurement | Result |
|---|---:|
| Flash used (Update 01) | 18772 B |
| Static SRAM (Update 01) | 392 B |
| Untouched SRAM after benchmark (Updates 01 and 02) | 1231 B |
| 50-digit Pi time (Update 01) | 178100 us |

Update 02 confirmed the Nano identity in the title, heading, footer and Info
screen. Exact Update 02 linked sizes and benchmark timing remain unrecorded.
Physical Uno testing remains pending.

### Draft 0.21 / Compact JSON

The classic Nano with its old bootloader, ATmega328P at 16 MHz and FT232R
USB-UART passed the installed-library workflow at 1000000 baud with Compact
JSON. No external mode definition or Arduino core customization was required.
The standard 64-byte RX buffer was retained for normal operation.

| Application baud | Arduino UART RX buffer | Result |
|---:|---:|---|
| 1000000 | 64 B | Passed |
| 2000000 | 64 B | DATETIME handshake did not reliably complete |
| 2000000 | 128 B | Unsuccessful, including clean rebuild |
| 2000000 | 256 B | Unsuccessful |
| 1000000 | 64 B (restored) | Passed; automatic CONNECT retry recovered startup delay |

At 2000000 baud (8N1), each byte arrives every 5 us, or 80 CPU cycles at
16 MHz. UART interrupt overhead, competing interrupts and the USB-UART
path are possible causes; the experiment did not establish which was
responsible. Larger buffers alone did not resolve the failure. The original
Arduino core setting was restored. The observed startup NUL byte and roughly
six-second connection delay at 1000000 baud are consistent with reset and
old-bootloader startup, not a verified cause. Automatic handshake retries
recovered successfully, and the correct Arduino Nano title appeared.

To reproduce the successful speed, edit the working sketch's `CALC_BAUD`
to `1000000UL`, select Arduino Nano / ATmega328P (Old Bootloader) and
the actual serial port (tested on /dev/ttyUSB0), disconnect JAC before
uploading, compile/upload normally, then select 1000000 baud, 8N1,
no flow control and Compact JSON in JAC. The distributed sketch retains
115200 baud for general compatibility. Actual draft 0.21 flash/SRAM size,
benchmark time and long-duration stress results remain unrecorded.

For local IDE development, copy the complete example into the configured
sketchbook (here `~/Arduino`) after applying repository updates, then open
File > Sketchbook > Calculator. The repository remains the master source.
From the repository root:

```sh
cp -a libraries/Arduino/examples/Calculator ~/Arduino/
```

Draft 0.21 uses `jac_settitle(F(CALC_NAME))` after the handshake. Install the rebuilt JACClient ZIP in the IDE and replace the sketchbook example before compiling. The console must also support draft 0.21. The earlier numerical measurements have not yet been repeated for this increment.
