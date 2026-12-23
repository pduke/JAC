# JAC scientific calculator (jcalc-pic)

First PIC18F27Q43 development build, December 22, 2026. Uses the same
calculator interface, immediate-execution engine and integer pi spigot
(10/25/50 decimal places, 382-byte maximum workspace) as jcalc-stm32.
The PIC port explicitly rejects invalid arithmetic domains because
XC8 uses relaxed 32-bit floating-point semantics. Host tests use the
host compiler's double, so actual PIC floating-point behavior must be
checked on hardware. The integer spigot is identical to the STM32
source. Timer0, clocked at nominal 1 MHz, reports elapsed calculation
time in microseconds; displayed .000 is formatting, not fractional
microsecond resolution. Time excludes console communication. Fosc is
nominal 64 MHz from HFINTOSC; instruction clock is Fosc/4.

## Wiring

28-pin DIP PIC, powered at 3.3 V. Power off before wiring.

| PIC pin | Signal | Connection |
|---|---|---|
| 15 (RC4) | UART1 RX | HC-05 TXD |
| 16 (RC5) | UART1 TX | HC-05 RXD |
| 18 (RC7) | Unused | No LED required |
| 8, 19 | VSS | Common ground including HC-05 |
| 20 | VDD | Existing regulated 3.3 V supply |
| 1, 27, 28 | MCLR, PGC, PGD | Existing jpic ICSP; unchanged |

Update 02 reverses UART1 PPS assignments to allow direct HC-05
breadboard placement. The pictured JY-MCU carrier (marked 3.6–6 V
power and 3.3 V logic) uses a separate 5 V supply and common ground.
Do not apply 5 V to PIC signals or the PIC 3.3 V supply.
Use data mode, 115200 baud, 8N1. Do not assume the module's AT-mode
baud equals its data-mode baud. Existing PIC programming connections
and protected configuration bytes are unchanged.

Update 03 removes the calculator heartbeat and all Timer2/CCP1 setup.
RC7 is unconfigured, and Timer0 remains dedicated to benchmark timing.
The standalone heartbeat example and jpic status RGB LED are unchanged.
Update 05 avoids the XC8 device-header BAUD field collision by naming
the compiler macro JAC_PIC_BAUD; the make BAUD variable is unchanged.
Update 06 moves the 382-byte pi workspace to static storage to avoid
XC8 compiled-stack bank limits. Algorithm, timed calculation and
workspace capacity remain unchanged; RAM reservation is now permanent.

## Build on Debian

```sh
cd ~/Documents/WebSites/gethub/JAC/libraries/PIC &&
make test &&
make
```

The default compiler and device pack paths match the tested heartbeat
setup. The compiler reports flash/RAM usage; default optimization is
-Os and wire mode is Compact.

## Program after successful build

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
make jpicdude &&
.build/host/jpicdude -P /dev/ttyACM0 --erase \
-w ../../libraries/PIC/.build/pic18f27q43-115200-1-Os/jcalc-pic.hex
```

No programmer firmware or fuse change is needed. Fully power-cycle
both the PIC and Bluetooth supplies after programming: PPS mappings
can survive ordinary MCLR reset. Connect the existing
Linux or Android console via Bluetooth Classic SPP. Test the
DATETIME handshake, arithmetic (2+3=5), Info, all three Easy as pi
lengths, disconnect/reconnect and actual calculation times. Report
compiler memory usage and observed 50-digit time before optimization.
Host engine and both wire-mode integration tests pass. Native XC8
compilation, Bluetooth communication, calculator/Info display and the
50-digit timed result were demonstrated with the Android console.

## Physical benchmark — December 22, 2026

PIC18F27Q43, HFINTOSC nominal 64 MHz (16 MHz instruction clock),
XC8 4.00, PIC18F-Q DFP 1.31.492, Compact mode, UART1 at 115200 baud
and external Bluetooth Classic SPP. The hardware Info screen reports
128 KiB flash, 8 KiB SRAM, 1 KiB EEPROM and software FP32
(32-bit double, six guaranteed decimal digits).

The same 50-decimal-place integer spigot and 382-byte workspace
were used for all three optimization settings; no algorithm changes.

| Optimization | Time (us) | Time (ms) |
| --- | ---: | ---: |
| -Os | 245371 | 245.371 |
| -O2 | 245692 | 245.692 |
| -O3 | 237293 | 237.293 |

The -O3 result is used in the main JAC benchmark table. It reduces
the observed time by 3.29% relative to -Os. All are individual
observations, not means. Compared with the recorded ATmega328P
16 MHz result (177.035 ms), the PIC18 takes about 34% longer for
this workload despite its higher oscillator frequency. This is
not a general CPU throughput or floating-point benchmark.

Reproduce the benchmark build without changing the source:

```sh
cd ~/Documents/WebSites/gethub/JAC/libraries/PIC &&
make test &&
make OPT=-O3
```

After successful compilation:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
make jpicdude &&
time .build/host/jpicdude -P /dev/ttyACM0 \
-w ../../libraries/PIC/.build/pic18f27q43-115200-1-O3/jcalc-pic.hex --erase
```

