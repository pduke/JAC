<p align="center">
  <img src="assets/jac-readme-banner.png" alt="JAC 1.0 — JSON Automation Console" width="40%">
</p>

JSON Automation Console — A universal graphical interface for client applications, from small microcontrollers to Linux computers.

JAC allows a client to construct and manage a native graphical interface at runtime using a lightweight JSON protocol.

## Release and project scope

JAC 1.0 is the first intended production release, currently in development.
The original JAC 0.1 prototype is preserved unchanged in `legacy/JAC-0.1/`.
JAC 1.1 and later releases will introduce subsequent enhancements.
The console and all client libraries share the project release version;
Arduino library metadata expresses 1.0 as `1.0.0`. Protocol working-draft
numbers are independent of the project release. Keep download filenames stable.

JAC makes the human interface another peripheral of the microcontroller.
The client defines its interface without knowledge of the console operating
system, graphics system or hardware. Keep the protocol portable, efficient,
simple and easy to adopt. Complete, test, document and release 1.0 before
introducing significant new functionality.

Phase 6 introduces a native Android console, with support for older phones
and tablets wherever practical as dedicated touchscreen panels. The first
TCP/IP calculator demonstration is working on a physical Android phone.
Full widget and transport compatibility remain prerequisites for JAC 1.0.
File upload/download is a future enhancement for configuration, logs,
calibration, settings, recipes, operating profiles and firmware distribution;
no file-transfer protocol or implementation is planned for the current release.

The long-term value of JAC will be measured not by the amount of code we
write, but by what other people are able to accomplish with it.

## JAC application naming

Applications have a descriptive name and a short lowercase identifier.
Use the same identifier across platforms, with a platform suffix for each
implementation, example directory, primary Arduino sketch, and executable
or firmware name.

| Application | Native AVR | Arduino | Native Linux |
| --- | --- | --- | --- |
| JAC Scientific Calculator (jcalc) | `jcalc-avr` | `jcalc-arduino` | `jcalc-linux` |
| JAC Library Smoke Test (jsmoke) | `jsmoke-avr` | `jsmoke-arduino` | `jsmoke-linux` |

Choose the actual processor or board using the platform's existing build
options. The standalone initial serial test in `examples/SerialSmokeTest`
is independent of the JAC client libraries and is not a jsmoke implementation.

## Linux development setup

On Debian and Raspberry Pi OS, install the recommended development toolkit:

```bash
sudo apt update
sudo apt install -y \
    build-essential \
    git \
    pkg-config \
    gdb \
    libgtk-4-dev \
    libcjson-dev \
    libudev-dev \
    libx11-dev
```

Verify the library versions:

```bash
pkg-config --modversion gtk4 libcjson x11
```

JAC targets GTK 4.8 or newer and uses cJSON, not JSON-GLib. X11 development support is optional and enables window positioning under X11. GDB and libudev development headers are included in the recommended toolkit but are not required by the current console Makefile.

## Build and run

From the repository root:

```bash
cd consoles/Linux
make
./jac
```

## Linux console installation package (development)

A native Debian package can now be generated from the repository root:

```bash
sudo apt install dpkg-dev
make -C consoles/Linux deb
sudo apt install ./consoles/Linux/.build/packages/jac-console_0.0.0.43_amd64.deb
```

The build requires the Linux development dependencies listed above (including
`libx11-dev`). Launch the installed console from the desktop menu or with
`/usr/bin/jac`. The package includes the launcher and icons, declares runtime
dependencies, and leaves per-user configuration intact.

On December 12, 2026, the AMD64 package was built and installed successfully
on Debian 12; the console opened and its icon appeared in GNOME. This was a
development-machine test, not yet a clean-system acceptance test. Desktop launcher operation and local package reinstallation were subsequently
verified on December 13. Because development packages retain the same version,
reinstallation alone does not refresh an older build: regenerate the package
from current sources with `make -C consoles/Linux deb`, close the console,
and install the newly generated package with `sudo dpkg -i` using the path
above. On December 13,
2026, the ARM64 console was cross-compiled on the same AMD64 host using a
Debian 12 ARM64 sysroot, installed on Raspberry Pi OS based on Debian 13,
and successfully connected to the smoke test (zero errors displayed). The ARM64
cross-build target is `make -C consoles/Linux deb-arm64`. See the
[packaging instructions](consoles/Linux/packaging/README.md).

These are development packages, not an official release. Public release remains
subject to Phase 6 completion and final package and clean-system acceptance. The plan is to generate distribution packages centrally on the
AMD64 development machine, cross-compiling where required.

## Linux client installation packages (development)

The static C client library, headers, pkg-config metadata, smoke test executable
and source, Bluetooth helper and documentation can be packaged on the AMD64
build host:

```bash
make -C libraries/Linux deb
make -C libraries/Linux deb-arm64
make -C libraries/Linux deb-armv6
```

