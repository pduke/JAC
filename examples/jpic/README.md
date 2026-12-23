# jpic — Pico 2 W PIC programmer, Updates 01–11

Native C low-voltage ICSP programmer for PIC18F27Q43. Uses the Raspberry Pi
Pico SDK for bare-metal startup, GPIO, timing and USB CDC (not Arduino).
The ICSP implementation is local C code. Updates 01–02 were read-only;
03 adds a guarded flash write/erase test, and 05 adds the first restricted
HEX upload with two permitted configuration byte changes. All five
updates have been physically demonstrated. Update 08 adds explicit PFM-only erase/reprogramming; general
configuration editing and Wi-Fi/JAC monitoring are not yet implemented.

## Wiring (USB disconnected)

Both devices share the Pico regulated 3.3 V supply and ground.

| Pico 2 W | Pico physical pin | PIC18F27Q43 28-pin SPDIP |
| --- | ---: | --- |
| 3V3 OUT | 36 | VDD pin 20 |
| GND | 38 or other GND | VSS pins 8 and 19 |
| GP18 | 24 | ICSPCLK / RB6 pin 27 |
| GP19 | 25 | ICSPDAT / RB7 pin 28, through 330 ohms |
| GP20 | 26 | MCLR pin 1 |
| GP27 | 32 | RGB LED cathode via 330 ohms |
| GP26 | 31 | RGB LED cathode via 330 ohms |
| GP22 | 29 | RGB LED cathode via 330 ohms |

Place a 10k pull-up from MCLR to the 3.3 V rail, and 100 nF ceramic
decoupling across pins 19/20 next to the PIC. The RGB LED common anode
connects to 3.3 V, not a GPIO. The verified colors are GP27 blue, GP26 red and GP22 green. Verify
the actual rows and 3.3 V supply before running firmware. Do not apply
5 V or high programming voltage to the Pico pins.

ICSPCLK and ICSPDAT remain inputs while idle; MCLR is open-drain
(asserted low, released to the pull-up). The PIC is reset for each
probe; no NVM is modified by ordinary inspection. A factory device with LVP enabled should
respond with device ID 0x7480. Revision varies by silicon.

## First-time toolchain setup on Debian

```sh
cd ~ &&
sudo apt update &&
sudo apt install -y cmake build-essential gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib python3-serial pkg-config libusb-1.0-0-dev &&
mkdir -p ~/pico &&
cd ~/pico &&
if [ -d pico-sdk/.git ]; then
    git -C pico-sdk submodule update --init --recursive
else
    git clone --branch 2.2.0 --recurse-submodules https://github.com/raspberrypi/pico-sdk.git
fi
```

Existing Pico SDK checkout may be used if it supports pico2_w; use the
environment-specific path if installed elsewhere. Pico SDK 2.2.0 is
the planned reference version. Its build may fetch picotool.

## Test and build

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
make test &&
cmake -S . -B .build/pico2_w -DPICO_BOARD=pico2_w -DPICO_SDK_PATH="$HOME/pico/pico-sdk" &&
cmake --build .build/pico2_w -j4 &&
arm-none-eabi-size .build/pico2_w/jpic.elf
```

## Flash and probe

Hold BOOTSEL while connecting Pico via USB. Confirm the RP2350 volume
appears (use lsblk -o NAME,LABEL,MOUNTPOINTS if it is not automounted).
Then copy the UF2:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
mountpoint=$(findmnt -rn -S LABEL=RP2350 -o TARGET) &&
test -n "$mountpoint" &&
cp .build/pico2_w/jpic.uf2 "$mountpoint/" &&
sync
```

