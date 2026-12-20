# JAC Scientific Calculator (jcalc-avr) — native AVR (Update 10)

BM328 / BM168 are compile-time display names in `main.c` (`CALC_NAME`). The
firmware is `jcalc-avr.hex`. No Arduino runtime is used. The calculator is a
JAC 1.0 development example, not an official release.

## Build and test

From `libraries/AVR`:

```sh
make calculator-test
make test
make EXAMPLE=jcalc-avr MCU=atmega328p F_CPU=18432000UL LTO=1
make size EXAMPLE=jcalc-avr MCU=atmega328p F_CPU=18432000UL LTO=1
make EXAMPLE=jcalc-avr MCU=atmega168 F_CPU=7372800UL LTO=1
make size EXAMPLE=jcalc-avr MCU=atmega168 F_CPU=7372800UL LTO=1
```

The default `make` still builds jsmoke-avr. `jcalc-avr` enables
`STACK_CHECK=1` by default; `STACK_CHECK=0` disables it. LTO is optional
(default 0). Output directories append `-lto` and/or `-stack` when enabled.
For ISP, follow the [native AVR prerequisites](../../README.md), verify the
actual programmer and separate UART ports, chip and crystal. For the tested
BM328 setup (Pro Micro ArduinoISP-v1.1, /dev/ttyACM0, 115200 baud), after a
successful LTO build with default stack diagnostics:

```sh
avrdude -p m328p -c arduino -P /dev/ttyACM0 -b 115200 \
  -U flash:w:.build/atmega328p-18432000UL-115200-64-64-lto-stack/jcalc-avr.hex:i
```

Allow normal ISP erase and verification; no fuse changes are made. The
bootloader upload target is not the ISP procedure.

## Operation and verification

Traditional immediate execution (2 + 3 × 4 = 20), scientific functions,
DEG/RAD, memory, scientific notation (EE during active entry), hardware Info,
and Easy as π (10, 25 or 50 decimal places). All computations and screen
construction run on the client. The console has no calculator-specific functionality. The seven-entry
pending-key FIFO drops additional keys if full. Calculator timing includes
engine overhead but excludes communications and display formatting.

BM328 at 18.432 MHz passed calculator, benchmark and three-screen
reconnection testing. On December 14, 2026, BM168 passed physical calculator
and benchmark testing at 7.3728 MHz, including DEG/RAD and inverse trig checks.
The complete Update 10 LTO build with SRAM monitoring used 16204 bytes of flash
and 271 bytes of static SRAM at 115200 baud (180 bytes of flash remaining).

| Build | BM168 flash | BM328 flash | Static SRAM |
| --- | ---: | ---: | ---: |
| Update 01 | — | 12804 B | 197 B |
| Update 02 | 14044 B | 14044 B | 211 B |
| Update 03 | 14958 B | 14958 B | 212 B |
| Update 04 | 16220 B | 16220 B | 270 B |
| Update 05 | 16172 B | 16172 B | 270 B |
| Update 06 | 16366 B | 16368 B | 271 B |
| Update 06, LTO | 16122 B | 16124 B | 271 B |
| Update 10, LTO + stack check | 16204 B | — | 271 B (BM168) |

### Physical benchmark and UART milestone — December 14, 2026

| Target | Clock | 50 decimal places |
| --- | ---: | ---: |
| BM328 | 18.432 MHz | 153.67839 ms |
| BM168 | 7.3728 MHz | 384.19053 ms |
| BM168 | 18.432 MHz | 153.67622 ms |

All 50 decimal digits were verified in the original hardware comparison.
The same integer spigot algorithm is used; timing excludes communications
and display updates, but includes timer/interrupt overhead.

| BM168 clock | Baud | UART RX allocation | Hardware result | Observed unused SRAM |
| --- | ---: | ---: | --- | ---: |
| 7.3728 MHz | 115200 | 64 B | Passed | 332 B |
| 7.3728 MHz | 230400 | 64 B | Passed | — |
| 7.3728 MHz | 460800 | 64 B | Passed | — |
| 7.3728 MHz | 921600 | 64 B | DATETIME handshake failed | — |
| 7.3728 MHz | 921600 | 128 B | Passed operator testing | 269 B |
| 18.432 MHz | 1152000 | 128 B | Passed operator testing | 268 B |

