# Update 19 — PIC16F18446 read-only identification

The PIC16F18446 uses the existing low-voltage key and read-only ICSP
primitives, with the device and revision at word addresses 0x8006 and
0x8005 (14-bit words). Device ID is 0x30D4; revision bits 13:12 must
be 10 binary. Two independent reads must agree.

Reference: Microchip DS40001970A, sections 1.3, 2.1.2 and 2.1.3.
No write, inspect, erase or selftest is enabled for this part yet.

20-pin DIP target and Pico 2 W physical pin numbers:

| Pico physical pin | PIC16 physical pin | Function |
|---|---|---|
| 36 | 1 | 3.3 V |
| GND | 20 | Ground |
| 20 (GP15) | 4 | MCLR, 10k pull-up to 3.3 V |
| 25 (GP19) | 19 | ICSPDAT (330 ohm protection optional) |
| 24 (GP18) | 18 | ICSPCLK |

100 nF bypass across 1/20. Both devices use 3.3 V logic; no VPP
or 5 V signal on Pico GPIO. Optional target heartbeat LED: pin 17
(RA2) through 330 ohms and LED to pin 16 (RC0, future software LOW).
Future UART: pin 12 RX (RB5), pin 13 TX (RB4). Neither is used by
the read-only device identification command.

Build from examples/jpic, install updated Pico UF2 via BOOTSEL, then:

    .build/host/jpicdude -p pic16f18446 -P /dev/ttyACM0 --id

Host exact-wire and serial dispatch tests pass; Pico SDK compilation
and actual silicon identification are pending. PIC18/PIC24 paths and
the existing PIC24 bit-clock setting have not changed.

## Update 20 — meter diagnostic (all target families)

Reset moved to Pico physical pin 20 (GP15), activity LED to physical
pin 26 (GP20). Clock and data remain physical pins 24 and 25.
The pin changes are global, including PIC18 and PIC24.

With USB unplugged remove the PIC target but leave wiring and the
MCLR pull-up connected. Reconnect USB and run:

    .build/host/jpicdude -p pic16f18446 -P /dev/ttyACM0 --pins

Each of six steps holds the indicated state for ten seconds and
reports GPIO pad readback. Measure the corresponding target socket
row against ground. MCLR is released or driven low only; no more
than one signal is actively driven at once. All are released at
completion. No ICSP programming commands are generated.
Host tests passed. Hardware and Pico SDK compilation remain pending.

## Update 23 — PIC16 identified, inspection enabled

Actual silicon confirmed: device 0x30D4, revision 0x2002, matching
repeat read. Normal ICSP timing: 1 us half-period, 3 us gap.
The read-only inspection command is:

    .build/host/jpicdude -p pic16f18446 -P /dev/ttyACM0 --inspect

Read-only inspection uses one identity check in a single LVP session,
then five configuration words (0x8007-0x800B), five DCI words
(0x8200-0x8204), sixteen initial program words and the last word
(0x3FFF). All addresses are PIC word addresses. Expected geometry:
32 words per erase row, 32 latches, 512 user rows, 256 EEPROM bytes,
20 physical pins. References: DS40001970A memory map and DS40001985C
section 5.11. Writes and erase remain disabled for PIC16. Host
wire and dispatch tests pass; restored clock speed and inspection
are awaiting hardware validation.

## Update 24 — first row write/erase test

Update 23 hardware ID and inspection passed at restored normal
clock timing. All five config words read 0x3FFF, all expected
DCI geometry values matched and sampled flash was blank.

Run the explicit diagnostic on a new PIC16F18446:

    .build/host/jpicdude -p pic16f18446 -P /dev/ttyACM0 --selftest

This is a limited write test, not a full image programmer. It checks
device, factory configuration, DCI and the initially blank final
32-word row (0x3FE0-0x3FFF). It loads all 32 latches using 0x02
(auto-increment) and 0x00 for the final latch so PC stays in the
row, writes with 0xE0, verifies the row once, then erases with 0xF0
and verifies the blank row once. Two distinct test words are
0x1555 and 0x2AAA. It does not erase if write verification fails.
The two NVM operations wait 3ms each, above the 2.8ms maximum
in DS40001970A table 2-1 and electrical specifications. The final
configuration check is diagnostic only. EEPROM, user IDs, DIA,
DCI and configuration get no write/erase commands. No bulk erase.

Host exact wire/turnaround, waits, verification and failure gates
passed. Actual target write/erase and Pico SDK build remain to be
tested. Full PIC16 HEX programming is not enabled yet.

## Update 25 — PIC16 HEX image and PWM heartbeat

Update 24 passed on silicon: both test words written, row verified,
row erased and blank verified, configuration unchanged (0.284s host
elapsed time).

Build with the installed XC8 and PIC16F1xxxx_DFP:

    make heartbeat16

The target uses PWM6 routed to RA2 (physical 17), with RC0 (physical
16) configured as a low output for the LED cathode. Use 330 ohms in
series. Timer2 nominal PWM frequency is 1 kHz. The oscillator starts
at HFINT1 and is switched to 32 MHz internally. No ICSP pins are
assigned as outputs by the heartbeat.

    .build/host/jpicdude -p pic16f18446 -P /dev/ttyACM0 -w .build/pic16f18446/heartbeat.hex

Only the fixed approved configuration (3FEC, 3FFF, 3F9F, 3FFF,
3FFF) is accepted. HEX uses two little-endian bytes per 14-bit word;
only PFM and the five configuration words are supported. The host
validates records and stages complete rows with an expected count.
The target checks ID, DCI, config and (without erase) all staged rows
before any write. Identical rows are skipped; nonidentical rows must
be entirely blank. With --erase, CP must be off and config must be
factory or approved; bulk command 0x18 uses a 9ms wait.
Update 25 incorrectly selected PC=0 (see correction below). No blank scan after bulk erase. Each written row
gets one readback pass with auto-increment. Approved config words
are programmed last if blank, and verified. EEPROM/User IDs/DIA/DCI
are never programmed. No arbitrary config changes or PIC16
--full-verify support yet; the separate row selftest remains.

Host regressions pass including no-erase, replay, conflict, erase
and verify failure command streams. XC8 heartbeat, Pico SDK compile
and image programming/configuration are awaiting hardware validation.


## Update 26 — correct PIC16 bulk-erase selector

Heartbeat passed on hardware (99 words, 0.323s). The standalone pi
image wrote and verified 131 rows in 1.611s, but final config check
failed at 0x8007 (3FFF instead of 3FEC). The original erase selector,
PC=0, also erases configuration. DS40001970A Table 2-2 specifies
PC=0x80FE or 0x80FF to erase only user program memory with CP off.
Use 0x80FE, retaining the existing 9ms wait, single row verification,
and final configuration check. The previously erased configuration
can be restored by the existing approved-config-from-blank path.
Regression checks the exact corrected erase address and both factory
and already-approved configuration cases. No change to the pi
algorithm, host protocol or PIC18/PIC24 programming.

<!-- PIC-BENCHMARK-FINAL:BEGIN -->
## Physical benchmark acceptance

PIC16 heartbeat: 99 words in 0.323 s. Final-row selftest: 0.284 s.
Standalone π: 4,176 words in 1.628 s, successful flash and configuration
verification. The 50-place calculation completed in 741,124 µs.
[Full PIC comparison](../../docs/PIC-Benchmarks.md).
<!-- PIC-BENCHMARK-FINAL:END -->
