# JAC Scientific Calculator (jcalc-stm32) — F303K8 and F446RE

The first native STM32 application, using an unmodified copy of the
AVR calculator engine, key IDs and Easy as π integer benchmark. The
calculator frontend matches the other JAC calculators while reporting
the processor, clock, UART transport and floating-point precision accurately.

| Hardware | Configuration |
| --- | --- |
| Board | NUCLEO-F303K8, ATmega programmer not required |
| CPU | Cortex-M4F, 64 MHz nominal HSI/PLL |
| Flash | 64 KiB |
| SRAM | 12 KiB normal, 4 KiB CCM (unused initially) |
| FPU | Hardware single precision, software double precision |
| Calculation | Native double (64 bits, 15 guaranteed digits) |
| Timer | TIM2 free-running 32-bit counter, 64 MHz nominal |
| Serial | USART2 PA2 TX / PA15 RX, AF7, onboard ST-LINK VCP |
| Serial format | 115200 8N1, no flow control, Compact JSON |

No external wiring or additional programmer is required. The default
ST-LINK virtual COM connection is used; SWD stays enabled on PA13/PA14.
No flash option bytes or fuse-like settings are modified. Saving calculator
memory or settings across power loss is not implemented, consistent with the
other calculator examples.

## Build

From the repository root:

```sh
cd libraries/STM32 &&
make test &&
make &&
make size
```

`make test` uses the host compiler for the calculator engine and both JSON
wire modes. `make` uses the ARM cross-compiler. Compact is the firmware default;
`make COMPACT=0` selects Verbose. The initial image is
`.build/stm32f303k8-64000000-115200-1/jcalc-stm32.bin`.
The linker produces a map and checks that the bounded libc heap and minimum
stack fit within main SRAM. Flash is limited to 64 KiB.

## Program and connect

After a successful build:

```sh
cd libraries/STM32 &&
st-flash --reset write .build/stm32f303k8-64000000-115200-1/jcalc-stm32.bin 0x08000000
```

Use the already verified ST-LINK permissions. The flash operation replaces
the board's factory demo application. Open JAC with USB serial, the board's
virtual COM device (on the development i5, /dev/ttyACM0), 115200 8N1,
no flow control and Compact JSON. The calculator periodically requests
DATETIME until the console responds. Reconnection restores the active
screen and calculator state while power remains on.

Test basic arithmetic, the scientific keys, Info, and 10, 25 and 50 decimal
places in Easy as π, then disconnect and reconnect. Record observed timings
as individual results, not averaged benchmarks. The counter times the
calculation alone, not console transmission or formatting, and wraps after
approximately 67 seconds. The clock is nominal, not calibrated.

## Verification

The engine and fixed-width integer spigot source match the existing AVR
example byte for byte. Host integration tests passed in both wire modes
for initial handshake, arithmetic, Info, π output at all three lengths,
and retention of the active screen and result on reconnect. The native
ARM build succeeded on the Debian 12 i5 with GCC 12.2.1. ST-LINK programming
and the Compact JSON calculator, Info and 50-digit Easy as π screens
were demonstrated on physical hardware using the Linux console over
the onboard virtual COM port. Full hardware key/transport regression,
reconnect acceptance and distribution packaging remain pending.

## Physical benchmark and memory usage — December 21, 2026

Same NUCLEO-F303K8, nominal 64 MHz HSI/PLL, 115200 baud, Compact JSON,
same 50-decimal-place integer spigot and 382-byte work array. Only compiler
optimization options changed; floating-point precision remained 64-bit
double, implemented in software. The benchmark is integer-only.

| Build | Text (B) | Data (B) | BSS incl. reserved heap (B) | Flash text + data (B) | Observed time (µs) |
| --- | ---: | ---: | ---: | ---: | ---: |
| -Os (default) | 56,912 | 472 | 3,632 | 57,384 | 5,150.468 |
| -Os + LTO (build only) | 56,752 | 472 | 3,640 | 57,224 | Not measured |
| -O3 | 61,256 | 472 | 3,632 | 61,728 | 4,130.875 |

Flash usage here is the section-size sum from arm-none-eabi-size, excluding
alignment gaps and debug sections. BSS includes the 3 KiB reserved Newlib
heap, not measured live heap consumption; stack occupancy was not measured.
The 4 KiB CCM is unused. LTO saved only 160 bytes of flash in this build.
The -O3 run took 19.8% less time for 4,344 additional reported flash bytes.
Both times are individual observations, not averages. Preserve -Os as
the default; no code or precision changes were made.

To reproduce the separate optimized build without replacing the baseline:

```sh
cd libraries/STM32 &&
make BUILD=.build/stm32f303k8-O3 \
CFLAGS="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -O3 -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fdata-sections" \
all size
```