Physical jpic Update 11 programming took 13.853 s with this
image: 208 staged pages and 26336 programmed words (52672 bytes).
This is a count of programmed words, not an XC8 linker memory
summary. The normal fast path verified the image pages and
confirmed configuration unchanged; omitted pages were not checked.

The initial Android Bluetooth connection failed after pairing; closing
and restarting the console restored operation. The underlying failure
was not diagnosed. Further hardware arithmetic and reconnect regression
testing remains future work.

## AVR versus PIC18 — linked size audit, December 22, 2026

Physical development builds, both -Os and Compact:

| Target | Flash capacity (bytes) | Linked program (bytes) | Used | Remaining (bytes) |
| --- | ---: | ---: | ---: | ---: |
| ATmega328P (16 MHz, stack monitoring enabled) | 32768 | 16256 | 49.6% | 16512 |
| PIC18F27Q43 (64 MHz oscillator, 16 MHz instruction clock) | 131072 | 43854 | 33.5% | 87218 |

The PIC build is 2.70 times the size of the AVR build (27598 bytes
larger). Both use software FP32; the difference is not attributable
to double-precision arithmetic. The AVR's 16256-byte figure includes
the stack-monitoring feature; the earlier build without it measured
16172 bytes. The PIC scan of ELF flash sections independently confirms
43854 bytes excluding debug information and configuration bytes.
The -O3 programmer word count reported above is a separate metric.

Selected function sizes from the AVR ELF symbol table (avr-nm) and
XC8's CODE symbol address pairs (function start and __end_of marker):

| Function | AVR bytes | PIC18 bytes |
| --- | ---: | ---: |
| pow / powf | 160 | 5422 |
| asin / asinf | 54 | 592 |
| atan / atanf | 94 | 1028 |
| exp / expf | 116 | 1012 |
| log / logf | 160 | 1060 |
| sqrt / sqrtf | 140 | 614 |
| tan / tanf | 74 | 576 |
| strtod / strtof | 668 | 1776 |
| calc_key | 1268 | 2266 |
| paint | 1504 | 932 |

The PIC also reports log10f (1346 bytes), efgtoa (1374 bytes),
and pi_compute (562 bytes). These observations suggest a substantial
cost for the PIC mathematics and numeric conversion implementations.
The AVR uses shared floating-point helpers; the PIC can inline or
specialize functions. Individual symbol extents are therefore not
the full transitive cost of calling a function, and should not be
summed as a precise library total. The calculator ports also differ
in formatting implementation, platform code, RX buffer sizing and
stack/static workspace placement. Neither build is intended as a
controlled compiler-only experiment.

AVR measurement (existing stack-monitoring build):

```sh
cd ~/Documents/WebSites/gethub/JAC/libraries/AVR &&
make EXAMPLE=jcalc-avr COMPACT=1 &&
make size EXAMPLE=jcalc-avr COMPACT=1 &&
avr-nm --print-size --size-sort --radix=d --defined-only \
.build/atmega328p-16000000UL-115200-64-64-stack-compact/jcalc-avr.elf |
tail -60
```

PIC measurement:

```sh
cd ~/Documents/WebSites/gethub/JAC/libraries/PIC/.build/pic18f27q43-115200-1-Os &&
python3 - <<'SCRIPT'
symbols = {}
with open("jcalc-pic.sym") as f:
    for line in f:
        p = line.split()
        if len(p) >= 4 and p[3] == "CODE":
            try:
                symbols[p[0]] = int(p[1], 16)
            except ValueError:
                pass
functions = []
for name, end in symbols.items():
    if name.startswith("__end_of_"):
        func = name[len("__end_of"):]
        if func in symbols and end > symbols[func]:
            functions.append((end - symbols[func], func))
for size, name in sorted(functions, reverse=True)[:60]:
    print(f"{size:5d}   {name}")
print("Matched functions:", len(functions))
SCRIPT
```

For applications dominated by control logic rather than scientific
mathematics, the same size ratio may not apply. The PIC still provides
substantially more absolute free flash and more SRAM. A compact
mathematics or conversion library could be investigated separately
with numerical regression tests, but no firmware, algorithm or
toolchain change is made for this audit.

<!-- PIC24 hardware acceptance 2026-12-22 -->
## PIC24FJ64GA002 hardware-tested calculator

The PIC24FJ64GA002 port is no longer a compile-only preview. The
calculator, Info and 50-digit Easy as π screens were demonstrated on
Android over an external HC-05. The 50-digit result is 23,662 us
(23.662 ms), nominal 32 MHz Fosc / 16 MHz instruction clock, Timer1
at 2 MHz, 32-bit software float/double, 382-byte spigot workspace.
XC16 v2.10 free edition, -O1; no paid optimization license.
The PIC16 preview does not have a hardware benchmark.

See the PIC24 hardware notes for wiring, build and programming.

[PIC24 hardware notes](../../PIC24-PREVIEW.md)

<!-- PIC-BENCHMARK-FINAL:BEGIN -->
## Hardware benchmark results

PIC18F27Q43 calculator, Info and 50-place π demonstrated through Android
JAC. Fastest recorded result: 237.293 ms; explicit -O2: 245.692 ms.
See [PIC benchmark results](../../../../docs/PIC-Benchmarks.md) for
compiler-size and timing comparisons.
<!-- PIC-BENCHMARK-FINAL:END -->