The resulting `jac-client-dev_1.0.0_{amd64,arm64,armhf}.deb` packages and
checksums are in `libraries/Linux/.build/packages/`. The armhf package is
specifically built for ARMv6 hard-float Raspberry Pi OS 32-bit Bookworm,
including the original Pi Zero and Zero W.

After installing the appropriate local package with `sudo apt install`,
compile an application without the JAC source repository:

```bash
gcc myapp.c $(pkg-config --cflags --libs jac-client) -o myapp
```

On December 13, 2026, installation and smoke-test operation using the installed
client packages passed on AMD64, ARM64 (Pi 5) and ARMv6 (Pi Zero). The installed
example was independently compiled on AMD64 and the Pi Zero. Clean-system
acceptance testing and installed Bluetooth helper testing remain pending.
See the [client packaging instructions](libraries/Linux/packaging/README.md)
for build prerequisites, installation and example source locations.
The native AVR calculator is complete on BM168 and BM328. The Arduino
calculator is working on the classic Nano, Pico 2 W and ESP32; physical Uno
testing remains open. Linux calculator TCP demonstrations have passed on seven
systems. Distribution integration and clean-system acceptance remain pending
before public release.

## Identifying a console build

The Linux and Android consoles share a development version, initially
**0.0.0.42**. Increment the fourth number for each new development console
revision, not each local recompilation. JAC 1.0 remains the intended first
production release. The installed version appears at the right of the Appearance
heading on the Configuration / Connection & Device page, in the default title, in GETCONSOLE,
and on Linux with `jac --version`. Linux console packages and the Android
APK versionName also use this number.

Update the Linux `jac-version.h` and Android `ConsoleVersion.java` together
and increment the Android versionCode monotonically. Run
`make -C consoles/Linux test-version` to check agreement.

## Application appearance

