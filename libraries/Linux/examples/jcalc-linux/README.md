# JAC Scientific Calculator (jcalc-linux) — native Linux

Phase 5 development example, protocol draft 0.21. This is a native C
application, separate from the AVR and Arduino calculators. It uses the installed
JAC Linux client static library and does not require a console or GTK on
the calculator host.

## Prerequisites and build

Install the current, architecture-appropriate JAC Linux development package
(`jac-client-dev`) and build tools. Check that the package matches the
current protocol draft; the Debian package version alone does not identify
the protocol draft. Standard installed development packages use Compact JSON. Check the installed mode
with `pkg-config --variable=json_mode jac-client`.

From this example directory:

```sh
pkg-config --modversion jac-client
pkg-config --cflags --libs jac-client
make
make test
make test-tcp
```

The last test requires Python 3 and tests using local TCP, no GUI. The
calculator itself is linked through pkg-config, using the public installed
headers and archive. The numeric engine and tests are local application
sources. No JAC library source is compiled into the application.

## Run on a Pi or Linux desktop

```sh
./jcalc-linux --tcp 50000
```

Select TCP/IP and Compact JSON on the JAC console (or Verbose if the library
was explicitly built in Verbose mode). Enter the calculator
host's IP address and port 50000. The calculator host listens for a
connection, performs a DATETIME exchange, and paints the screen.
Use a trusted local network. The TCP transport itself is not encrypted
or authenticated.

Other supported configurations:

```sh
./jcalc-linux /dev/serial0
./jcalc-linux /dev/ttyGS0 115200
./jcalc-linux --bluetooth
```

Select the actual configured serial device and matching baud on both ends
(8N1, no flow control); USB gadget mode needs prior OS configuration.
Bluetooth SPP requires the installed JAC helper and working BlueZ setup.
Direct RFCOMM channel selection (`--bluetooth CHANNEL`) is for
diagnostic use. These transports use the same managed connection API as
jsmoke-linux. Ctrl+C stops the application.

## Android console demonstration — December 17, 2026

<img src="../../../../consoles/Android/images/oneplus-calculator-update05.webp" alt="Android JAC console rendering the Linux calculator over TCP/IP" width="40%" align="right">

The same native Linux Calculator running on paul-i5 was demonstrated on
a OnePlus 11 handset (Android 16) using the native Android JAC console
over TCP/IP in Compact mode. No change to the calculator source, numerical
engine, screen definitions or protocol was needed. Enter the Linux host's
reachable LAN address and port 50000 in the Android Connection / Device
page. See the [Android console development README](../../../../consoles/Android/README.md)
for command-line build and installation instructions.

The image shows Android development update 05; update 06 subsequently
refined the navigation, indicators and status line. All calculation and
benchmark execution still occurs on the Linux client, so this demonstrates
console portability rather than measuring the phone's CPU.

<br clear="all">

## Calculator

Immediate-execution arithmetic and scientific functions match the
embedded calculator. The calculator engine, input capacity and pi benchmark
are unchanged copies of the embedded sources. The fixed/scientific display
cutoffs are unchanged; calculated results use native double precision
(DBL_DIG significant digits, normally 15).
The hardware information page reads kernel/device-tree information where
available; unavailable data is explicitly identified. The CPU clock is a
snapshot taken when the page is painted, not a fixed clock or continuous
measurement. The maximum is the configured CPU 0 scaling limit. Hardware
FP reporting uses kernel CPU feature names; an unreported flag does not
prove hardware FP is absent. Native double arithmetic is used; software
FP and optional FP32 mode are not implemented yet.

Easy as π retains the microcontroller screen, with 10, 25 and 50 decimal
places, one result field, the same colors and the same 382-byte workspace.
The integer spigot source is unchanged; the timing source is Linux-specific.
The regression test compares all three results to known correct digits.
Longer benchmarks and different layouts are deferred.

