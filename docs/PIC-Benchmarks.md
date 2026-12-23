# Native PIC benchmarks — December 23, 2026

All three PIC targets were programmed using JAC's own Pico 2 W low-voltage
ICSP programmer (jpic) and native Linux C command-line utility (jpicdude).
No commercial programmer or paid compiler license was used. The JAC Android
console communicated with the target over Bluetooth Classic SPP/UART at
115200 baud. The PIC executes the calculation; the console provides the UI.

## Easy as π — 50 decimal places

The same integer spigot algorithm uses a maximum 382-byte working array.
The target measures the calculation interval, excluding communications,
display and result formatting. Clock frequencies are nominal, not calibrated.
These are individual observed hardware runs, not statistical averages.

| Target | Architecture | Oscillator | Instruction clock | Timer | Time (ms) |
| --- | --- | ---: | ---: | ---: | ---: |
| PIC16F18446 | Enhanced mid-range 8-bit | 32 MHz | 8 MHz | 1 MHz | 741.124 |
| PIC18F27Q43 | PIC18 8-bit | 64 MHz | 16 MHz | 1 MHz | 237.293 |
| PIC24FJ64GA002 | PIC24 16-bit | 32 MHz | 16 MHz | 2 MHz | 23.662 |

PIC16: XC8 4.00, -Os, standalone jpi-pic16. PIC18: XC8 4.00, full
jcalc-pic; the initial measurement was 245.371 ms, the fastest observed
was 237.293 ms (optimizer not confirmed in the captured result), and the
explicit -O2 result was 245.692 ms. PIC24: XC16 2.10, free -O1 build,
full jcalc-pic. The PIC24's -Os build encountered license restrictions;
the free build with the explicit device linker script succeeded.

The PIC24 was 31.3 times as fast as the PIC16 for this workload at the
same nominal oscillator frequency. Both instruction timing and the
architecture/compiler implementation of integer operations matter.
This test does not measure floating-point performance.

## Program memory and compiler comparison

| Target | Application and optimization | Program occupancy |
| --- | --- | ---: |
| ATmega328P | Full calculator, avr-gcc -Os, Compact + stack check | 16,256 bytes (49.6% of 32 KiB) |
| PIC18F27Q43 | Full calculator, XC8 -Os, Compact | 43,854 bytes (33.5% of 128 KiB) |
| PIC24FJ64GA002 | Full calculator, XC16 -O1, Compact | 47,796 bytes (73% of 64 KiB, linker report) |
| PIC16F18446 | Standalone integer π, XC8 -Os, Compact | 4,176 nonblank 14-bit words (25.5% of 16,384 words) |

The PIC18 figure is the sum of flash-backed program, initialized data
and constant sections from its ELF section report (excluding config
and debug sections). PIC24's 24-bit instructions have a phantom byte
in the HEX representation; the linker reports physical program bytes.
PIC16's 14-bit word count comes from the verified programming run;
131 rows were staged, with 4,176 nonblank words written. That count
is not a compiler RAM report or an ELF/HEX file size. Its nominal
occupancy leaves about 74.5% of flash words unused, subject to placement.

The PIC16 standalone build excludes the calculator and scientific math
library; its size is not directly comparable to the complete calculators.
The same benchmark code is retained rather than simplifying the workload.

A useful full-calculator comparison is AVR versus PIC18: both use software
32-bit floating point, yet the PIC18 program is about 2.7 times larger
in the measured -Os builds. Some representative function sizes from
the XC8 symbol pairs and AVR nm reports are:

| Function | PIC18 XC8 (bytes) | AVR GCC/avr-libc (bytes) |
| --- | ---: | ---: |
| powf / pow | 5,422 | 160 |
| calc_key | 2,266 | 1,268 |
| strtof / strtod | 1,776 | 668 |
| sqrtf / sqrt | 614 | 140 |

These are individual symbol extents, not inclusive call-tree sizes;
helpers, tables and library implementations differ. The full linked
footprint is the more useful comparison. Instruction encoding, compiler
optimization, ABI and runtime/math/formatting libraries all affect size.
No source changes were made merely to improve benchmark rankings.

## jpic programming validation

| Target | Application | Normal erase/write/verify wall time |
| --- | --- | ---: |
| PIC18F27Q43 | Full calculator, 208 staged pages / 26,336 words written | 13.853 s |
| PIC24FJ64GA002 | Full calculator, 254 staged rows written | 6.667 s |
| PIC16F18446 | Standalone π, 131 staged rows / 4,176 words written | 1.628 s |

These are successful end-to-end individual runs (including host staging,
erase, programming and verification), not equal-sized image comparisons.
The PIC16 row is 32 words; PIC18/PIC24 use different flash geometry
and programming protocols. The PIC16 final run verified flash and
configuration. PFM-only bulk erase uses the documented 0x80FE selector;
each programmed row is verified once, without an unnecessary full blank
scan. The programmer retains explicit diagnostic paths and fixed safe
configuration profiles. PIC18/PIC16 preserve configuration on normal
program-flash erase; PIC24 restores its approved configuration as part
of its user-flash replacement. EEPROM and applicable protected data
are not intentionally erased.

PIC16 identity: 0x30D4, revision 0x2002. PIC18: 0x7480, revision 0xA043.
PIC24: 0x0447, revision 0x3046. Each target's physical PWM heartbeat,
read-only identification/inspection and application programming were
demonstrated. Full production packaging and broad regression remain
separate from the benchmark milestone.

## Reproduce

Use the current jpic firmware (Update 26 or later) and host utility.
See [PIC library](../libraries/PIC/README.md),
[PIC16 standalone benchmark](../libraries/PIC/examples/jpi-pic16/README.md),
[PIC24 build notes](../libraries/PIC/PIC24-PREVIEW.md) and
[jpic](../examples/jpic/README.md).
