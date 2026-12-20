# JAC Scientific Calculator (jcalc-arduino) — draft 0.21

A self-contained JAC example for Arduino Uno, classic ATmega328P Nano (16 MHz),
Raspberry Pi Pico 2 W (RP2350) and the original ESP32 (ESP-WROOM-32).
This sketch uses the Arduino JACClient library, `Serial`, `setup()`,
`loop()` and `micros()`. It has its own copies of the calculator engine
and integer Pi benchmark; the native AVR examples remain separate.

## Repository build (Arduino CLI)

From `libraries/Arduino`:

```sh
make test-calculator
make EXAMPLE=jcalc-arduino FQBN=arduino:avr:uno
```

Confirm the Uno and its serial port with `arduino-cli board list`, disconnect
JAC, and upload using that port (example only):

```sh
make upload EXAMPLE=jcalc-arduino FQBN=arduino:avr:uno PORT=/dev/ttyACM0
```

Set the console to 115200 baud, 8N1, no flow control, Compact JSON. An ordinary Arduino IDE
build using the installed JACClient library defaults to Compact; open
File > Examples > JACClient > jcalc-arduino and select the actual supported board.
To choose Verbose in the IDE, edit the installed
`JACClient/src/jac-client-keywords.h` near the top: change
`#define JAC_CLIENT_COMPACT 1` to `#define JAC_CLIENT_COMPACT 0`. Recompile/upload and
select the matching console setting. Do not define the mode in a sketch or
compiler flags. To change UART speed, edit
`CALC_BAUD` in jcalc-arduino.ino independently. See the
[Arduino library instructions](../../README.md) for details.

The three screens provide the same scientific calculator, hardware information
and 10/25/50-digit Pi benchmark as the native AVR calculator. The Uno uses
Arduino's standard `micros()` timebase (4 us resolution at 16 MHz), rather
than reserving Timer1. Timings include interrupt activity. The AVR stack
watermark measures untouched bytes conservatively, assuming no heap use;
it is not the instantaneous free heap or stack size. No Arduino core buffer
sizes are changed. The initial targets are the Uno and classic ATmega328P Nano; the sketch
uses compiler board definitions to identify them. The Pico 2 W board
definition selects native double display precision and USB CDC information.
The original ESP32 target selects native double display precision, hardware FP32
and software FP64, and hardware UART transport via USB-UART. AVR behavior is
unchanged. Other board metadata and platform services will
be adapted during their respective ports.

`make test-calculator` exercises the host mock for Uno, Nano, Pico 2 W and ESP32
in Verbose and Compact modes, including the staged distribution default and
an alternate classic ESP32 board definition.
The host mock checks screen metadata and calculator behavior, not actual
target hardware or timing.

## Pico 2 W development build

<img src="images/pico-2w-hardware.webp" alt="Pico 2 W on a breadboard connected by native USB" width="40%" align="right">

Use Earle Philhower's Arduino-Pico core (tested with version 6.5.0) and the installed Compact JACClient library.
Use a data-capable USB cable, no hardware UART or external programmer.
From the repository root:

```sh
arduino-cli compile \
    --fqbn rp2040:rp2040:rpipico2w:arch=arm,freq=150,opt=Optimize3,usbstack=picosdk \
    --build-path "$PWD/.build/pico-2w-calculator" \
    libraries/Arduino/examples/jcalc-arduino
```

This selects the Cortex-M33, rated 150 MHz clock, GCC `-O3` optimization
and Pico SDK native USB serial. Do not select `-Ofast` because the
scientific calculator relies on normal floating-point error semantics.
The benchmark algorithm and working array have not changed.
For first upload, hold BOOTSEL while connecting the board over USB, then
transfer the generated UF2 to the board's verified USB mass-storage
mount. Once it boots, select the resulting USB serial device in JAC,
115200 (nominal setting; USB CDC is not a hardware UART), 8N1, no flow
control, Compact. Confirm the title and Info page before timing.
Timing uses Arduino `micros()` in integer microseconds, excluding
communications. The USB CDC port waits for the host DTR signal before
transmitting and resets the JAC stream on a new USB session. Wi-Fi and
Bluetooth are not used in this demo.
Physical CLI and IDE builds, uploads, all three screens and USB unplug/replug
automatic reconnect passed at 150 MHz. The 50-digit benchmark measured 1481 us
(CLI -O3), 4916 us (IDE -O0), and 1482 us (IDE -O3). These are individual runs.

<br clear="all">

<p align="center">
  <img src="images/pico-2w-calculator.webp" alt="Pico 2 W calculator" width="30%">
  <img src="images/pico-2w-info.webp" alt="Pico 2 W hardware information" width="30%">
  <img src="images/pico-2w-easy-as-pi.webp" alt="Pico 2 W 50-digit pi benchmark 1481 microseconds" width="30%">
</p>

<img src="images/pico-2w-unoptimized.webp" alt="Pico 2 W unoptimized result of 4916 microseconds" width="40%" align="right">

Selecting -O3 in the IDE restored the CLI-like result (1482 µs).
The unoptimized run took 4916 µs, about 3.32 times as long.
The core's CPU clock was not changed.

