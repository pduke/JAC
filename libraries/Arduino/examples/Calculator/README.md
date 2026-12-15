# Arduino Scientific Calculator — Update 02

A self-contained JAC example for Arduino Uno and classic ATmega328P Nano (16 MHz).
This sketch uses the Arduino JACClient library, `Serial`, `setup()`,
`loop()` and `micros()`. It has its own copies of the calculator engine
and integer Pi benchmark; the native AVR examples are unchanged.

## Repository build (Arduino CLI)

From `libraries/Arduino`:

```sh
make test-calculator
make EXAMPLE=Calculator COMPACT=1 FQBN=arduino:avr:uno
```

Confirm the Uno and its serial port with `arduino-cli board list`, disconnect
JAC, and upload using that port (example only):

```sh
make upload EXAMPLE=Calculator COMPACT=1 FQBN=arduino:avr:uno PORT=/dev/ttyACM0
```

Set the console to 115200 baud, 8N1, no flow control, Compact JSON. Use
`COMPACT=0` for verbose JSON, with the console set to Verbose. The compiler
flag must apply to the library as well as the sketch. An ordinary Arduino IDE
build using the installed JACClient library defaults to Verbose; open
File > Examples > JACClient > Calculator and select the actual board (Uno or Nano).

The three screens provide the same scientific calculator, hardware information
and 10/25/50-digit Pi benchmark as the native AVR calculator. The Uno uses
Arduino's standard `micros()` timebase (4 us resolution at 16 MHz), rather
than reserving Timer1. Timings include interrupt activity. The AVR stack
watermark measures untouched bytes conservatively, assuming no heap use;
it is not the instantaneous free heap or stack size. No Arduino core buffer
sizes are changed. The initial targets are the Uno and classic ATmega328P Nano; the sketch
uses compiler board definitions to identify them. Other board metadata
and platform services will be adapted during their respective ports.

`make test-calculator` exercises the host mock for Uno and Nano in verbose and compact modes.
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
Physical Uno, compact JSON and higher baud-rate testing remain pending.

For local IDE development, copy the complete example into the configured
sketchbook (here `~/Arduino`) after applying repository updates, then open
File > Sketchbook > Calculator. The repository remains the master source.
From the repository root:

```sh
cp -a libraries/Arduino/examples/Calculator ~/Arduino/
```