After the Pico restarts, verify /dev/ttyACM0 (or the device shown by
ls -l /dev/ttyACM*). Close other serial programs, then:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
python3 probe.py /dev/ttyACM0 --led &&
python3 probe.py /dev/ttyACM0
```

LED test lights GP27, GP26, GP22, then all three, in that order, one
second each. Report actual colors. The probe reads device and revision
twice; success requires both device IDs 0x7480 and consistent nonblank
revision. A mismatch, all-zero/all-one response or timeout requires
checking power, wiring and LVP before continuing.

## Verification

Host mock tests passed: exact MSB-first key and command stream, 24-bit
address/data framing, repeated ID/revision reads, data direction and
release of all target pins. The first build has only Load PC Address
and Read Data from NVM commands. Update 01 was subsequently built and run on the i5 and physical Pico 2 W.
The operator confirmed blue/red/green/all, no idle glow, and two identical
PIC18F27Q43 identification responses (0x7480, revision 0xA043/B3).

References:
- Microchip DS40002079E PIC18-Q43 programming specification:
  https://ww1.microchip.com/downloads/en/DeviceDoc/PIC18-Q43-Family-Programming-Specification-40002079.pdf
- Pico 2 W pinout:
  https://pip-assets.raspberrypi.com/categories/1088-raspberry-pi-pico-2-w/documents/RP-008305-DS-1-pico-2-w-pinout.pdf

## Update 02 — read-only inspection

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
make test &&
cmake --build .build/pico2_w -j4 &&
arm-none-eabi-size .build/pico2_w/jpic.elf
```

After the usual BOOTSEL UF2 installation, run:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
python3 probe.py /dev/ttyACM0 --inspect
```

The inspection reads and compares two snapshots of the ID and revision,
all ten configuration bytes, five Device Configuration Information (DCI)
words, first sixteen program words and final program word. No programming
or erase commands are implemented. The expected DCI values are 128 words
per erase page, 0 write latches per row, 512 user-erasable pages, 1024
EEPROM bytes and 28 pins (DS40002079E table 2-1). Configuration bits
LVP, CP and PPS1WAY are reported independently; CP enabled can cause
flash reads to appear zero. Flash samples are not a whole-chip blank
check. Unknown device IDs stop further reading. Blue indicates inspection
in progress, red mismatch/error and green successful repeat and geometry
checks. Original id and led commands still work.

The expanded host mock tests check the exact transmitted commands and
addresses, byte versus word read framing, correct target recognition,
repeat comparison and mismatch detection. Native build and physical inspection subsequently passed: all ten
configuration bytes read FF, LVP ON/CP OFF/PPS1WAY ON, all five DCI
values matched, sampled flash words all FFFF, and green LED confirmed
matching repeats.

The first planned PIC application uses RC7 (physical pin 18), an active-high
LED through a 330 ohm resistor to ground, driven by hardware PWM using PPS.
The first native heartbeat is introduced in Update 04 and physically
demonstrated with Update 05.

## Update 03 — explicit single-page programming test

This is the first intentionally destructive command. It requires the
PIC18F27Q43 ID, factory configuration bytes (all FF), expected DCI geometry
and a completely blank last flash page, checked twice. The target is held
in the same LVP session throughout. It programs 0xA55A at byte address
0x01FFFE, verifies all 128 words in the page (the remaining words must
still be FFFF), erases the page at 0x01FF00, verifies all 128 words erased
and rechecks device/configuration/geometry. Only that last page is written
or erased; EEPROM, configuration and other pages are untouched. If any
preconditions fail, no write is sent; if write verification fails, erase
is not attempted. Power loss or a failed operation can leave the test word
programmed; do not blindly retry. The DS40002079E programming delays are
conservatively 200 us for PFM programming and 20 ms for page erase.

Build and flash as above, then explicitly invoke:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
python3 probe.py /dev/ttyACM0 --selftest
```

Green means success; red means a failed guard or verification. The
existing ID, LED and inspection commands retain their behavior. Host
mock tests pass for exact write/erase framing, timing minima, target
and factory configuration guards, refusal to erase nonblank memory,
and write/erase failure handling. Physical Update 03 acceptance passed
with a blue busy indicator followed by green.

## Update 04 — first native PIC application (compile only)