Both native consoles offer an operator-selected **Application theme** in
Configuration / Connection & Device: **Normal**, **Dark**, and **High Contrast**. Normal retains the previous native appearance. The
preference is local to each console, is remembered across launches, and
changes the application page immediately without reconnecting or rebuilding
the client screen. Explicit client FGCOLOR, BGCOLOR and BORDERCOLOR take
precedence; DEFAULT inherits the selected console theme. Other console
pages keep their native appearance. The Linux application content also
has an eight-pixel inset on all four sides, including live and developer
screens. Momentary application buttons have a small gap, increased vertical
padding and semibold text, closer to the Android presentation. No client firmware, Compact representation or protocol changes
are required. See [appearance acceptance tests](tests/linux-presentation-test.md#application-appearance).

## Platform testing

The Linux console has been built and tested on Debian 12 (x86-64, GTK 4.8.3) and Raspberry Pi OS based on Debian 13 (ARM64, GTK 4.18.6). The initial ARM64 build required no architecture-specific source changes. The newer GTK version produced API deprecation warnings; modernization remains planned. This records the initial portability test, not a complete regression test of subsequent changes.

On December 10, 2026, physical communications and reconnection tests passed
between the Linux console on paul-i5 and the original Raspberry Pi Zero W
over hardware UART, USB gadget serial, manual Bluetooth Classic RFCOMM and
TCP/IP. The managed Linux client preserves application state across connection
loss, and the console switches automatically between live and test screens.
Subsequent testing confirmed native Bluetooth RFCOMM communication using
pre-paired devices and explicit channel selection, after introducing a shared
nonblocking transmit ring. The console now opens on Configuration, selects
Application on connection, and Diagnostics on disconnection only when the
Application page is visible. Configuration and Diagnostics stay selected
when disconnected from those pages. Native Bluetooth application-restart recovery has since passed; physical Bluetooth adapter removal remains unverified.
See the [Linux client test results](libraries/Linux/README.md#physical-transport-regression--december-10-2026).

The Linux console includes a Bluetooth device scan and selection UI using
BlueZ/GIO. See [Bluetooth discovery testing](tests/linux-bluetooth-discovery-test.md)
for prerequisites, limitations and hardware verification. Device discovery
and selection, pairing with terminal authentication agents, and subsequent
native communication were verified on December 11. JAC now provides its own
temporary graphical confirmation agent, physically verified on December 11.
Phase 6 Linux update 02 adds legacy PIN entry for serial modules; for a
factory-default HC-05/HC-06, try 1234 first, then 0000 if rejected. These
are examples only, not JAC defaults or automatic attempts. See the
[legacy PIN pairing guide](tests/linux-bluetooth-discovery-test.md#legacy-pin-pairing--phase-6-linux-update-02).
Terminal and in-JAC graphical PIN pairing with subsequent BM328 calculator
operation passed on December 19; reconnecting to the bonded module was
reported very fast. Linux update 03 makes PIN/passkey entry visible and
enables both Connect buttons only for a Bluetooth address currently paired
in BlueZ. Saved pairings work without rescanning. See the
[update 03 verification checklist](tests/linux-bluetooth-discovery-test.md#paired-device-connection-guard--phase-6-linux-update-03).
Standard SPP service registration, automatic channel lookup with retry,
headless automatic pairing acceptance in temporary pairing mode, and
reconnection after application restart were verified on December 11. The
final continuous pairing mode was verified on the Pi Zero. See the
[SPP setup and test procedure](libraries/Linux/README.md#standard-bluetooth-spp).

On December 12, USB gadget serial (including cable removal/reinsertion), TCP/IP and native Bluetooth operation after a desktop reboot passed with the shared transmit buffering. Hardware UART adapter recovery initially failed to synchronize. Protocol draft 0.17 now requires a common CONNECT/DATETIME handshake across all transports; the operator confirmed successful physical UART recovery with this change. The other transports were tested before the final handshake change; their post-change physical regression remains open.

## Scientific calculator — development example

The [native AVR Calculator](libraries/AVR/examples/jcalc-avr/README.md)
(BM328 / BM168) demonstrates a complete client-defined scientific calculator:
weighted layouts, colored controls, dynamic styling, scientific notation,
memory, hardware information, calculation timing and the Easy as π integer
benchmark. All calculations execute on the client, with no calculator-specific
console or protocol changes. The AVR calculator is a neighbor of
`jsmoke-avr` and retains its state and active screen on reconnection.

December 13–14, 2026: BM328 and the original NerdKits BM168 passed physical
calculator testing. The complete BM168 build with LTO and SRAM monitoring
fits in 16204 bytes of flash at 7.3728 MHz and 115200 baud, leaving 180 bytes.
Easy as π calculated 50 decimal places in 384.19053 ms at 7.3728 MHz and
153.67622 ms at 18.432 MHz. BM328 at 18.432 MHz recorded 153.67839 ms.

BM168 also passed operator testing at 921600 baud with a 128-byte UART RX
buffer at 7.3728 MHz, and at **1152000 baud** with the same buffer at
18.432 MHz using the new Linux console baud option. The latter configuration
reported 268 bytes of untouched SRAM and nearly instantaneous screen painting.
This is ten times the original serial line rate, with no AVR source changes
required for the baud experiments. See the [calculator results and build
instructions](libraries/AVR/examples/jcalc-avr/README.md) for the test matrix
and limitations. The Arduino Nano, Pico 2 W, ESP32 and seven Linux systems have passed
physical calculator demonstrations (see milestones below). Clean-machine
acceptance and release review remain open.

## Compact JSON communications (draft 0.20)

Communications now offers **JSON mode: Verbose / Compact**, saved with the
connection settings and used for both directions on every transport. Compact
is now the default for new console configurations and the Arduino and Linux
client distributions. The console preserves explicitly saved JSON modes. Native
AVR source builds retain their existing settings and can select Compact with
`COMPACT=1`. Arduino users select Verbose only by editing the installed
library header (see [Arduino library instructions](libraries/Arduino/README.md)).
Compact uses a shared dictionary of unique two-letter
keywords without runtime translation on the client. The console handles
substitution and displays readable diagnostic JSON. Build a native AVR
client with `COMPACT=1` and select Compact before connecting. Verbose remains available; clients using the retired SETMODE API must be rebuilt for draft 0.21. The calculator's application logic
is unchanged; its two literal FILL arguments now use `JAC_FILL`.
On December 15, 2026, compact mode passed physical calculator testing on
BM168 and BM328 at 1152000 baud with a 128-byte UART receive buffer. BM168
flash usage fell from 16,196 to 16,016 bytes (180 bytes saved), with static
SRAM unchanged at 335 bytes. Faster screen painting was observed; actual
wire byte counts and paint timings have not yet been measured.

## Arduino calculator milestone — December 15, 2026

The [Arduino Calculator](libraries/Arduino/examples/jcalc-arduino/README.md) is
a separate, self-contained sketch. Standard Arduino IDE ZIP-library installation,
compilation and upload were verified on a classic ATmega328P Nano at 16 MHz,
115200 baud and Verbose JSON. Update 02 identifies the Nano correctly in the
title, header, footer and Info screen. Draft 0.21 subsequently passed on the
Nano at **1,000,000 baud, Compact JSON**, with the installed distribution's
default setting, standard Arduino IDE, FT232R USB-UART and unmodified 64-byte
Arduino RX buffer. The sketch's application baud was changed independently of
the old bootloader upload rate.

The 2,000,000-baud experiment did not achieve reliable synchronization: the
console received DATETIME requests but the Nano did not reliably accept the
replies. Increasing the Arduino core RX buffer to 128 and 256 bytes and retrying
after a clean rebuild did not solve the problem. The exact cause was not
instrumented. The original 64-byte buffer was restored and the Nano successfully
reconnected at 1,000,000 baud. The automatic CONNECT retries also recovered
from startup delay and a single invalid NUL byte. No Arduino core modification
is required for JAC.

Historical measurements (not linked sizes or timings of the latest build):

| Measurement | BM168 | BM328 | Nano |
|---|---:|---:|---:|
| Clock (MHz) | 18.432 | 18.432 | 16 |
| Baud | 1152000 | 1152000 | 115200 |
| JSON mode | Compact | Compact | Verbose |
| Flash used (bytes) | 16016 | 16016 | 18772* |
| Static SRAM (bytes) | 335 | 335 | 392* |
| Untouched SRAM after benchmark (bytes) | 268 | 1292 | 1231 |
| 50-digit Pi (ms) | 153.67622 | 153.67883 | 178.100* |

\* Nano flash, static SRAM and Pi timing were recorded with Update 01;
Update 02 confirmed the corrected board identity and the same SRAM watermark.
Current linked sizes and the latest Nano benchmark time have not been recorded.
The Arduino port retains separate application sources.
Physical testing on the Uno remains open.

## Bare-metal 2 Mbaud milestone — December 15, 2026

Changing only the BM328 crystal from 18.432 MHz to 16 MHz and selecting
the matching build clock and UART rate gave successful physical operation at
**2,000,000 baud**, Compact JSON, with the existing 128-byte UART RX ring.
No application or library source changes were required. All three calculator
screens and the 50-digit Pi calculation were exercised successfully.

| Measurement | BM328 (bare metal) | Arduino Nano |
|---|---:|---:|
| Processor | ATmega328P | ATmega328P |
| CPU clock | 16 MHz | 16 MHz |
| Highest successful application baud tested | 2000000 | 1000000 |
| UART RX allocation at that rate | 128 B | 64 B |
| 50-digit Pi time (ms) | 177.035 | 178.100* |

\* Earlier Nano benchmark measurement; not a new measurement of the final
Compact build. The platforms differ in their serial runtime and timer code.
At 2 Mbaud, 8N1, each byte occupies 5 us (80 CPU cycles at 16 MHz); nominal
UART divisor error is zero. The theoretical payload ceiling is 200000 bytes/s,
not measured sustained throughput. The Nano did not reliably synchronize
at this rate even with 128- and 256-byte RX buffers. The experiment did not
isolate the responsible bottleneck. The BM328 result is a hardware-tested
development milestone, not a guarantee of sustained throughput or reliability.
See the [native AVR calculator](libraries/AVR/examples/jcalc-avr/README.md)
for the reproducible build.

## Operator-controlled presentation (draft 0.21)

The Communications selectors truncate their displayed text as the window
narrows; the open list retains full names, and editable values are preserved.
Serial device labels show the current tty path before the hardware description;
the persistent by-id path remains the connection identity. Communications
logging defaults to off (RX/TX) and remembers the operator's choice between
sessions. Ignore errors also remembers its setting, defaults to unchecked
when absent and is restored before automatic connection. Connection events
and error counting remain unchanged. The operator verified persistence on
paul-i5 on December 16, 2026.
In Phase 6, both consoles use the title bar chevron to show or hide
navigation and the bottom status line. The operator preference is saved,
defaulting to expanded when absent. Toggling does not change the selected
page or transport session. The three LEDs stay visible. The old Ctrl+J
shortcut is retired in the Linux operator and developer consoles.
Clients now use SETTITLE, not SETMODE, in either JSON representation. Rebuild
the console and libraries together; the old command is deliberately rejected.
The historical flash/SRAM and calculation timing measurements above must
be repeated where not yet recorded for the current build before claiming any
size improvement.
The operator verified the narrower layout, tty-first device labels, logging
preference and navigation behavior during physical BM328 and Nano testing.
Broader GTK/theme and transport regression testing remains open.

## Phase 5 Linux calculator milestone — December 16, 2026

<img src="libraries/Linux/examples/jcalc-linux/images/pi-5-calculator.webp" alt="JAC scientific calculator running on Raspberry Pi 5" width="40%" align="right">

The [Linux scientific calculator](libraries/Linux/examples/jcalc-linux/README.md)
runs as a separate C application alongside `jsmoke-linux` and links against
the installed `jac-client-dev` library using pkg-config. It preserves the
microcontroller demo's screens, button layout, color scheme, arithmetic
engine, input capacity and Easy as π benchmark. The Linux application
reports processor and OS, CPU clock snapshots and configured limits, logical
CPUs, OS-visible RAM, native floating-point precision, transport and monotonic
timer resolution. The 64-bit double display uses 15 guaranteed decimal digits.
No calculator-specific console or protocol changes are required.

Physical TCP/IP demonstrations using Compact JSON on port 50000 passed on
the Pi Zero W, Pi 2, Pi 3, Pi 4, Pi 5, the garage Core i7-3770K and
paul-i5 (Core i5-12600K). All seven showed the calculator, hardware
information and Easy as π screens. The Raspberry Pi applications were
cross-compiled on paul-i5 against the packaged Linux development library;
the AMD64 applications also built there against the installed library.

The Pi 5 finished the 50-digit calculation in 49.463 µs, close to
the processor-specific i5 result of 47.931 µs. The Pi 2 and Pi 3 benefited
substantially from processor-specific builds that enabled hardware integer
division rather than ARMv6-compatible software division. See the
[Linux calculator README](libraries/Linux/examples/jcalc-linux/README.md)
for compiler flags, initial and final measurements, hardware photographs
and screenshots.

<br clear="all">

## Phase 5 microcontroller milestone — December 16, 2026

<img src="libraries/Arduino/examples/jcalc-arduino/images/pico-2w-hardware.webp" alt="Pico 2 W connected by native USB on a breadboard" width="40%" align="right">

The Raspberry Pi Pico 2 W (RP2350, Cortex-M33, 150 MHz) and original ESP32
(Xtensa LX6, 240 MHz) ran the same Arduino calculator and installed JACClient
library in Compact mode. All three screens and the correct 50-digit integer
benchmark result were demonstrated. The Pico 2 W used native USB CDC and
passed unplug/replug automatic reconnect. It measured 1481 µs with the CLI
optimized build and 1482 µs with the optimized IDE build; the unoptimized
IDE build measured 4916 µs.

<br clear="all">

<img src="libraries/Arduino/examples/jcalc-arduino/images/esp32-hardware.webp" alt="ESP32-WROOM-32 development board with CP2102 USB-UART" width="40%" align="right">

The ESP32 measured 1048 µs with the CLI -O3 build and 1091 µs with the IDE
build. Screen painting improved at 921600 baud compared with 115200; occasional
errors occurred at 1000000 baud. The ESP32 calculator now defaults to 921600.
The operator subsequently confirmed normal operation at 921600 baud and
attributed the earlier communication difficulty to an overly high experimental
baud rate. Routine transport regression testing remains part of release review.
Wi-Fi/TCP and Bluetooth demonstrations on both microcontrollers are deferred
until after 1.0. See the [Arduino calculator README](libraries/Arduino/examples/jcalc-arduino/README.md)
for build settings, photos, screenshots and limitations.

<br clear="all">

### Easy as π — 50 decimal places

The embedded and Linux demos use the same integer spigot source and
382-byte benchmark working array. Times are client-side calculations,
excluding communications and screen rendering.

| Target | CPU clock or reported limit | Calculation time (ms) |
| --- | ---: | ---: |
| BM168 | 7.3728 MHz | 384.19053 |
| BM168 | 18.432 MHz | 153.67622 |
| BM328 | 18.432 MHz | 153.67883 |
| BM328 | 16 MHz | 177.035 |
| Arduino Nano | 16 MHz | 178.100* |
| STM32F303K8 (native, -O3) | 64 MHz nominal | 4.130875 |
| STM32F446RE (native, -O3) | 180 MHz nominal | 1.341422 |
| Raspberry Pi Pico 2 W | 150 MHz | 1.481 |
| ESP32 | 240 MHz | 1.048 |
| Raspberry Pi Zero W | 700 MHz snapshot / 1000 MHz limit | 1.755968 |
| Raspberry Pi 2 | 900 MHz | 0.233494 |
| Raspberry Pi 3 | 1200 MHz | 0.145258 |
| Raspberry Pi 4 | 1500 MHz | 0.093942 |
| Raspberry Pi 5 | 2400 MHz | 0.049463 |
| Garage Core i7-3770K | Dynamic / 3900 MHz limit | 0.073473 |
| paul-i5 Core i5-12600K | Dynamic / 4900 MHz limit | 0.047931 |
| PIC16F18446 (standalone, -Os) | 32 MHz nominal | 741.124 |
| PIC18F27Q43 (native) | 64 MHz nominal | 237.293 |
| PIC24FJ64GA002 (native, -O1) | 32 MHz nominal | 23.662 |

\* Nano timing is an earlier recorded measurement, not a new measurement
of the final Compact build. Pico and ESP32 entries use the CLI -O3 builds.
Both STM32 entries use native -O3 builds; the F303K8 original -Os measurement
was 5.150468 ms. See the [STM32 build and memory comparison](libraries/STM32/examples/jcalc-stm32/README.md#physical-benchmark-and-memory-usage--december-21-2026).
The PIC18F27Q43 also measured 245.371 ms (-Os) and 245.692 ms (-O2);
see the [PIC calculator build and benchmark results](libraries/PIC/examples/jcalc-pic/README.md#physical-benchmark--december-22-2026).
All timings are individual observed runs,
not averages. CPU 0 frequency readings are snapshots, not measured
calculation frequencies. Clock scaling, scheduling, compilers, integer
widths and timer implementations differ. The benchmark measures the
application workload, not normalized instruction throughput or
floating-point performance.

Native AMD64 arithmetic and benchmark regressions and simulated TCP console
tests passed in both Compact and Verbose modes against independently installed
library copies. Physical Linux calculator serial, USB gadget and Bluetooth
tests, distribution integration, repeatable target-specific build rules,
clean-machine acceptance and release review remain pending. No official
release is being published.

## Phase 6 — common operator presentation

**One JAC. Two native consoles. Three transports.**

The first Linux Phase 6 update adopts the Android operator presentation:
client title, connection/TX/RX indicators, three navigation icons, a
persistent collapse/expand chevron, and full-height scrolling diagnostics.
Native GTK window controls and the desktop file-save workflow remain.
Manual staging, command injection, screen-paint suites and simulated
errors are excluded from the ordinary Linux executable; developers can
still build the separate test console with `make dev` in `consoles/Linux`.
The installed binary, embedded libraries and wire protocol do not require
developer mode. See [Linux presentation and acceptance](tests/linux-presentation-test.md)
for build and test steps. The new GTK interface remains pending physical
build and acceptance on the operator's development machine.

## Phase 6 Android console milestone — December 17, 2026

<img src="consoles/Android/images/oneplus-calculator-update05.webp" alt="JAC Android development update 05 rendering the native Linux scientific calculator on a OnePlus phone" width="40%" align="right">

JAC now has a native Java Android console using the Android View framework.
The first physical demonstration on a OnePlus 11 (CPH2451, Android 16,
API 36, ARM64) connected over TCP/IP to the existing Linux Calculator
on paul-i5, using Compact JSON, port 50000. Scientific calculation,
hardware information and Easy as π displayed and operated without
calculator-specific Android code or changes to the client protocol.
The calculator executes on the Linux computer; Android supplies the
native user interface.

Development updates 01–06 establish the command-line Android build,
generated protocol dictionary, TCP session, initial screen renderer,
and Linux-style console controls. The phone accepted the initial build
and subsequent updates; the operator approved the appearance of the
latest presentation. The screenshot at right is from update 05, before
the updated navigation order, larger connection LED, and bottom status
line in update 06.

The title bar retains connection, TX and RX indicators. The three
navigation icons are ordered Application, Diagnostics, Connection / Device.
A right-hand chevron toggles the navigation and bottom status/error line
together, as on the updated Linux console. The preference is saved between
launches. No change to the wire protocol is required.

The independent Java suites passed 603 checks: protocol 433, screen
model and allocation 51, TCP/session 119. Android build and deployment
use the command line on Debian 12; Android Studio and an emulator are
not required. The current source builds with the pinned SDK and Gradle
toolchain documented in the [Android console README](consoles/Android/README.md).
The remaining widgets and services and broader device acceptance are still
in development.

Update 07 adds Android operator diagnostics: full optional RX/TX JSON,
persistent logging/ignore-error controls, an independent running error
counter, Clear, Save and Share through the native Android chooser.
Manual protocol staging, injection and development test suites remain
available in a separate, optional Linux developer build. See the [Android diagnostic behavior](consoles/Android/DIAGNOSTICS.md)
for retention, redaction and acceptance tests.
Physical Save and Share tests passed on the OnePlus. The operator also
verified normal disconnect and recovery after screen-off sleep, with the
client restoring its previous application screen. Update 08 removes the
duplicate Diagnostics counters and the two lines beneath Connect, and
adds the original JAC launcher icon as an Android adaptive icon.
Update 09 introduces native Bluetooth Classic SPP using Android pairing
and UUID-based SDP resolution, a Diagnostics Connect/Disconnect shortcut,
and more descriptive transport errors. See [Bluetooth setup and test plan](consoles/Android/BLUETOOTH.md).
On December 19, native Android SPP calculator operation passed on four
physical peers: Raspberry Pi 4, Raspberry Pi Zero W, Intel i5-12600K and
the 16 MHz bare-metal ATmega328P using an HC-06 (Linvor V1.5) UART bridge
at 115200 baud. The same calculator client source and Compact JSON
protocol were used, with only a baud configuration change for the AVR.
The OnePlus repeatedly returned from sleep or app switching with the
Bluetooth application available. Broader disconnect/reconnect, device
coverage remain open. Update 10 adds the third transport, native Android
USB host serial, using a pinned MIT-licensed driver library. The independent
host test suites pass 1049 checks. On December 19 the operator reported
successful USB serial calculator operation on the OnePlus 11 with the
ATmega328P through a USB-to-UART adapter. The initial physical demonstration
completes all three Android transports; detailed detach/reconnect, permission
and additional USB-chipset acceptance remain open. See [USB serial](consoles/Android/USB.md).
This is not a production APK or a release.

<br clear="all">

See the [Phase 6 checkpoint and remaining work](docs/Phase-6.md).

## Downloads

- [Arduino JACClient library ZIP](downloads/JACClient-Arduino.zip) — install using Arduino IDE’s Add .ZIP Library feature.
- [Native AVR JACClient library ZIP](downloads/JACClient-AVR.zip) — standalone C source distribution.
- [Native AVR build and programming instructions](libraries/AVR/README.md).
- [Arduino installation and development instructions](libraries/Arduino/README.md).
- [Native Linux client, serial, Bluetooth RFCOMM, TCP/IP and recovery instructions](libraries/Linux/README.md).

Developers can regenerate the Arduino ZIP with `make -C libraries/Arduino package` and the native AVR ZIP with `make -C libraries/AVR package`. Finished packages are tracked in `downloads/`; temporary build files are ignored and removed by `make clean`. The Linux console still launches as `./jac`.

## Documentation

- [JAC protocol specification](protocol/JAC-Protocol.md)
- [Native Android console build, development and testing](consoles/Android/README.md)
- [Phase 6 checkpoint and remaining work](docs/Phase-6.md)
- [Client applications and communications security](docs/Client-Applications-and-Security.md)

## License

[MIT](LICENSE)

## Portable Linux source distributions

For Linux systems where our Debian binary packages are unsuitable, generate
standalone source archives (no Git checkout required for recipients):

```sh
make -C consoles/Linux dist-source
make -C libraries/Linux dist-source
```

Each component's `.build/packages/` directory receives a versioned `.tar.gz`
and SHA256 checksum. Extract the archive and follow its top-level README.md.
The archives are generated from the current source tree, include the required
shared sources or headers and omit build outputs. These are development
packages; adding the Linux calculator example to the source archives and
Debian development packages remains pending, as does the public release.

## Build all development distributions

On the AMD64 development host, after configuring the native build dependencies,
ARM64 Bookworm sysroot and Pi Zero cross-toolchain described in the component
packaging guides, run:

```sh
make test-embedded
make dist
(cd .build/distributions && sha256sum -c SHA256SUMS)
```

The master build generates five Debian packages, two standalone Linux source
archives and the two existing embedded ZIPs, then collects them with a checksum
manifest in the ignored `.build/distributions/` directory. The ARM64 dependency
analysis requests sudo access to the target sysroot. Individual targets
`dist-linux`, `dist-source` and `dist-embedded` are also available. The embedded
ZIPs continue to be generated in the tracked `downloads/` directory.
This is local development packaging only; it does not create or publish a release.
Linux calculator distribution integration, remaining transport tests and final
acceptance testing remain prerequisites for release review.

Protocol draft 0.18 adds optional text and button foreground/background/border colors and dynamic SETSTYLE updates. Existing requests are unchanged. See the [protocol](protocol/JAC-Protocol.md) and [control style test](tests/linux-test-suites.md); foreground/background rendering, button interaction feedback, visible borders, dynamic border changes and independent border reset were verified on paul-i5. Common, native AVR and Arduino host regression suites passed; target flash/SRAM measurements and broader theme/platform validation remain open.

The Linux console offers 250000, 500000, 1000000 and 2000000 baud for
16 MHz AVR experiments. These divide the nominal 16 MHz AVR UART clock
exactly in double-speed mode. Nano operation was verified at 1,000,000 baud
with Compact JSON and a stock Arduino core; 2,000,000 baud was unsuccessful on
the tested Nano setup but passed on BM328 at 16 MHz with Compact JSON and a
128-byte UART RX ring. Other rates and adapters have not been fully tested.

## Application Log (draft 0.22)

The Linux and Android consoles provide a separate operator-owned text log.
Clients append via `jac_logwrite()` and `jac_send()`. Data is preserved
through screen redraws and reconnects until the operator clears it or the
console process exits. Copy and Save are available on both; Android also
offers Share. The independent communications diagnostics remain available.
See [protocol](protocol/JAC-Protocol.md) and the physical console
[acceptance test](tests/application-log-test.py).

## JAC Event Logger (jlog-avr)

The [jlog-avr event logger](libraries/AVR/examples/jlog-avr/README.md)
is a native ATmega328P application with a DS3232N battery-backed real-time
clock, a four-digit SparkFun SPI display, a pushbutton and a PWM
confirmation LED. It operates independently of JAC, retaining up to 202
timestamped events in EEPROM and reclaiming the oldest noon-to-noon group
when full. The Linux and Android consoles provide wireless clock
synchronization, day/night brightness settings and chronological export
to the Application Log. The operator can export without deleting records
and erase device data only after confirmation. Update 10 was verified on
the physical logger. The example README provides wiring, setup,
operating instructions, display firmware compatibility, build commands
and test history.

## Native STM32 development

The initial [STM32 client preview](libraries/STM32/README.md) targets the
NUCLEO-F303K8 with bare-metal C and the onboard ST-LINK USB virtual serial
port. The first [STM32 calculator](libraries/STM32/examples/jcalc-stm32/README.md)
retains the existing calculator engine and integer spigot benchmark.
Host tests passed, and the native ARM build, ST-LINK programming, USB
serial calculator interface, Info and 50-digit benchmark were physically
demonstrated. The default -Os build remains the working baseline; the
-O3 inspection build reduces the observed 50-digit time to 4.130875 ms.
Broader hardware regression and packaging acceptance remain open.

The NUCLEO-F446RE is also supported by the development source via
`make BOARD=stm32f446re`, with a separate bare-metal platform at
nominal 180 MHz and the same calculator and benchmark. Host tests
pass in both wire modes. Native ARM compilation, ST-LINK programming,
Linux console calculator, Info and 50-digit benchmark were physically
demonstrated. The observed -O3 result was 1.341422 ms, with 61,968
bytes of reported flash (text + data). Full key, reconnect and wireless
regression remain pending.

## Native PIC development

[jpic](examples/jpic/README.md) is the Pico 2 W low-voltage PIC
programmer using native C, GPIO-based ICSP and USB CDC. Updates 01–05
are physically demonstrated on the PIC18F27Q43 (ID 0x7480, revision
0xA043): identification, configuration and DCI inspection, single-page
write/verify/erase and guarded sparse Intel HEX upload. The first
bare-metal PIC application successfully fades an LED using hardware
PWM on RC7 (pin 18). XC8 4.00 with PIC18F-Q DFP 1.31.492 builds it at
-Os for a nominal 64 MHz, using 260 bytes of flash and 12 bytes of RAM.
The programmer shows blue while programming and green on success.
The tested explicit PFM-only erase/reprogramming mode preserves
configuration, EEPROM and User ID. **jpicdude** is the native Linux C
host utility (physically tested); Python probe.py and program.py remain
development tools. PIC16/PIC24 support is now hardware-tested; independent JAC Wi-Fi monitoring remains future work.
Update 10 measured 0.432 s for image-page verification and 10.697 s with
full flash verification on the 260-byte heartbeat image (individual runs).
Update 11 reduces normal erase/programming to a single final image-page
verification, with exhaustive diagnostics retained via --full-verify.
Physical Update 11 acceptance passed: the -O3 PIC calculator was programmed
and verified in 13.853 s (208 image pages; 26,336 words written).

The first [native PIC calculator preview](libraries/PIC/README.md) is
[jcalc-pic](libraries/PIC/examples/jcalc-pic/README.md) for PIC18F27Q43.
The calculator engine and integer spigot passed host tests in both wire
modes. XC8 native builds and the Android console over Bluetooth Classic
SPP were physically demonstrated. The nominal 64 MHz oscillator yields
a 16 MHz instruction clock; XC8 reports 32-bit double precision. The
fastest measured 50-digit result was 237.293 ms (-O3). The remaining
PIC targets and broader hardware regression testing are future work.

### AVR versus PIC18 — linked program size

Both native Compact calculator builds use software single-precision
floating point and -Os. The ATmega328P build (including stack monitoring)
uses 16,256 bytes of flash; the PIC18F27Q43 uses 43,854 bytes, or 2.70
times as much for broadly equivalent functionality. They occupy 49.6%
and 33.5% of their respective flash capacities. The individual
function and library comparison is documented in the
[PIC calculator README](libraries/PIC/examples/jcalc-pic/README.md#avr-versus-pic18--linked-size-audit-december-22-2026).
The difference is toolchain/application dependent, not a universal
flash-capacity conversion factor. Integer benchmark performance remains
the primary metric; memory efficiency is a secondary comparison.

<!-- PIC24 hardware acceptance 2026-12-22 -->
## PIC24FJ64GA002 — physical benchmark, December 22, 2026

The native 16-bit PIC24 calculator is running on the 28-pin DIP device,
programmed by our Pico 2 W jpic and native Linux jpicdude. The Android JAC
console demonstrated the calculator, Info and Easy as π over HC-05
Bluetooth SPP (UART1, 115200 baud). The 50-decimal-place integer spigot
reported **23.662 ms** with the same 382-byte benchmark workspace.
The device runs at nominal 32 MHz oscillator / 16 MHz instruction clock,
with 32-bit software floating point. The build uses XC16 v2.10 free
edition at -O1 with the device-specific linker script. No paid compiler
license was used. This measurement is an individual run, not an average.
The benchmark tests integer arithmetic, not floating-point throughput.

The first successful link reported 47,796 program bytes and 1,088 data
bytes; these are preliminary build figures, not a confirmed final size
for the UART-corrected firmware. The tested programmer staged 254 rows.
At 192 bytes per row this covers 48,768 bytes including any row padding,
not necessarily occupied code bytes.

Physical PIC pin 15 (RB6/RP6) is UART RX from HC-05 TXD and pin 16
(RB7/RP7) is UART TX to HC-05 RXD. The calculator does not use the
separate heartbeat LED. Full calculator key and reconnect regression
on this target has not been reported.

The programmer's measured erase/program/verify time on the calculator
image improved from 38.017 s to 6.667 s (about 5.7 times faster).
See [jpic](examples/jpic/README.md) for the validated programming
sequence and timing details, and [PIC24 build and wiring](libraries/PIC/PIC24-PREVIEW.md)
for the device setup.

<!-- PIC-BENCHMARK-FINAL:BEGIN -->
## Native PIC benchmark results

PIC16F18446, PIC18F27Q43 and PIC24FJ64GA002 are now hardware-tested
using jpic/jpicdude and the Android JAC console. PIC16 runs the standalone
integer benchmark; PIC18 and PIC24 run the full scientific calculator.
See [PIC benchmarks, compiler footprints and programming results](docs/PIC-Benchmarks.md).
The PIC18 table entry is the fastest observed run; its optimizer was not
confirmed in the captured result. All three use the same integer algorithm.
<!-- PIC-BENCHMARK-FINAL:END -->