Increasing only the UART RX allocation resolved the observed 921600-baud
handshake failure; buffer exhaustion is the likely explanation, not directly
instrumented. The JSON parser buffer remained 64 bytes. The 18.432 MHz test
used the new Linux console B1152000 option. Both high-speed configurations
have zero nominal UART divisor error. The operator reported nearly instantaneous
screen painting at 1152000 baud, ten times the original line rate. At 8N1,
the theoretical payload ceiling is 115200 bytes/s, not measured throughput.
The recorded SRAM watermark is approximate and does not guarantee stack safety.
Exact linked sizes for the high-speed builds and long-duration stress testing
have not been recorded. Default library settings remain unchanged.

Reproduce the high-speed build from `libraries/AVR`:

```sh
make EXAMPLE=jcalc-avr MCU=atmega168 F_CPU=18432000UL BAUD=1152000 JAC_UART_RX_SIZE=128 LTO=1
make size EXAMPLE=jcalc-avr MCU=atmega168 F_CPU=18432000UL BAUD=1152000 JAC_UART_RX_SIZE=128 LTO=1
```

Use a 20 MHz-rated ATmega168 with an appropriate supply (5 V in the tested
setup), matching physical crystal and ISP programmer. The tested BM168 fuse
readback after disabling boot reset was F7 D7 FB (low, high, extended).
Do not blindly copy fuse settings to a different device. Verify the build fits
before programming. Set the console to 1152000 baud, 8N1, no flow control;
the ISP programmer baud remains 115200.

The Arduino port has since passed Nano hardware testing. Remaining: Linux
port using the installed client library, hardware/software floating-point
selection where practical, and clean-system testing. This is a development
milestone, not an official release.

## Compact JSON experiment (December 15, 2026)

Use the same BM168 hardware and configuration as the successful 1152000-baud
verbose experiment (18.432 MHz, 128-byte UART RX ring, LTO and SRAM monitoring).
Build and size the calculator with `COMPACT=1`; output is in the separate
`...-lto-stack-compact` directory. Set **JSON mode: Compact** in the updated
console before connecting. Preserve the verbose build for an identical
configuration comparison. The two literal FILL values now use `JAC_FILL`;
calculator functions, timing and benchmark algorithm are unchanged.
Physical compact testing passed on December 15 on both BM168 and BM328.

| Target / mode | Flash used | Static SRAM | Untouched SRAM after 50-digit Pi |
|---|---:|---:|---:|
| BM168 verbose | 16196 B | 335 B | 268 B |
| BM168 compact | 16016 B | 335 B | 268 B |
| BM328 compact | 16016 B | 335 B | 1292 B |

Both compact builds used 18.432 MHz, 1152000 baud, 128-byte UART RX,
64-byte JSON RX, LTO and stack monitoring. BM328 calculated 50 digits of Pi
in 153.67883 ms. BM168 recovered 180 bytes of flash, increasing its headroom
from 188 to 368 bytes. No static SRAM savings were measured. Screen painting
was observed to be faster in compact mode; wire counts and timings remain
unmeasured. Retain the 128-byte UART buffer for reliable operation. Both native
AVR calculator targets are considered complete for this milestone; future
platform examples are separate applications.

## BM328 at 2,000,000 baud (December 15, 2026)

The same bare-metal ATmega328P board was fitted with a 16 MHz crystal and
rebuilt for 2000000 baud, with Compact JSON, LTO, stack monitoring, a
128-byte UART receive ring and a 64-byte JSON receive buffer. This is a
configuration-only change: no client source modification was necessary.

The operator confirmed physical operation, including the calculator, Info
and Easy as Pi screens. The correct 50-digit Pi result took 177035.00 us.
The Info screenshot before the benchmark showed 1571 bytes of unused SRAM;
this is a stack watermark, not an instantaneous free-memory measurement.
The post-benchmark watermark and exact linked sizes of this build were not
recorded. The screenshots showed one accumulated console error, with no
additional errors visible across the three screens.

At 16 MHz and 8N1, 2000000 baud transfers a byte every 5 us (80 CPU cycles),
the same cycles-per-byte ratio as the successful BM168 7.3728-MHz /
921600-baud configuration. The nominal UART divisor error is zero (double
speed, UBRR=0). The classic Arduino Nano at the identical clock frequency
passed at 1000000 baud with its stock 64-byte UART receive buffer, but its
2000000-baud synchronization experiment failed with 64-, 128- and 256-byte
RX buffers. These observations do not establish the exact cause of its
limitation. Formal sustained-throughput and long-duration tests remain open.

Build from `libraries/AVR`:

```sh
make EXAMPLE=jcalc-avr MCU=atmega328p F_CPU=16000000UL BAUD=2000000 JAC_UART_RX_SIZE=128 LTO=1 COMPACT=1
make size EXAMPLE=jcalc-avr MCU=atmega328p F_CPU=16000000UL BAUD=2000000 JAC_UART_RX_SIZE=128 LTO=1 COMPACT=1
```

Prerequisites: an ATmega328P with a matching external 16 MHz crystal and
appropriate fuse configuration, ISP programmer and a USB-UART adapter
capable of the selected baud rate. Disconnect JAC before programming;
use the correct target and programmer port. The HEX is under
`.build/atmega328p-16000000UL-2000000-128-64-lto-stack-compact/`.
Select 2000000 baud, 8N1, no flow control and Compact JSON in JAC.
The programming interface baud rate is independent of the application rate.

## BM328 with Bluetooth SPP (December 19, 2026)

The operator connected the native Android JAC console on a OnePlus 11
(Android 16) to the existing 16 MHz bare-metal ATmega328P calculator
through a JY-MCU HC-06 Bluetooth Classic UART bridge. The module
reported Linvor V1.5 firmware and was configured at 115200 baud with
device name JAC-BM328. Calculator operation passed over SPP using
Compact JSON. No embedded source changes were required; this is an
additional configuration of the same calculator and protocol, not a new
Bluetooth-specific client library. The previous 2 Mbaud wired HEX
remains available.

Build from the AVR example's library root:

```sh
make EXAMPLE=jcalc-avr MCU=atmega328p F_CPU=16000000UL BAUD=115200 JAC_UART_RX_SIZE=128 COMPACT=1 LTO=1
```

With the existing ISP programmer and correct target clock/fuses, program
the resulting HEX (verify the programmer port; no fuse changes):

```sh
avrdude -p m328p -c arduino -P /dev/ttyACM0 -b 115200 \
  -U flash:w:.build/atmega328p-16000000UL-115200-128-64-lto-stack-compact/jcalc-avr.hex:i
```

HC-06 configuration: use a 3.3 V logic USB-to-TTL adapter and suitable
breakout supply; common ground, crossed TX/RX. In this test CuteCom
at 9600 baud, 8N1, no flow control, **no line ending** and zero character
delay was used. Send `AT+VERSION` to identify firmware (the module
returned `OKlinvorV1.5`), then `AT+NAMEJAC-BM328` and `AT+BAUD8`.
Reopen at 115200 and verify `AT` before connecting to the AVR.
These commands apply to the tested Linvor firmware; other variants differ.

The rated JY-MCU breakout uses a 3.6–6 V supply and 3.3 V UART logic.
For a 5 V AVR use suitable level translation; a 1 kΩ resistor from
AVR TXD to HC-06 RXD and a 2 kΩ resistor from that junction to ground
reduce 5 V to approximately 3.33 V. The bridge's 3.3 V TXD can normally
drive AVR RXD directly. Share ground, disconnect the USB-UART adapter,
and do not drive the module RXD with 5 V logic. Do not use a true RS-232
adapter. KEY/STATE are not needed.