Timing uses CLOCK_MONOTONIC and displays elapsed microseconds to three
decimal places. It excludes communication, UI painting and result
formatting, but includes the calculation call and clock measurement
overhead; scheduler preemption may affect the result. Displayed
decimal places do not guarantee nanosecond measurement accuracy.

Calculator and benchmark state are retained across managed connection
recovery; queued actions from the previous connection are cleared.

## Hardware demonstrations — December 16, 2026

All seven Linux targets demonstrated the scientific calculator, hardware
information page and Easy as π through the same JAC console on paul-i5
using Compact JSON over TCP/IP port 50000. The Pi builds were cross-compiled
on paul-i5; the Pi 5 booted the same OS disk as the Pi 4 and was correctly
identified from device-tree information despite retaining the Pi 4 hostname.

<p align="center">
  <img src="images/pi-5-calculator.webp" alt="Pi 5 scientific calculator" width="30%">
  <img src="images/pi-5-info.webp" alt="Pi 5 hardware information" width="30%">
  <img src="images/pi-5-easy-as-pi.webp" alt="Pi 5 Easy as pi, 50 digits in 49.463 microseconds" width="30%">
</p>

*Three views of the same application running on the Pi 5; the screenshots
are from the physical demonstration.*

### Raspberry Pi Zero W

<img src="images/pi-zero-w-battery.webp" alt="Battery-powered Pi Zero W in a transparent enclosure" width="40%" align="right">

The original Raspberry Pi Zero W Rev 1.1, with one ARM1176 core, ran
Raspbian 12 Bookworm (armv6l) and reported 427 MiB of OS-visible RAM.
The tiny battery-powered system was the first Pi calculator test.
Its configured maximum was 1000 MHz; the calculator reported a 700 MHz
clock snapshot. The clock was not locked for the benchmark. The
processor-specific build calculated 50 decimal places in 1755.968 µs.
No later timing was substituted for that measurement.

<br clear="all">

### Raspberry Pi 2 — Pink Pi

<img src="images/pi-2-pink-pi.webp" alt="Pi 2 Model B in its pink enclosure" width="40%" align="right">

The Pi 2 Model B Rev 1.1 ran Raspbian 12 Bookworm with four Cortex-A7
cores and 921 MiB of OS-visible RAM. The calculator reported 900 MHz.
The ARMv6-compatible build took 1260.494 µs; the Cortex-A7 build took
233.494 µs. Disassembly of the target-specific calculator showed
hardware integer division (`udiv`). Both runs produced the same correct
50 decimal places.

<br clear="all">

### Raspberry Pi 3 — Blue Pi

<img src="images/pi-3-blue-pi.webp" alt="Pi 3 Model B with blue camera enclosure" width="40%" align="right">

The Pi 3 Model B Rev 1.2 ran 32-bit Raspbian 12 Bookworm with four
Cortex-A53 cores and 921 MiB of OS-visible RAM. Initial testing showed
600 MHz and under-voltage/throttling flags. After correcting the power
supply/cable arrangement, the flags were clear (`0x0`) and the
CPU clock reached 1200 MHz. The ARMv6-compatible build
then took 787.745 µs; with the performance governor subsequently selected,
the Cortex-A53-targeted 32-bit build took 145.258 µs. The earlier 1578.697 µs run at a reported 600 MHz is retained
only as diagnostic history; it is not an equivalent comparison.

<br clear="all">

### Raspberry Pi 4 and Pi 5

<img src="images/pi-4-hardware.webp" alt="Pi 4 in a transparent fan-cooled case on the USB SSD" width="40%" align="right">

The Pi 4 Model B Rev 1.2 (Cortex-A72, 3795 MiB of OS-visible RAM) ran
64-bit Debian 13 Trixie. The CPU 0 snapshot and configured maximum were
1500 MHz. The final Cortex-A72 build took 93.942 µs, essentially unchanged
from the initial generic AArch64 build (93.835 µs).

<br clear="all">

<img src="images/pi-5-hardware.webp" alt="Pi 5 in a black ventilated case using the same USB SSD" width="40%" align="right">

