# jpic — Pico 2 W PIC programmer, Updates 01–05

Native C low-voltage ICSP programmer for PIC18F27Q43. Uses the Raspberry Pi
Pico SDK for bare-metal startup, GPIO, timing and USB CDC (not Arduino).
The ICSP implementation is local C code. Updates 01–02 were read-only;
03 adds a guarded flash write/erase test, and 05 adds the first restricted
HEX upload with two permitted configuration byte changes. All five
updates have been physically demonstrated. Normal erase/reprogramming,
general configuration editing and Wi-Fi/JAC monitoring are not yet
implemented.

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

The chosen name for our eventual native C host command-line utility is
**jpicdude**, analogous to avrdude. The current working host scripts
remain probe.py (identification, inspection and self-test) and program.py
(guarded image upload). They will remain useful for regression testing.
The Pico firmware remains jpic. The independent JAC Wi-Fi status interface
is planned but not yet implemented. The next programmer milestone is
explicit erase/reprogramming with protected configuration handling; the
current heartbeat loader does not overwrite conflicting flash words.