After a successful build:

```sh
cd libraries/STM32 &&
st-flash --reset write .build/stm32f303k8-O3/jcalc-stm32.bin 0x08000000
```

The LTO inspection build used the same flags except -Os instead of -O3,
with -flto appended and BUILD=.build/stm32f303k8-lto. It was compiled
but no physical timing was recorded. The linker map identifies substantial
Newlib numeric conversion and software double math code; reducing precision
or replacing those routines is deferred. See the [project benchmark
table](../../../../README.md#easy-as-π--50-decimal-places) for the
cross-platform comparison.

References:
- [STM32F303x6/x8 data sheet](https://www.st.com/resource/en/datasheet/stm32f303k8.pdf)
- [RM0316 reference manual](https://www.st.com/resource/en/reference_manual/DM00043574.pdf)
- [UM1956 Nucleo-32 board manual](https://www.st.com/resource/en/user_manual/dm00231744-stm32-nucleo32-boards-mb1180-stmicroelectronics.pdf)

## NUCLEO-F446RE (Update 03)

| Hardware | Configuration |
| --- | --- |
| CPU | Cortex-M4F, 180 MHz nominal HSI/PLL with over-drive |
| Flash | 512 KiB |
| SRAM | 128 KiB main, 4 KiB backup (unused) |
| FPU | Hardware single precision, software double precision |
| Serial | USART2 PA2 TX / PA3 RX, AF7, onboard ST-LINK VCP |
| Benchmark | TIM2 90 MHz, free-running 32-bit; wrap ~47.7 s |
| Protocol | Compact default, 115200 8N1 |

Use the Nucleo's onboard USB programmer; no additional wiring is needed.
Leave the F303K8 disconnected when programming the F446RE to avoid selecting
the wrong ST-LINK. Under normal Nucleo power the target operates at 3.3 V.
The F446RE image uses HSI and the main PLL (M=16, N=360, P=2) and enables
the on-chip flash prefetch and instruction/data caches. It does not enable
native USB or require a 48 MHz USB clock.

From the JAC repository root:

```sh
cd libraries/STM32 &&
make test BOARD=stm32f446re &&
make BOARD=stm32f446re OPT=-O3 all size
```

After successful compilation and confirming the F446RE is the only target:

```sh
cd libraries/STM32 &&
st-flash --reset write .build/stm32f446re-180000000-115200-1-O3/jcalc-stm32.bin 0x08000000
```

Open the console at the detected ST-LINK USB serial device, 115200 8N1.
Confirm Info shows STM32F446RE, 180 MHz, double precision 64/15 and TIM2
90 MHz. Test basic arithmetic, the scientific keys and Easy as π at all
three digit lengths. Record the 50-digit result and size before adding a
measured entry to the cross-platform table. Both targets retain the same
calculator engine and integer spigot; only platform and metadata differ.
`OPT=-O3` isolates the optimized build; omitting OPT retains the usual
-Os baseline. The F303K8 remains the default board and its existing
build/flash commands remain valid.

Host integration tests pass for both STM32 targets in both wire modes,
including a simulated one-microsecond benchmark tick conversion. Target
firmware compilation succeeded on the development i5. The operator
physically demonstrated ST-LINK programming, the Linux console calculator,
Info and the 50-digit Easy as π result. Full key, reconnect and wireless
regression remain pending.

References:
- [STM32F446RE data sheet](https://www.st.com/resource/en/datasheet/stm32f446re.pdf)
- [RM0390 reference manual](https://www.st.com/resource/en/reference_manual/rm0390-stm32f446xx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)

### F446RE physical benchmark and memory usage — December 21, 2026

Observed individual 50-decimal-place integer spigot results, with the
same 382-byte work array and -O3 compiler optimization:

| Target | CPU clock (nominal) | Text (B) | Data (B) | BSS incl. reserved heap (B) | Flash text + data (B) | Observed time (µs) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| F303K8 | 64 MHz | 61,256 | 472 | 3,632 | 61,728 | 4,130.875 |
| F446RE | 180 MHz | 61,496 | 472 | 3,632 | 61,968 | 1,341.422 |

The F446RE uses 240 more reported flash bytes than the F303K8 -O3
build and the same reported data and BSS. Text + data is approximately
11.82% of its 512 KiB flash. Data + BSS (including the reserved 3 KiB
heap, but not stack) is 4,104 bytes, approximately 3.13% of its 128 KiB
main SRAM. Actual stack/heap high-water marks were not measured. The
observed runtime ratio is 3.08:1. Nominal clocks, flash architecture,
and compiler-generated instruction sequences affect these results;
timings are individual observations, not statistical averages.