Update 03 passed on the physical Pico and PIC: blue during programming,
then green when the word write, verification, page erase and final
verification completed successfully.

XC8 4.00 is installed on the Debian i5. Build the first bare-metal
PIC18F27Q43 target separately from the Pico programmer:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
make heartbeat
```

The source uses CCP1 and Timer2 for hardware PWM on RC7 (physical pin
18), approximately 3.906 kHz carrier, 10-bit duty and a roughly 1.6 s
fade cycle. The LED is active-high via 330 ohms to ground. The oscillator
is configured for internal 64 MHz. LVP remains enabled and code
protection disabled. The first build deliberately prints the generated
Intel HEX to review exact configuration bytes, including defaults
emitted by XC8, before implementing their guarded ICSP programming.
This update does not change the working Pico firmware or write anything
to the PIC. Native XC8 compilation succeeded with the DFP option
documented below.

## Update 05 — first guarded image upload

XC8 4.00 requires a separate device family pack. Install the exact
PIC18-Q pack on Debian (no IDE):

```sh
cd /tmp &&
wget -O Microchip.PIC18F-Q_DFP.1.31.492.atpack https://packs.download.microchip.com/Microchip.PIC18F-Q_DFP.1.31.492.atpack &&
sudo mkdir -p /opt/microchip/packs/PIC18F-Q_DFP/1.31.492 &&
sudo unzip -o -DD Microchip.PIC18F-Q_DFP.1.31.492.atpack -d /opt/microchip/packs/PIC18F-Q_DFP/1.31.492
```

The Makefile now supplies -mdfp automatically (override DFP or XC8 if
needed). The physical i5 compiled heartbeat with -Os: 260 bytes of
flash and 12 bytes of RAM. Its HEX has three sparse pages at 0x000000,
0x002600 and 0x01FF00, and reports configuration bytes at 0x300000,
0x300001, 0x300003, 0x300004 and 0x300009. Only CONFIG1 (8C: internal
64 MHz clock, external disabled) and CONFIG5 (9F: watchdog disabled)
differ from FF. LVP and code protection remain unchanged.

Build heartbeat and the Pico firmware:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
make test &&
make heartbeat &&
cmake --build .build/pico2_w -j4 &&
arm-none-eabi-size .build/pico2_w/jpic.elf
```