Pair through Android Bluetooth settings (typical original Linvor factory
PIN 1234), select Bluetooth and the paired JAC-BM328 device in JAC, and
connect in Compact mode. The Android console resolves the native SPP service
using its standard UUID; no manually assigned RFCOMM channel or Android
baud parameter is necessary. For additional configuration, architecture
and physical results, see the project's Android Bluetooth documentation
in `consoles/Android/BLUETOOTH.md` in the [JAC repository](https://github.com/pduke/JAC).

Basic operation passed; extended reliability, power-cycle recovery,
transport throughput and additional HC-05/HC-06 firmware variations
remain open.

## Development history (historical notes)

The following entries describe each increment at the time it was prepared;
older pending items may have been completed in subsequent updates.

First increment: immediate execution, decimal entry, sign/delete/clear,
+/-/*/division, powers, square root, reciprocal, sin/cos/tan, ln/log, pi constant,
DEG/RAD, color-coded buttons, reconnect repaint with retained calculator state.
AC retains angle mode. Equals does not repeat the previous operation. One pending
key is retained; rapid bursts can lose keys in this first UI. Timer1 runs with
prescaler 8 and overflow extension; reported microseconds measure the complete
calculator key handler, not JSON or display formatting. Interrupt and timer
read overhead are included; no calibration yet. The display currently formats
computed results to approximately seven significant digits. The clock is the
configured F_CPU, not a measured frequency.

Pending: hardware information page, Easy as Pi arbitrary precision benchmark,
second functions, memory keys, scientific notation entry, robust event queue,
precision-dependent formatting, cross-platform reuse and actual AVR flash/SRAM
and stack measurements. The ATmega168 build and hardware fit are not yet verified.

Update 02: adds inverse trig, exponential, cube root, absolute value and memory
keys; AC preserves memory and angle mode. Uses weighted rows, vertical fill,
2-pixel spacers and UTF-8 mathematical labels. Timer results are retained only
for mathematical operations (still include engine dispatch/state overhead);
AC clears the timing display. Timer1 remains prescaled by 8. The key FIFO holds
seven pending keys; additional keys are dropped when full. Scientific notation
entry, hardware page and Easy as Pi remain pending. AVR build and GTK layout
require hardware verification.

Update 03: EE appends an exponent to an active numeric entry; ± toggles its
sign when an exponent is present, DEL removes the last character, and decimal
points are disallowed in the exponent. An unfinished exponent is treated as
zero. Nonfinite entered values produce Error when used in a calculation.
Info opens a hardware page; Back restores the calculator state and timing.
The page reports configured clock, physical memory capacity, compiler double
precision, UART baud and timer prescaler. It does not measure free stack or
actual oscillator frequency. Reconnection preserves the current page.
Easy as Pi remains pending. Build both AVR targets to verify flash headroom.

Update 04: Easy as Pi opens a separate benchmark screen. Select 10, 25 or
50 decimal places to calculate immediately; the result is truncated, not
rounded. The common header implements an integer spigot with uint16_t
arithmetic and guard iterations. Host tests verify all three output lengths
against known digits. The benchmark allocates a fixed 382-byte stack workspace
(191 uint16_t elements), plus a persistent 53-byte output buffer and a separate
timing value. The timer covers initialization and digit computation, but not
JSON, output formatting or display updates. The existing timer's interrupt
and read overhead are included. The computation is synchronous; UART polling
resumes after it completes. Back and reconnection preserve calculator state
and the last benchmark result. Hardware information precision values now have
a separator and the Back button uses natural row height.

Build both targets and inspect actual flash and SRAM usage before programming.
The BM168 has only 1426 bytes of flash headroom at the Update 03 baseline;
Update 04 fit is not established until AVR compilation. Peak stack usage
(including interrupts) must be measured before treating the BM168 50-digit
benchmark as validated. Host tests do not establish AVR timing or stack safety.

Update 05: center hardware information values, combine double width and
precision in one label, and share the MHz formatter with the calculator footer.
The Back button retains its natural height. Update 04 compiled to 16220 bytes
of flash and 270 bytes of static SRAM on both AVR targets; recheck both
builds after this change. Peak stack and BM168 hardware remain unverified.

Update 06: benchmark heading enlarged, result colored, timing centered, and
selected digit count highlighted in green using SETSTYLE. Selection persists
with the result across page changes and reconnects. Recheck both AVR builds;
flash headroom is only 212 bytes at Update 05.

Update 07: optional LTO=1 and STACK_CHECK=1 build settings. Default builds
remain unchanged except for the update label. Each option selects a separate
output directory (unless BUILD is explicitly overridden). LTO uses avr-gcc-ar
by default; size reports the linked ELF rather than intermediate LTO objects.
STACK_CHECK paints unused SRAM below the live main frame before UART setup
and interrupts. The Info page reports contiguous untouched bytes above
__heap_start since startup. This is an approximate high-water measurement:
untouched stack slots and coincidental matching bytes can hide some usage;
startup before main and activity after the reading are not measured. The
16-byte guard avoids painting the active stack. Diagnostic code can itself
change stack usage. Test all calculator functions, all Pi lengths and
reconnections before reading Info, and repeat. No heap allocation is supported during measurement.

Update 08: STACK_CHECK defaults to 1 for jcalc-avr only; other examples
retain their previous default of 0. Use STACK_CHECK=0 to disable the
measurement. The Info label is now Unused SRAM (bytes), meaning the
approximate minimum untouched SRAM since reset, not instantaneous free SRAM.
LTO remains optional; use LTO=1 for the BM168 build and verify flash fit.

Draft 0.21: the calculator sends SETTITLE after the handshake using
`jac_settitle_P(PSTR(CALC_NAME))`. The title bar chevron toggles navigation
locally and the operator's choice survives reconnects and restarts on the
Phase 6 consoles. A draft 0.21 console is required.
Calculator arithmetic, timing, benchmark and SRAM watermark are unchanged.
Previous hardware size measurements refer to draft 0.20; rebuild and measure
both chips, but no ATmega168 hardware swap is required for this increment.
