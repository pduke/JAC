# JAC 1.0 — Phase 6 development checkpoint

December 19, 2026. Development continues toward the initial production
release of JAC 1.0; no official release has been created.

## Baseline entering Phase 6

- Native GTK4 Linux console, native AVR C, Arduino and Linux C libraries.
- Compact (default) and Verbose JSON, serial, USB CDC, TCP/IP and Linux
  Bluetooth Classic SPP with SDP service discovery.
- Automatic connection/reconnection, diagnostics, persistent preferences,
  and a common scientific calculator and Easy as π benchmark.
- Demonstrations on AVR, Raspberry Pi Zero/2/3/4/5, Intel i7-3770K and
  i5-12600K, Pico 2 W and ESP32. Processor-specific compiler optimization
  substantially improves the observed benchmark times.
- Linux development packaging and Arduino/AVR distributions. Clean-system
  package verification and final release acceptance remain open.

See the [project README](../README.md) for actual observed results,
hardware photographs and links to the calculator and packaging documentation.

## Android progress: updates 01–09

| Update | Result |
| --- | --- |
| 01 | Command-line Java/Android build; debug APK installed on physical phone, native counter smoke test and state retention on rotation |
| 02 | Flat JSON boundary, LF/CRLF byte framing, and generated Compact/Verbose dictionary |
| 03 | Native TCP transport, CONNECT/DATETIME session worker, preferences, automatic reconnection and bounded diagnostic summary |
| 04 | Initial native text/button/layout screen model, styles, titles, GET requests and ACTION replies; Linux calculator demonstration |
| 05 | Compact toolbar, native navigation icons, actual TX/RX activity indicators and page-switching refinements |
| 06 | Linux navigation order, 50% larger connection LED, right-hand chevron, bottom status/error line and persistent collapsed/expanded presentation |
| 07 | Full optional JSON communications log, persistent logging/ignore-error settings, running error counter, Clear, Save and Android Share |
| 08 | Remove duplicate diagnostic counters and informational text below Connect; use original JAC adaptive launcher icon |
| 09 | Initial Android Bluetooth Classic SPP with Android-managed pairing and native UUID/SDP, shared Diagnostics connection shortcut and detailed transport errors; SPP calculator operation passed on four physical peers |

Physical target: OnePlus 11 CPH2451, Android 16/API 36, ARM64; the
development machine is Debian 12, i5-12600K. The existing Linux Calculator
on TCP port 50000 and the Android console communicated with Compact JSON.
The calculator, Info and Easy as π screens were demonstrated. Operator
testing accepted the appearance of update 06. All 603 independent Java
regression checks passed in the host environment (433 protocol,
51 screen model/allocation and 119 TCP/session). Update 07 increases coverage to 688 checks (439 protocol, 51 screen,
198 TCP/session/diagnostics). The tests are not a substitute for physical
Android API, layout or transport acceptance. Physical Save and Share
passed. On this OnePlus phone, screen-off sleep disconnected TCP; automatic
reconnection completed the handshake and restored the client's prior
screen, with the application page automatically selected. With automatic
reconnection disabled, the session stayed disconnected. The operator
accepted the normal recovery flow; no special sleep handling is planned.
Update 08 preserves that code and only changes presentation/resources.
Update 09 introduces the blocking-stream adapter and native Android SPP
transport. All 830 host checks passed (439 protocol, 51 screen, 316
TCP/stream/session and 24 blocking stream). The operator installed the
Android build and verified SPP calculator operation with the Pi 4,
Pi Zero W, i5-12600K and the ATmega328P with an HC-06 (Linvor V1.5,
16 MHz AVR, 115200 baud, Compact JSON). The Pi 4 Bluetooth controller
required a service restart/power-on; the i5 adapter required an off/on
cycle. No client source changes were required. The OnePlus repeatedly
returned to the available Bluetooth application session after sleep
or app switching; this is an observation, not a guaranteed OS behavior.
See the [Bluetooth verification and test plan](../consoles/Android/BLUETOOTH.md)
for the actual scope and remaining acceptance work.