Install the updated Pico UF2 using BOOTSEL as above. Then explicitly
program the PIC (this command writes flash and two configuration bytes):

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
python3 program.py /dev/ttyACM0 .build/pic18f27q43/heartbeat.hex
```

The host checks all Intel HEX record lengths, checksums, EOF, addresses,
overlaps and the exact supported configuration values. It uploads
complete sparse pages to fixed-size Pico RAM; only the commit command
accesses the target. Firmware checks identity, DCI and compatible
configuration twice, then preflights every touched page before any
write. Only blank or already identical words are accepted. It writes
and verifies each nonblank program word, verifies every word in each
touched page, then writes only CONFIG1 and CONFIG5 if needed and verifies
all ten configuration bytes. Other pages, EEPROM and ID locations
are untouched. No erase operation is used, and no general configuration
editor exists. Repeating the identical image is permitted, but a
different image with conflicting words is refused. Do not run the
old factory-only flash self-test on the configured PIC. If the loader
reports an error, stop and inspect before continuing. If power is lost
mid-write, the incomplete flash may remain and the PIC may not boot;
the LVP and protection settings are never changed.

The host regression suite covers sparse HEX and configuration
validation, preflight conflicts, replay and write/readback framing.
The actual heartbeat HEX supplied by the i5 was also parsed successfully.
Native Pico compilation and physical image acceptance passed on the i5
and breadboard: blue during programming, green on successful verification,
and the PIC LED smoothly fading in and out.

## Host utility — jpicdude

The native C host command-line utility **jpicdude**, analogous to
avrdude, is introduced in Update 09. The current working host scripts
remain probe.py (identification, inspection and self-test) and program.py
(guarded image upload). They will remain useful for regression testing.
The Pico firmware remains jpic. The independent JAC Wi-Fi status interface
is planned but not yet implemented. The next programmer milestone is
explicit erase/reprogramming with protected configuration handling; the
current heartbeat loader does not overwrite conflicting flash words.

## Update 07 — programmer status heartbeat

The PIC heartbeat survived power cycling independently of jpic. The
programmer now starts a gentle green breathing indicator immediately
at startup. GP22 uses hardware PWM with an active-low output (common
anode RGB LED); GP27 blue and GP26 red remain ordinary GPIO.

| Indicator | Status |
| --- | --- |
| Green, breathing (2 s cycle, approximately 1–25% duty) | Firmware running/idle |
| Blue, solid | Reading, staging, programming or verification |
| Green, solid for 2 s | Success, then back to idle |
| Red, solid | Failure, latched until another operation |

The manual LED test retains its color sequence and returns to idle.
A staged transfer remains busy until committed, replaced or rejected.
Timing uses the monotonic Pico clock, serviced from the USB command
loop without adding LED delays; PWM generates the carrier independently.
An idle heartbeat indicates programmer firmware is running, not that a
target is connected. No changes to ICSP, HEX upload or PIC application
code. Existing host regressions and new status timing tests passed;
native build and physical indicator verification passed.

## Update 08 — explicit erase and replace

Update 07 was physically verified. The original non-erasing image
loader remains unchanged by default. To replace an existing application
on the already configured PIC18F27Q43, explicitly request:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
python3 program.py /dev/ttyACM0 .build/pic18f27q43/heartbeat.hex --erase
```

This deliberately erases **all program flash** (not merely the pages in
the new HEX). The host validates and stages the complete HEX first.
The Pico checks the PIC18F27Q43 identity, geometry and exact existing
heartbeat configuration twice before erase. It issues DS40002079E
section 3.1.3.5 bulk erase command 0x18 with only flash selector bit 1
set (on-wire 24-bit payload 0x04); 20 ms wait exceeds the specified
11 ms maximum. Keep the existing stable 3.3 V supply; bulk erase
requires VDD at or above VBORMAX. EEPROM, User ID and configuration
are not selected, written or erased by this mode. No arbitrary erase
mask is exposed to the host.

The entire 128 KiB is blank-checked using sequential FE reads before
any write; old configuration is checked again. Each new nonblank word
is programmed and verified, then all 65,536 program words (including
unused pages) are verified against the staged image and erased gaps.
Configuration is rechecked. Errors stop the operation, and a failed
or interrupted replacement can leave the target without a runnable
application. Do not blindly retry. The initial blank-device upload
without --erase remains available and still guards its two allowed
configuration writes.

Blue remains on during the operation; allow roughly a minute or more
for the two full read sweeps at conservative ICSP timing. Green
indicates successful verification and the PIC resumes its heartbeat.
The host timeout for erase mode is length-dependent with a 300 s base.
Host mock tests cover exact mask, erase delay, sequential read framing,
stale-page removal, full checks, unchanged configuration, refusal of
unconfigured/incorrect devices, erase failure and write failure.
Native build and physical erase/replacement passed: the blue indicator
remained lit throughout verification, then green, and the target
heartbeat resumed.

## Update 09 — native jpicdude 0.1

Build the Linux command-line utility (standard C and POSIX serial I/O;
no Python or pyserial dependency at runtime):

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
make jpicdude &&
.build/host/jpicdude --version
```

Use with the existing Update 08 Pico firmware. No UF2 or target build
is required to test identification and inspection:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
.build/host/jpicdude -p pic18f27q43 -P /dev/ttyACM0 --inspect
```