The Pi 5 Model B Rev 1.0 (Cortex-A76, 8058 MiB of OS-visible RAM) ran
the same 64-bit Debian 13 installation. Before the test the ARM clock
was 2400.020480 MHz, temperature 42.2°C and throttling flags `0x0`.
The performance governor was selected and the calculator reported
2400 MHz. The Cortex-A76 build took 49.463 µs.

<br clear="all">

### AMD64 desktops

The garage Core i7-3770K (Ivy Bridge) ran Debian 12 Bookworm with
8 logical CPUs and 15681 MiB of OS-visible RAM. The configured CPU 0
maximum was 3900 MHz; readings were dynamic (1600.144 MHz on the main
screen, 1743.373 MHz on Info). Its processor-specific build took 73.473 µs.
The original schedutil governor was noted before testing.

paul-i5, a Core i5-12600K (Alder Lake), ran Debian 12 Bookworm with
16 logical CPUs and 15766 MiB of OS-visible RAM. Its configured CPU 0
maximum was 4900 MHz. The initial generic build took 51.127 µs and
the native processor-specific build took 47.931 µs. CPU 0 snapshots
during the latter demonstration were 1568.841 and 4239.559 MHz.

Neither Intel processor's clock nor the core executing the benchmark
was measured throughout the calculation. The results are not a
controlled comparison of maximum or fixed-frequency performance.

## Easy as π — benchmark results

The same 50-decimal-place integer spigot source and 382-byte working
array were used. The final Linux measurements below use the
processor-specific calculator executable compiled at `-O2`.

| Target | OS/architecture | Clock snapshot / limit | Time (µs) |
| --- | --- | --- | ---: |
| Pi Zero W | Raspbian 12 armv6l | 700 / 1000 MHz | 1755.968 |
| Pi 2 | Raspbian 12 armv7l | 900 / 900 MHz | 233.494 |
| Pi 3 | Raspbian 12 armv7l | 1200 / 1200 MHz | 145.258 |
| Pi 4 | Debian 13 aarch64 | 1500 / 1500 MHz | 93.942 |
| Pi 5 | Debian 13 aarch64 | 2400 / 2400 MHz | 49.463 |
| Garage Core i7-3770K | Debian 12 x86_64 | Dynamic / 3900 MHz | 73.473 |
| paul-i5 Core i5-12600K | Debian 12 x86_64 | Dynamic / 4900 MHz | 47.931 |