Update 10 adds native USB host serial using usb-serial-for-android 3.12.0
(MIT). Port selection, independent serial parameters, USB permission,
removal detection and the normal session reconnect policy are implemented.
All 1049 independent Java host checks pass (439 protocol, 51 screen, 321
TCP/stream/session, 24 blocking stream and 214 USB settings/selection).
The operator reported successful initial USB calculator operation on the
OnePlus 11 with the ATmega328P via a USB-to-UART adapter on December 19.
All three Android transports have now passed initial physical operation;
broader USB permission, reconnect and chipset tests remain open. See the
[USB serial setup and test plan](../consoles/Android/USB.md).

Current setup, build procedure and supported request list are maintained in
the [Android console README](../consoles/Android/README.md) and
[GUI notes](../consoles/Android/GUI.md). No Android-specific changes have
been made in the Linux calculator, common client libraries or wire protocol.

## Shared operator presentation — Linux update 01

After the Android transport milestone, the Linux GTK4 console adopts the
Android operator interface. The normal build has a permanent titlebar
chevron, a remembered compact-toolbar setting, connection/TX/RX LEDs with
the same colors and relative sizes, and a long, wrapped scrolling log.
The logging and Ignore errors preferences, independent error count, Save,
Clear and connection shortcut are retained. Full entries use millisecond
timestamps and a bounded 1000-entry/1 Mi-character retention budget;
old entries are removed whole. GTK native file saving substitutes for
Android sharing. Normal window-manager buttons remain available.

The original manual REQ history, screen painting and simulated events
remain in an optional `make dev` executable under `.build/dev/jac`, with
a separate application ID and preferences. Normal packages build only
the operator executable. The session engine and client protocol are
unchanged. Pure C log retention and existing serial, TCP and Bluetooth
socket regression tests passed; the actual GTK build, interaction tests
and refreshed distribution builds remain pending on the i5.

## Linux legacy Bluetooth pairing — update 02

On December 19, the i5 could communicate with the Pi Zero and the Android
phone could communicate with the AVR + HC-06, but Linux graphical pairing
with the AVR did not complete. BlueZ reported LegacyPairing: yes and
Paired: no for JAC-BM328. With the terminal KeyboardOnly agent and PIN 1234,
pairing succeeded and the operator reported normal calculator operation
from Linux JAC. The console transport did not require changes.

Update 02 adds a masked manual PIN field for RequestPinCode, preserving
modern confirmation and explicit authorization. The actual BlueZ method
determines the prompt, including numeric passkey entry if requested. The
existing agent capability is retained for modern devices; legacy
discovery results select KeyboardOnly. No PIN is stored or attempted
automatically. Documentation recommends trying 1234 first and 0000
second for factory-default serial modules. The 31 pure C pairing checks,
Agent1 signature check, log retention and existing serial/TCP/RFCOMM
socket tests passed. The operator subsequently verified native graphical
PIN pairing of JAC-BM328 on the i5 and reported very fast reconnection.