To verify the existing identical heartbeat image without erase:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
.build/host/jpicdude -p pic18f27q43 -P /dev/ttyACM0 -w .build/pic18f27q43/heartbeat.hex
```

To explicitly erase all program flash and replace it (same protection
and full verification as Update 08):

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
.build/host/jpicdude -p pic18f27q43 -P /dev/ttyACM0 -w .build/pic18f27q43/heartbeat.hex --erase
```

Default operation is identification (-p defaults to pic18f27q43).
The tool also supports --id, --led, --selftest (factory-config
blank-page test only), --help and --version. Exactly one operation is
accepted. HEX records, checksums, sparse pages, reset vector, overlaps,
address bounds and the exact configuration profile are validated before
opening the serial device. Errors stop the operation without automatic
retry. The original Python utilities remain available for regression.
Do not run --selftest on the already configured PIC.

The native utility is built locally under .build/host; system-wide
installation and other platforms are deferred. Six host regression
suites passed including a pseudo-terminal simulation of both upload
modes, identification, inspection, LED test and error handling.
Physical native utility testing passed in both programming modes. No changes to the working
Pico or PIC firmware.

## Update 10 — faster ICSP and selectable verification

Historical behavior; Update 11 further reduces the normal verification sequence.

The normal --erase mode still bulk-erases all PFM, but checks only
the 256-byte pages present in the staged image (including every
unused word within those pages). It verifies those pages blank
before programming and identical after writing. Other pages are
selected by the bulk erase, but are not individually checked.
--full-verify with --erase retains complete blank and final scans.
For the heartbeat, the two verification sweeps now total 768 words
instead of 131,072; each programmed word is still individually
verified. EEPROM, User ID and configuration guards are unchanged.

The clock delays change from 5 us to 1 us and turnaround gaps from
10 us to 3 us, still above DS40002079E Table 4-1 minima of 100 ns
clock high/low and 1 us command gap. Estimated clock limits before
GPIO/software overhead: sends ~333 kHz, reads ~500 kHz. All NVM
programming, erase and programming entry timing stays unchanged.
USB CDC is unchanged; the serial baud setting is nominal only.

Use the normal build and Pico BOOTSEL UF2 installation. Test
identification/inspection first, then time a normal upload:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
time .build/host/jpicdude -p pic18f27q43 -P /dev/ttyACM0 -w .build/pic18f27q43/heartbeat.hex --erase
```

For the exhaustive option:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
time .build/host/jpicdude -p pic18f27q43 -P /dev/ttyACM0 -w .build/pic18f27q43/heartbeat.hex --erase --full-verify
```

The older firmware commit-erase-pfm command continues to mean full
verification, while commit-erase-pages is new. Both host utilities
support the same switches. jpicdude version 0.2 requires Update 10
Pico firmware for normal page-verified erase. The non-erase mode
retains existing checks. If wiring or timing issues appear, configure
the Pico build with -DJPIC_ICSP_HALF_US=5 -DJPIC_ICSP_GAP_US=10 and
rebuild to restore previous timing without code changes.

All six host regression suites passed, including sparse page
read counts, full-scan behavior, write/erase failure guards and
native host protocol selection. Native build and physical timing
acceptance are pending. PIO is a future optimization, not implemented.

## Update 11 — minimal fast programming

Normal `--erase` now performs the PFM-only bulk erase, observes the
required erase delay, writes the nonblank image words, and performs
one final sequential read-back of the staged image pages. There is
no preliminary blank check or individual immediate word read-back.
Every word in each staged page is compared, including expected
erased gaps. Unstaged pages are erased but are not read or verified.

Use `--erase --full-verify` for diagnostics: it retains the complete
blank check, individual word verification and complete final flash
scan. The non-erasing guarded mode, target identification, configuration
checks, EEPROM and User ID protection, and ICSP timing are unchanged.

Fast mode cannot detect an erase failure in an unstaged page. A write
failure within a staged page is reported on the final verification;
there is no automatic retry. This is intentional for routine development.