These are single observed calculations, not averages. The displayed
clock is a CPU 0 snapshot at screen paint; it is not a measured
calculation frequency. All reported Linux systems had 64-bit double
with 15 guaranteed decimal digits and a reported 1 ns CLOCK_MONOTONIC
resolution; this does not imply nanosecond timing accuracy.
This benchmark is integer-only, not a floating-point benchmark. See the
[project README](../../../../README.md#easy-as-π--50-decimal-places)
for the embedded and Linux comparison in milliseconds.

### Why target-specific compilation matters

| Target | Initial compatible build (µs) | Target-specific (µs) | Observed speedup |
| --- | ---: | ---: | ---: |
| Pi 2 | 1260.494 | 233.494 | 5.40× |
| Pi 3 (power corrected) | 787.745 | 145.258 | 5.42× |
| Pi 4 | 93.835 | 93.942 | Essentially unchanged |
| Core i5-12600K | 51.127 | 47.931 | 1.07× |

An ARMv6-compatible binary was suitable for demonstrating portability
on the Pi 2 and Pi 3, but the ARMv6 instruction set does not provide
hardware integer division. Compiling the same source for the actual
Cortex-A7 and Cortex-A53 processors allowed their integer division
instructions to be used. Generic AArch64 already provides integer
division, as does generic AMD64. The small changes measured on Pi 4
and the i5 do not establish a repeatable compiler speedup.

Keep the library and source portable, but compile the benchmark
application for its actual processor. The portable packaged client
library is shared by the target-specific calculator builds; library
sources are not compiled into the calculator.

### Build configuration used for the final measurements

All builds used `-D_POSIX_C_SOURCE=200809L -O2 -std=c99 -Wall -Wextra -Werror`.
The program sources were `main.c calculator.c platform.c`, using the
installed development package's `pkg-config --cflags --libs jac-client`
and linking with `-lm`. The additional CPU flags were:

| Target | Compiler / ABI | Additional CPU flags |
| --- | --- | --- |
| Pi Zero W | ARMv6 hard-float | `-mcpu=arm1176jzf-s -mfpu=vfp -mfloat-abi=hard` |
| Pi 2 | ARM 32-bit hard-float | `-mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard` |
| Pi 3 | ARM 32-bit hard-float | `-mcpu=cortex-a53 -mfpu=neon-fp-armv8 -mfloat-abi=hard` |
| Pi 4 | AArch64 | `-mcpu=cortex-a72` |
| Pi 5 | AArch64 | `-mcpu=cortex-a76` |
| Garage i7 | AMD64 | `-march=ivybridge` |
| paul-i5 | AMD64 | `-march=native` (run on paul-i5) |

Use the ARMv6 hard-float cross compiler
`~/toolchains/cross-pi-gcc-12.2.0-0/bin/arm-linux-gnueabihf-gcc`
for the 32-bit Raspberry Pi builds. Pi 2 and Pi 3 use the same
ARMv6-compatible JAC archive but their calculator code is optimized
for their own CPUs. Pi 4 and Pi 5 use `aarch64-linux-gnu-gcc` with
`--sysroot="$HOME/Toolchains/arm64-bookworm"` and the ARM64 JAC archive.
The client package was extracted into a separate staging directory
on paul-i5 with `dpkg-deb -x`; pkg-config was pointed at that directory,
not at the native AMD64 library.

For example, the following reproduces the Pi 2 calculator build
from the repository root when the Compact armhf development package
has already been generated:

```sh
cd ~/Documents/WebSites/gethub/JAC &&
mkdir -p .build/pi-zero-client .build/pi-2-calculator &&
dpkg-deb -x libraries/Linux/.build/packages/jac-client-dev_1.0.0_armhf.deb \
    .build/pi-zero-client &&
(
    export PKG_CONFIG_SYSROOT_DIR="$PWD/.build/pi-zero-client"
    export PKG_CONFIG_LIBDIR="$PKG_CONFIG_SYSROOT_DIR/usr/lib/arm-linux-gnueabihf/pkgconfig"
    export PKG_CONFIG_PATH=
    ~/toolchains/cross-pi-gcc-12.2.0-0/bin/arm-linux-gnueabihf-gcc \
        -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
        -D_POSIX_C_SOURCE=200809L -O2 -std=c99 -Wall -Wextra -Werror \
        $(pkg-config --cflags jac-client) \
        libraries/Linux/examples/jcalc-linux/main.c \
        libraries/Linux/examples/jcalc-linux/calculator.c \
        libraries/Linux/examples/jcalc-linux/platform.c \
        $(pkg-config --libs jac-client) -lm -o .build/pi-2-calculator/jcalc-linux
)
```

Do not run a processor-specific executable on an incompatible processor
or ABI. Copy the matching binary to the target using SCP, open an
interactive SSH session and run `./jcalc-linux --tcp 50000` (using
the name assigned to the transferred binary). On Raspberry Pi, check
power/throttling flags and requested clock before timing. Do not
overclock for this comparison.

The generic compatibility packages remain useful for distribution;
repeatable processor-specific Makefile targets remain future Phase 5 work.

## Status and remaining work

Initial AMD64 arithmetic, benchmark and TCP loopback regressions passed
against independently installed development libraries in Compact and
Verbose modes. The simulator verifies calculator button rows, Easy as π
layout and colors, all three results, timing and reconnection with
retained application state. Physical TCP/IP demonstrations of all seven
Linux systems are now complete.

Remaining: add reproducible target-specific build targets, include
the example in Linux client distributions, exercise physical calculator
serial, USB gadget and Bluetooth, and perform clean-machine acceptance
testing before release review. This is a development milestone, not
an official release.