<br clear="all">

## ESP32 Dev Module development build

<img src="images/esp32-hardware.webp" alt="ESP32 development board on a yellow breadboard" width="40%" align="right">

Use the installed Espressif Arduino core 2.0.11, ESP32 Dev Module, stock
240 MHz, and the Compact JACClient library. Use the onboard USB-UART bridge
(CP2102 on the test board), 921600 baud (new default), 8N1 and no flow control. Arduino
CLI build from the repository root:

```sh
arduino-cli compile --fqbn esp32:esp32:esp32:CPUFreq=240,UploadSpeed=921600 \
    --build-property compiler.c.extra_flags=-O3 \
    --build-property compiler.cpp.extra_flags=-O3 \
    --build-path "$PWD/.build/esp32-calculator" \
    libraries/Arduino/examples/jcalc-arduino
```

Verify from verbose compiler output that -O3 is the final optimization flag
for the calculator C and C++ sources. This uses the original ESP32 Xtensa
toolchain, not the ARM or AVR tools; do not use -Ofast. Confirm the actual
USB-UART port before uploading and disconnect JAC first. The application
UART rate is independent of the upload rate. Upload using the same FQBN,
the verified USB-UART port and build directory; the test board enumerated as
`/dev/ttyUSB1`.

<br clear="all">

<p align="center">
  <img src="images/esp32-calculator.webp" alt="ESP32 calculator" width="30%">
  <img src="images/esp32-info.webp" alt="ESP32 hardware information at 115200 baud" width="30%">
  <img src="images/esp32-easy-as-pi.webp" alt="ESP32 50-digit benchmark 1048 microseconds" width="30%">
</p>

Physical CLI build/upload and the three screens passed at 115200 baud and
240 MHz with Compact JSON. The CLI requested -O3 for C and C++; inspection
of the installed core's recipes confirmed the extra flags follow the normal
compiler flags. This build reported 298821 bytes of program storage and
21580 bytes of globals. The 50-digit result was correct in 1048 µs.

<img src="images/esp32-ide-benchmark.webp" alt="ESP32 Arduino IDE run of 1091 microseconds" width="40%" align="right">

The Arduino IDE demonstration at 921600 baud measured 1091 µs; its effective
optimization flags were not recorded. Screen painting was visibly faster at
921600 than at 115200. At 1000000 baud occasional errors were observed.
The operator subsequently confirmed successful normal operation at
921600 baud and attributed the earlier communication difficulty to an
overly high experimental baud rate. The error counter in the IDE benchmark
screenshot includes experimental and disconnected attempts, not a measured
error rate. Routine transport regression remains part of release testing.

Arduino IDE 1.8.19 crashed inside arduino-builder during a build; the
ESP32 Dev Module build was subsequently demonstrated. The WROOM-DA board
selection originally displayed incorrect AVR-specific metadata. The master
sketch now recognizes the original ESP32 target macro in addition to the
Dev Module board macro, and defaults to 921600. These final source changes
have host regression coverage; physical testing of the alternate board
definition and of a fresh master build remains pending.

<br clear="all">

Wi-Fi/TCP and Bluetooth demonstrations on Pico 2 W and ESP32 are deferred
until after JAC 1.0. Neither is used for these results.

| Board / build | Clock | 50-digit calculation (µs) |
| --- | ---: | ---: |
| Pico 2 W CLI -O3 | 150 MHz | 1481 |
| Pico 2 W IDE -O0 | 150 MHz | 4916 |
| Pico 2 W IDE -O3 | 150 MHz | 1482 |
| ESP32 CLI -O3 | 240 MHz | 1048 |
| ESP32 IDE | 240 MHz | 1091 |

These are individual readings of the identical integer spigot algorithm
with the 382-byte work array. They exclude serial transmission, rendering
and result formatting, and include timing overhead and possible interrupts.
They do not compare floating-point performance. The ESP32's hardware FPU
handles single precision; its double arithmetic is implemented in software.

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
no flow control and Compact JSON in JAC. The distributed AVR sketch retains
115200 baud for general compatibility. Actual draft 0.21 flash/SRAM size,
benchmark time and long-duration stress results remain unrecorded.

## Local sketchbook naming

For local IDE development, keep distinct sketchbook names per board, with
the matching .ino filename. The repository remains the master source.
From the repository root:

```sh
# Change the suffix to Nano, Uno or Pico2W for the other tested examples.
board=ESP32
for example in jcalc-arduino jsmoke-arduino; do
    name="${example}_${board}"
    src="libraries/Arduino/examples/$example"
    dst="$HOME/Arduino/$name"
    mkdir -p "$dst"
    cp "$src/$example.ino" "$dst/$name.ino"
    if [ "$example" = jcalc-arduino ]; then
        cp "$src"/{calculator.c,calculator.h,benchmark-pi.h} "$dst/"
    fi
done
```

Draft 0.21 uses `jac_settitle(F(CALC_NAME))` after the handshake. Install the rebuilt JACClient ZIP in the IDE and replace the sketchbook example before compiling. The console must also support draft 0.21. The earlier numerical measurements have not yet been repeated for this increment.