The host regression suite confirms exactly 384 sequential PFM reads
and zero direct PFM word reads for a three-page image, versus
131072 sequential reads plus individual word checks in diagnostic mode.
Update both the Pico firmware and native jpicdude (0.3). Hardware
build and timing acceptance are pending.

## Update 12 — PIC24FJ64GA002 read-only identification

Explicitly select the PIC24 on the native Linux host:

    .build/host/jpicdude -p pic24fj64ga002 -P /dev/ttyACM0 --id

The default remains PIC18F27Q43. PIC24 uses a separate ICSP module and
"id-pic24" firmware command; the PIC18 algorithms are unchanged. PIC24
write, erase, selftest and inspect are intentionally rejected by the host
before opening the port. Do not issue PIC18 commands with a PIC24 attached.

Physical wiring (Pico 2 W physical pin -> 28-pin SPDIP PIC24):

- 26 (GP20) -> 1 MCLR, 10 kΩ pull-up to 3.3 V (no reset capacitor).
- 25 (GP19) -> 4 PGED1, through 330 Ω.
- 24 (GP18) -> 5 PGEC1.
- 36 (3V3 OUT) -> 13 and 28 VDD.
- Common GND -> 8, 27 VSS and 19 DISVREG.
- 20 VCAP -> 10 µF low-ESR capacitor to GND, NOT VDD or direct GND.
- 100 nF bypass at each VDD/VSS pair.
- Verify 3.3 V on both VDD pins and approximately 2.5 V at VCAP.
- No Bluetooth module required for the probe.

References: Microchip DS39881E (pinout, section 2.4) and DS39768D
(sections 3.2, 3.3, 3.9, 3.12, 6.1 and 7).
https://ww1.microchip.com/downloads/en/DeviceDoc/39768d.pdf

The basic ICSP path enters with key 0x4D434851, clocks 24-bit CPU
instructions and reads VISI with REGOUT. Only fixed read instructions
are used; no NVM writes or erases. It reads DEVID at 0xFF0000 and
DEVREV at 0xFF0002 in two independent programming sessions. The expected
DEVID is 0x0447; the revision is reported unmodified and compared.
Green on successful identification; red on mismatch. The PIC18 probe
and RGB indicator behavior are unchanged.

Host mock tests exercise bit order, startup clock count, data
turnaround, MCLR delays, ID/revision comparison, and dispatch/operation
guards. Actual Pico firmware build and electrical validation are
pending on the development bench.

## Update 13 — PIC24 read-only inspection

Bench confirmation of Update 12: PIC24FJ64GA002 DEVID 0x0447, DEVREV
0x3046, identical independent readback (Paul Duke, Dec 22, 2026).

Update 13 enables the PIC24 --inspect option:

    .build/host/jpicdude -p pic24fj64ga002 -P /dev/ttyACM0 --inspect

Read and compare two independent samples of the device ID, revision,
CW1 (0x00ABFE), CW2 (0x00ABFC), first sixteen 24-bit instruction words
(0x000000 through 0x00001E), and final code word (0x00ABFA).
Addresses are PIC24 program-counter units, not byte offsets in an
Intel HEX file. Configuration words are reported raw. This is a sample
inspection, not a full blank check. The PIC24 code uses table-read
instructions only, with no nonvolatile writes. No programming or erase
operations are enabled for PIC24. The PIC18 path remains unchanged.

Tests use distinct high/low byte patterns to check 24-bit reconstruction,
exact wire commands, identification gate, repeated snapshot mismatch,
and native host serial dispatch. Host tests passed; actual firmware
build and PIC24 inspection on hardware are pending. Reference:
DS39768D Table 2-2 / 3-8 / 3-9.

## Update 14 — PIC24 guarded write/erase diagnostic

Update 13 confirmed on hardware: DEVID 0447, DEVREV 3046,
CW1 7FFF, CW2 FFFF, all 17 sampled program words FFFFFF.

    .build/host/jpicdude -p pic24fj64ga002 -P /dev/ttyACM0 --selftest

