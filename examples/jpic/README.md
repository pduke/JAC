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
native host protocol selection. Physical timing acceptance passed: 0.432 s (normal) and 10.697 s
(full verification) for the 260-byte heartbeat. PIO is a future
optimization, not implemented.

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
Update both the Pico firmware and native jpicdude (0.3).

### Physical acceptance — December 22, 2026

The -O3 jcalc-pic image programmed successfully with normal --erase:

- 208 staged flash pages.
- 26336 words written (52672 bytes).
- Final image-page verification passed; configuration unchanged.
- Observed total elapsed time: 13.853 s.

This timing covers the complete host upload, erase, write and verify
operation. EEPROM and User ID were excluded from the erase selection.
No read-back of unstaged flash pages was performed. The baseline
heartbeat timings above use a different image and cannot establish
the speedup for the calculator image. PIO acceleration remains future work.