See [Linux legacy PIN pairing](../tests/linux-bluetooth-discovery-test.md#legacy-pin-pairing--phase-6-linux-update-02).

## Linux paired-device connection guard — update 03

The operator requested visible PIN/passkey entry and preventing connection
attempts before pairing. Both Connection/Device and Diagnostics Connect
buttons now use the selected address's actual BlueZ Paired property, on
the same first powered adapter used by Scan. An asynchronous ObjectManager
client follows BlueZ changes; no new runtime dependencies or changes to
SPP, the JAC protocol, client libraries, TCP or serial. Previously paired
saved devices remain eligible at startup without a scan. An unpaired
device cancels a pending automatic attempt; an active connection can
still be disconnected. The PIN/passkey is visible while typing, then
cleared as before and never saved or logged. Factory PIN guidance remains
1234 first, 0000 second.

The 41 pure C pairing checks and existing log and socket tests passed.
GTK compilation and physical verification of the update 03 behavior
are pending on the i5.

## Application naming

The JAC Scientific Calculator (jcalc) and JAC Library Smoke Test (jsmoke)
use platform-specific identifiers: jcalc-avr, jcalc-arduino, jcalc-linux,
jsmoke-avr, jsmoke-arduino and jsmoke-linux. Build targets, filenames,
Arduino sketches, and packaging follow these identifiers; the application
logic, protocol, screens, and benchmark results are unchanged.
New applications follow the same pattern (for example jlog-avr, formerly jclock-avr).

## Before JAC 1.0

1. Complete Android protocol and widget/service compatibility; integrate
   edit-field redaction and verify the operator diagnostics/export functions.
   Manual command staging, injection and development test suites remain
   in the optional Linux developer executable, separate from the operator UI. Continue physical acceptance and minor
   presentation refinements. Complete broader regression of native Bluetooth Classic SPP with the
   standard SPP UUID and SDP discovery (no hardcoded RFCOMM channel), and
   verify the new USB serial transport with device permission, attach/detach
   and reconnect handling on physical adapters and native CDC devices.
2. Add the ordered STM32F303K8 and STM32F446RE boards and native clients;
   exercise the same calculator and integer benchmark for meaningful comparisons.
3. Develop a simple low-voltage Pico 2 W PIC programmer when the chips
   arrive. Keep USB CDC programming commands/HEX transfers independent
   of Wi-Fi TCP/IP JAC monitoring. Preserve low-voltage programming
   configuration; validate electrical requirements for each target before
   building or connecting hardware.
4. Implement native PIC clients and benchmark PIC16F18446, PIC18F27Q43
   and PIC24FJ64GA002 (two of each ordered). No heap allocation in embedded
   client libraries.
5. Add practical demonstration applications, such as environmental
   monitoring and wireless clock configuration.
6. Enhance the existing AVR ISP programmer with JAC monitoring and
   protected fuse editing; reject changes that disable normal programming
   access.
7. Review all documentation, regressions, transport tests, packages and
   clean-machine acceptance; prepare and publish JAC 1.0 only when ready.

The general-purpose high-voltage AVR/PIC programmer and high-voltage
recovery are later projects, not prerequisites for the first PIC targets.
Pico/ESP32 wireless demonstrations, MMBasic/PicoMite, additional themes
and operating-system consoles also remain post-release candidates.
A potential book, *JAC — Beyond the Serial Terminal*, is a future project.

## Development practice

Preserve working source and protocol compatibility, keep tests and
documentation synchronized, use incremental repository-relative updates,
and make and verify one change at a time. Keep hardware screenshots and
photos authentic and benchmark results identified as individual observed
runs, not statistically controlled averages. Stage the complete repository
with `git add --all` from its root before committing; do not selectively
stage files. Root update ZIPs and generated build directories remain ignored.

## Application Log — December 21, 2026

Draft 0.22 introduces the operator-owned log on Linux and Android.
Shared C/Arduino API, compact dictionary, host tests and embedded packages
are updated. Native UI build and physical transport/export acceptance remain
open at implementation; the operator subsequently verified both consoles,
including the Android Application Log icon. Update 09 renames jclock-avr to
jlog-avr, adds temporary Auto/Day/Night brightness modes and chronological
LOGWRITE export with separately confirmed EEPROM clearing. The EEPROM layout
and oldest-night retention rule are unchanged. Both host wire-mode tests pass;
native AVR compilation and physical testing subsequently passed. Update 10
removes the separate manual display brightness control and previews both
scheduled levels live with the verified volatile-brightness S7S patch.
A source option retains non-live control for stock S7S firmware. Host tests
pass in both JSON modes and stock-display mode. Native compile and physical
Update 10 operation were subsequently verified. A 10 kΩ CSN pull-up resolved
shared-SPI interference during ISP. Update 11 clarifies the stored-record
caption and adds quick-start documentation; host tests pass. Native build
and operator acceptance of the caption remain open. Bluetooth AT naming
is a separate follow-up requiring module-specific disconnected command-mode verification.

## Initial STM32F303K8 — December 21, 2026

The NUCLEO-F303K8 arrived; Debian 12 recognizes the ST-LINK/V2.1 and
virtual serial port. GCC ARM 12.2.1 and stlink-tools were installed.
Non-root access was verified after adding a per-device udev rule.
The probe reported chip ID 0x438, 64 KiB flash (2 KiB pages), and 12 KiB
main SRAM (4 KiB additional CCM documented separately). Update 01 adds
the bare-metal STM32 calculator preview at nominal 64 MHz using HSI/PLL;
USART2 over ST-LINK, TIM2 for benchmark timing, fixed-memory JAC core.
Both host wire-mode tests passed, followed by native ARM compilation,
ST-LINK programming, physical Linux console USB serial operation,
calculator, Info and Easy as π demonstrations. At 64 MHz, the 50-digit
integer benchmark recorded 5.150468 ms (-Os) and 4.130875 ms (-O3);
reported text + data sizes were 57,384 and 61,728 bytes. A separate
-Os + LTO build used 57,224 bytes, with no physical timing recorded.
The default -Os firmware is unchanged. Documentation records the
improved -O3 benchmark and reproducible build flags. Further transport
and hardware regression, as well as packaging acceptance, remain open.

## STM32F446RE — December 21, 2026

Update 03 adds the F446RE target at nominal 180 MHz HSI/PLL, with
separate register-level startup configuration for RCC/PWR, GPIO,
USART2 and TIM2, 512 KiB flash and 128 KiB main SRAM linker map.
The F303K8 remains the default and its platform source is unchanged.
The calculator engine and integer spigot remain identical. The common
calculator now uses the target timer frequency for elapsed time.
Host tests passed for both boards and both JSON modes. The F446RE
platform passed C syntax checking, followed by native ARM compilation,
ST-LINK programming and physical Linux console operation. Calculator,
Info and the 50-digit benchmark were demonstrated. At nominal 180 MHz
(-O3) the observed result was 1.341422 ms; arm-none-eabi-size reported
61,496 bytes text, 472 data and 3,632 BSS including the reserved heap.
The reported flash total is 61,968 bytes. The observed benchmark was
3.08 times as fast as the F303K8 -O3 result. Full key, reconnect and
wireless regression and distribution acceptance remain open.

## PIC18F27Q43 and jpic — December 21, 2026

The Pico 2 W and PIC18F27Q43 breadboard begin the PIC programming
and benchmarking work. jpic Update 01 is a native C USB CDC
development probe, with GPIO-based low-voltage ICSP, repeatable
device/revision ID reads, and common-anode RGB LED test. No erase or
write operations are present. The Pico SDK supplies USB/startup;
no Arduino or IDE is used. The host mock protocol checks passed.
The native UF2 build, USB CDC, RGB LED and two identical 0x7480 ID
reads with revision 0xA043 (B3) succeeded on physical hardware after
correcting the ICSP wiring. GP27 is blue, GP26 red, GP22 green.
Update 02 extends the read-only probe to repeated configuration, DCI
and flash sample inspection; tests pass on the host. Physical Update 02
acceptance is recorded below. The initial PIC application will use
hardware PWM via PPS on RC7/pin 18. Programming and Wi-Fi JAC
monitoring are deferred until inspection is accepted.

Update 02 physical inspection succeeded, confirming all configuration
bytes FF, LVP ON, CP OFF, PPS1WAY ON, exact DCI values and blank flash
samples. Update 03 adds a guarded, explicitly requested test that
programs one word in the verified-blank final PFM page, checks the
entire page, erases it and verifies restoration to blank. The original
read-only commands are retained and no configuration writes are
implemented. Expanded host tests passed; physical acceptance is recorded below.

Update 03 passed the physical flash self-test (write, verify, erase and
verify) with the green indicator. XC8 4.00 is installed. Update 04
introduces the PIC18F27Q43 RC7 hardware PWM heartbeat build, without
changing the programmer firmware; review the XC8 HEX/configuration
output before adding guarded image programming.

The PIC18F-Q device family pack 1.31.492 is required by XC8 4.00.
The i5 compiled the heartbeat at -Os (260 bytes program, 12 bytes data).
Update 05 adds the guarded sparse HEX loader: no erase, no arbitrary
configuration writes, and no EEPROM changes. All four host regression
tests passed, and the actual i5 HEX was validated. Physical Update 05
upload succeeded: blue programmer LED while programming, green on
completion, and the PIC LED breathing under hardware PWM. This closes
the first native PIC application milestone.

The agreed project naming is jpic (Pico programmer firmware/hardware)
and jpicdude (planned native C host command-line programming utility,
analogous to avrdude). The working Python utilities probe.py and
program.py are retained as development and test tools. JAC will later
monitor the programmer over an independent Wi-Fi connection, while
USB CDC carries programming commands and HEX transfers. Next: normal
erase/reprogramming, protected configuration handling, native host
utility, PIC16 and PIC24 support, and the three PIC calculator benchmarks.
No existing implementation is renamed or changed in this checkpoint.

December 22: the programmed PIC heartbeat resumed after overnight
power cycling. Update 07 adds a nonblocking green idle heartbeat to
the Pico programmer, solid blue while busy, solid green for two
seconds after success and latched red on error. Hardware PWM is
used on GP22. All five host regression tests passed; native build
and LED behavior passed physical verification. ICSP and PIC application
code are unchanged.

Update 08 adds explicit PFM-only bulk erase/reprogramming for the
already configured PIC18F27Q43. The complete input is staged and
validated first; target ID, geometry and protected configuration are
checked before erase. All 128 KiB are blank-checked, programmed and
fully verified including unused pages; EEPROM, User ID and
configuration are preserved. The original non-erasing upload is
unchanged. Expanded host tests passed, including erase framing,
sequential reads and failure handling. Physical erase-and-reprogramming passed; the blue LED remained lit during
verification and the PIC heartbeat resumed.

Update 09 introduces jpicdude 0.1, the native C Linux host utility
built with standard POSIX serial I/O. It validates the same restricted
HEX profile as the Python loader and supports identification,
inspection, LED test, factory-only self-test, guarded upload and
explicit PFM-only erase/replacement. Python is retained as a
development/test tool but not required for jpicdude at runtime.
All six host regression suites passed, including pseudo-terminal
serial protocol tests. Physical native host operation passed for both programming modes.
No Pico/PIC firmware changes are required.

Update 10 reduces ICSP bit/turnaround delays to 1/3 us (previously
5/10 us), preserving all NVM and entry timing. Bulk PFM erase is still
complete; normal replacement verifies the image pages blank and
programmed, while --full-verify retains both full flash sweeps.
The native utility and Python tool expose these options. All six
host regression suites passed. Physical tests measured 0.432 s for
normal replacement (three image pages) and 10.697 s with full flash
verification, using the same 260-byte heartbeat image. Both verified
the image and retained configuration. These are individual observed
wall-clock runs, not controlled averages. PIO remains a future option.

PIC Update 01 adds the native PIC18F27Q43 calculator/client preview
under libraries/PIC, using the common JAC core, UART1 via PPS (RC4
TX, RC5 RX), existing RC7 PWM heartbeat and nominal 1 MHz Timer0.
The calculator and unchanged pi spigot passed engine and Compact/
Verbose host integration tests. Native XC8 compilation and physical
Bluetooth, timer and calculator verification remain pending. The
working jpic programmer and existing packages are unchanged.

PIC Update 02 reverses UART1 PPS to RC4 (pin 15) RX and RC5
(pin 16) TX for direct HC-05 placement. TX idle latch, RX pull-up
and GPIO directions follow the new mapping. The programmer and
heartbeat remain unchanged. Native hardware acceptance is pending.

PIC Update 03 removes the calculator heartbeat, including its
Timer2/CCP1 setup and foreground service. UART mapping is unchanged
from Update 02; Timer0 is retained for benchmark timing. The separate
heartbeat demonstration and jpic status LED are unchanged. Host
engine and both wire-mode integration tests pass; physical build
and operation remain pending.

PIC Update 04 adds jbtconfig-pic, a standalone Bluetooth provisioning
utility with guarded HC-06 Linvor/HC-05 detection, UART scan, name and
baud setup, acknowledgement/read-back checks and temporary RC7 status
LED. Pin and programmer configuration remain unchanged. Host simulated
module and existing calculator regressions pass; XC8 build and physical
acceptance are pending.

Physical jbtconfig-pic acceptance: XC8 compiled the utility and
jpicdude programmed/verified 20 flash pages (2139 words) in an
observed 2.009 s. A full power cycle restored the LED because PPS
selections survive ordinary MCLR resets. The success LED was observed;
Bluetooth name discovery and calculator connection subsequently passed.

PIC Update 05 renames the XC8 compiler macro BAUD to JAC_PIC_BAUD
to avoid a device-header bitfield collision. The make BAUD option,
UART value and protocol remain unchanged. Host regressions pass;
a native calculator rebuild is required.

PIC Update 06 moves the calculator pi workspace (382 bytes) from
automatic to static storage after XC8 rejected the automatic array
(error 1360). Benchmark source and timing are unchanged; the buffer is
now permanently reserved. All four host regression suites pass.
Native compilation and physical Bluetooth calculator operation subsequently passed.


jpic Update 11 removes the preliminary image-page blank scan and
individual word read-back from normal --erase. PFM-only bulk erase
and required timing are retained, followed by programming and one
final verification of image pages (including erased gaps within those
pages). Unstaged pages are not verified. --full-verify retains
exhaustive diagnostics. Guarded non-erasing mode and configuration,
EEPROM and User ID protections are unchanged. Host regression tests
pass, including exact read counts and simulated failure paths.
Native Pico build and physical fast-mode acceptance passed.

### PIC18 calculator and programmer acceptance — December 22, 2026

XC8 4.00 compiled jcalc-pic for the PIC18F27Q43. The Android JAC
console displayed the calculator, hardware Info and timed 50-digit
integer spigot results over Bluetooth Classic SPP at 115200 baud.
The initial Bluetooth socket failure cleared on restarting the
console; its root cause was not established.

| Optimization | 50-digit time (ms) |
| --- | ---: |
| -Os | 245.371 |
| -O2 | 245.692 |
| -O3 | 237.293 |

The benchmark source was unchanged. Record -O3 (237293 us) in the
main comparison table. The nominal 64 MHz oscillator corresponds
to a 16 MHz instruction clock. XC8 double is 32-bit in this build.
The larger memories and PPS offer useful flexibility but did not
yield faster integer-spigot computation than the recorded 16 MHz AVR.

With jpic Update 11, the -O3 calculator upload took 13.853 s,
programmed 26336 words across 208 staged pages, and passed final
image-page verification and configuration checks. The unused pages
were not verified. Full diagnostic verification remains available.
The byte count written is not a linker memory-usage measurement.

The first PIC platform is operational. The next PIC targets remain
to be supported and benchmarked. PIO acceleration and additional
hardware regression tests are future work.


### AVR and PIC18 flash-size investigation — December 22, 2026

The -Os Compact ATmega328P calculator with stack monitoring reports
16256 bytes of program flash. The equivalent-functionality PIC18F27Q43
calculator reports 43854 bytes, independently confirmed from its ELF
flash sections: 2.70 times larger. Both use software FP32. Selected
symbol sizes include pow/powf (160/5422 bytes), strtod/strtof
(668/1776), calc_key (1268/2266), and paint (1504/932). These are
individual symbol extents, not full library dependency costs.
Shared helpers, inlining and port-specific differences limit the
comparison. See the PIC calculator README for the complete measurement
table and reproduction commands. No software changes are made.
Memory efficiency is a secondary benchmark; the common integer pi
calculation remains the primary performance comparison. Optional FP32
STM32 builds are a future experiment, retaining FP64 baselines.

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
See [jpic](../examples/jpic/README.md) for the validated programming
sequence and timing details, and [PIC24 build and wiring](../libraries/PIC/PIC24-PREVIEW.md)
for the device setup.

## PIC24 physical acceptance and programming performance — December 22, 2026

Device identification and inspection succeeded on the PIC24FJ64GA002
(ID 0x0447, revision 0x3046). The separate bare-metal heartbeat ran,
and the calculator was subsequently programmed, verified and operated
via Android JAC over Bluetooth. The latest tested settings are
CW1=0x3F7F and CW2=0x79FF.

Normal PIC24 `--erase` uses a single user-flash bulk erase (TBLPAG=0),
preserving the separate factory calibration space. It confirms ID once,
polls NVM completion with bounded timeouts, re-enters ICSP to reload
protection state, writes the staged rows and reads each back once, and
verifies the approved configuration once. There is no full-device blank
scan or second verification pass. Unstaged program rows are erased but
not read back. Guarded no-erase mode still preflights occupied rows;
read-only inspection and factory-only selftest remain separate diagnostics.
The earlier pending hardware-validation notes describe development history.

Measured full calculator uploads, 254 rows (individual runs):

| ICSP setting / workflow | Total (s) | Erase (ms) | Row NVM waits (ms) | Row verify (ms) |
| --- | ---: | ---: | ---: | ---: |
| Original, 2 us half-period | 38.017 | — | — | — |
| Single pass, 250 ns minimum half-period | 8.636 | 214.222 | 456.222 | 3760.754 |
| Single pass, 125 ns minimum half-period | 6.667 | 213.728 | 476.248 | 2659.961 |

The row NVM timing excludes latch loading. The reduction in elapsed
upload time is 82.5%. The tested 125 ns setting is now the fresh-build
CMake default: nominal 4 MHz bit-clock ceiling before software overhead,
not a measured physical clock. Existing build caches retain their values;
use `-DJPIC_PIC24_HALF_NS=125` explicitly when configuring such a build.
Fallbacks are 250 or 2000 ns if signal quality requires them. No PIO
implementation was needed for this improvement.

Optional progress LED: Pico GP17 (physical pin 22), 330 ohms in series
to anode and cathode to GND (physical pin 23). It toggles once at the
first staged row of each PIC24 erase page, with no artificial delay.
A page is eight 192-byte rows (1536 bytes); a complete on/off cycle is
two pages (3072 bytes for consecutive full pages). The observed upload
showed approximately 16 flashes. RGB blue indicates busy, green success
or pulsing idle, and red error. The existing PIC18 path is unchanged.

<!-- PIC-BENCHMARK-FINAL:BEGIN -->
## Native PIC benchmark milestone — December 23, 2026

All three PIC targets have completed physical low-voltage programming
and the 50-place integer spigot benchmark. The PIC16 standalone image
programmed in 1.628 s (131 rows, 4,176 nonblank words), with successful
flash/configuration verification, and calculated in 741.124 ms at 32 MHz.
The full PIC18 calculator achieved 237.293 ms at 64 MHz; the full PIC24
calculator achieved 23.662 ms at 32 MHz. No paid compiler or commercial
programmer was required. Details, build notes, size comparisons and
measurement limitations: [PIC benchmark results](PIC-Benchmarks.md).
Benchmark milestone complete; packaging remains separate.
<!-- PIC-BENCHMARK-FINAL:END -->