This is an explicitly destructive diagnostic limited to the fixed
initially blank penultimate page (PC addresses 0x00A400–0x00A7FE,
512 instruction words), below the configuration page. Use only on
the development chip. It does not perform a chip erase.

- Confirm identity and revision twice; require factory CW1=7FFF,
  CW2=FFFF. Require every word in the chosen page blank.
- Load one 64-instruction row, with A55AC3 at 0x00A400 and all other
  words FFFFFF; issue row program, poll WR with a bounded timeout.
- Verify the whole page; stop without erasing on any write failure.
- Select page erase (NVMCON 4042), poll status, and verify the entire page.
- Re-enter and confirm identity and both configuration words unchanged.

Address units are PIC24 PC addresses, not HEX file offsets. This
diagnostic performs full page checks deliberately; no full chip check.
Reference: DS39768D section 3.4 and Tables 3-2, 3-4, 3-5, 3-8.
The existing PIC18 behavior is unchanged. PIC24 HEX uploads and
configuration programming remain disabled. If a diagnostic fails,
do not retry blindly; report the exact error. Host wire stream tests,
timeout/failure gates and old PIC18 regressions pass. Native Pico
firmware build and physical write/erase validation remain pending.

## Update 15 — PIC24 PWM heartbeat and guarded first image

Target: 28-pin PIC24FJ64GA002, LED on physical pin 18 (RB9/RP9)
with 330 ohm series resistor to the ground at pin 19's breadboard row.
Timer2/OC1 hardware PWM (nominal 1 kHz carrier, ~1.6 s breathing cycle).
The target uses its internal FRCPLL (32 MHz Fosc, 16 MHz Fcy). Exact
approved configuration CW1=3F7F (JTAG/WDT disabled, PGx1 selected,
protection disabled), CW2=79FF (FRCPLL, no primary oscillator, IESO off).
PPS selects OC1 for RP9. Sources use the installed free XC16 2.10
and its device-specific linker script, -O1.

    make test && make heartbeat24
    cmake --build .build/pico2_w -j4

Reflash the Pico with BOOTSEL as usual. Confirm the Update 14 hardware
selftest before the first image write, **only on the still-factory chip**:

    .build/host/jpicdude -p pic24fj64ga002 -P /dev/ttyACM0 --selftest &&
    .build/host/jpicdude -p pic24fj64ga002 -P /dev/ttyACM0 -w .build/pic24fj64ga002/heartbeat.hex

If either command fails, stop, report the output and do not erase.
The second command intentionally changes CW1/CW2. The selftest requires
factory config, and must not be rerun after successful image installation.
The PIC24 first-image loader reads XC16 INHX32 (PC addresses doubled,
three bytes plus zero phantom byte per instruction). It checks record
checksum/length, duplicates, complete instructions, reset vector, address
bounds and exactly the approved profile. The code row containing
configuration words is reserved; 343 code rows are available for this
development loader. No arbitrary config, chip erase, or PIC24 --erase
support. The programmer preflights every staged row before any write,
skips identical rows, writes only wholly blank rows, verifies each
written row immediately, and writes the two fixed config words last.
It re-enters ICSP to check ID and config. It does not verify or erase
unmentioned rows. Replay of the same image skips all identical rows.
If a row is partially programmed or a configuration differs, it
rejects the upload rather than discarding existing data.

Host test results: PIC18 suite, PIC24 ID/inspection/selftest stream
and gates, PIC24 HEX parsing/PTY upload, row/config write sequence,
readback, replay and mismatch tests all pass. XC16 target compilation,
Pico SDK compilation and physical NVM operations are pending on the i5.
The Update 14 diagnostic has not yet been reported by the operator.
See DS39768D (ICSP) and DS39881E (CW1/CW2, timer and PPS).

### Update 16 — explicit PIC24 user-flash replacement

`-p pic24fj64ga002 -w image.hex --erase` stages and validates the image
before touching the device, confirms identity twice, selects only user flash
with TBLPAG=0 and performs the bulk erase (DS39768D Table 3-4).
It waits 450 ms and checks NVM status, re-enters ICSP, confirms ID and
factory CW1/CW2, programs the staged rows and verifies each once. The
approved configuration is written last and checked after reset. Separate
factory calibration space is not selected. Unstaged rows are not read
back; full-verify remains PIC18-only. The guarded no-erase operation is
unchanged. This also provides a candidate recovery path for bad configuration
words, subject to hardware validation. Do not run the blank-page self-test
on application images; it remains factory-config-only. No change to
PIC18 or the existing pulsing idle LED.

### Update 17 — faster PIC24 bit timing

The original 2 microsecond half-period placed a ceiling of 250 kHz on
PIC24 ICSP. The Pico now uses a cycle-counted minimum half-period
of 250 ns (nominal ceiling 2 MHz, before GPIO/software overhead).
DS39768D section 7 permits 10 MHz, with 40 ns minimum high/low time.
Only the PIC24 serial bit timing changes; reset, NVM wait/poll, all
guards and row verification remain unchanged. PIC18 bit timing is
unchanged. Reconfigure CMake with `-DJPIC_PIC24_HALF_NS=2000` for a
conservative fallback if breadboard signal quality is an issue.
The exact bitstream host tests still pass; actual speed and reliability
must be measured on the target. No PIO changes in this update.

### Update 18 — completion polling, single-pass programming, activity LED

PIC24 normal --erase now reads ID once, erases user flash, re-enters
ICSP to reload protection state without reading ID a second time,
writes each requested row and reads it back once, writes the two approved
configuration words and verifies them once. No pre-erase configuration
read or full-device blank verification. No-erase still checks the
existing configuration and preflights rows before writing to avoid
overwriting occupied rows; identical rows are skipped without rereading.
Read-only diagnostics and blank-page selftest retain their own checks.

NVM completion now follows DS39768D Table 3-4 and similar polling
sequences: 1 us low before the first poll (P10 is 400 ns), then polls until
WR clears. Busy poll spacing is 2 ms for bulk erase, 1 ms for page
erase, 100 us for row/config writes. Timeouts: 1.2 s, 200 ms, 20 ms
respectively. These aren't unconditional erase/program waits.
The datasheet flow diagram also lists 400 ms for chip erase; validation
of early polling on real silicon is pending. The controller status and
single verification pass remain mandatory.

Pico GP17 (physical 22) is an optional active-high progress LED with
330 ohms in series to LED anode, cathode to GND (physical 23). It toggles
at each new PIC24 erase-page's first programmed row, no delay, and turns
off at success/error. Existing RGB indicator stays blue during operation.
Timing report includes elapsed erase, total row NVM completion time
(excluding latch loading), and row verify time in microseconds. Host
regressions include busy-to-ready, timeout and page-start counts.

<!-- PIC24 hardware acceptance 2026-12-22 -->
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
## Three-target physical acceptance — December 23, 2026

PIC18F27Q43, PIC24FJ64GA002 and PIC16F18446 identification,
inspection, programming and verified application operation passed on
physical hardware. Current Pico physical pins: MCLR 20 (GP15),
ICSPCLK 24 (GP18), ICSPDAT 25 (GP19). GP20 (physical pin 26) is now available. Use current target-specific wiring notes.
PIC16 uses bulk erase selector 0x80FE and one verification pass per
programmed row. The standalone π image programmed and verified in
1.628 s (4,176 words). See [PIC benchmark results](../../docs/PIC-Benchmarks.md).
<!-- PIC-BENCHMARK-FINAL:END -->

## Update 27 — Integrated RGB activity indicator

Programming activity now toggles the green LED between 0% and 50%
PWM while blue remains illuminated. Supported by all three PIC
families. The separate activity LED is eliminated, freeing GP20.
Host regressions and physical PIC16 validation passed.
See [RGB activity indicator](RGB-ACTIVITY.md).
