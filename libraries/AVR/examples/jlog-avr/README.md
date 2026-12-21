# JAC Event Logger (jlog-avr) — Update 11

December 21, 2026. Formerly jclock-avr (updates 01–08). Bare-metal AVR C
with an independently running clock, event logger and four JAC functional
screens. Uses the modernized [2011 TWI driver](../../TWI.md) and the previously
verified Application Log (protocol draft 0.22). No console changes or dynamic allocation.

## Getting started

jlog is a standalone clock and timestamped event recorder. It needs JAC
only for configuration, clock synchronization and retrieving data. A
pushbutton can record any manually observed event (for example, a nightly
activity), or the input can be adapted for a suitable sensor.

1. Power the logger and connect the Linux or Android JAC console to its
   Bluetooth serial module using Compact JSON at 115200 baud.
2. On **Clock**, select **Synchronize Clock** and wait for verified
   synchronization. The current local time should appear on the display.
3. On **Settings**, choose the day/night start times, day/night display
   and confirmation LED levels, and 12- or 24-hour mode. Select **Save
   Settings**, then select **Auto** for normal scheduled operation.
4. Disconnect JAC if desired. Press and release the physical button for
   each event; one LED fade confirms successful storage.
5. Reconnect and open **Activity Log**. The number below **Stored records
   (maximum 202)** is the actual count. Select **Upload Data**, then open
   the console's separate Application Log to view, copy, save or share
   the timestamps. Upload does not delete the source records.
6. If desired, clear the console Application Log before another upload to
   avoid duplicates. Use **Clear Stored Data** on the client and confirm
   only when you want to erase the retained device records.

## Hardware

| Component | Connections / setup |
| --- | --- |
| ATmega328P | 16 MHz crystal, 5 V target, independently powered |
| Bluetooth SPP | Existing UART wiring, PD0 RX (DIP 2), PD1 TX (DIP 3), 115200 8N1, Compact |
| DS3232N | Address 0x68, SDA PC4 (DIP 27), SCL PC5 (DIP 28) |
| SparkFun S7S (2010 SPI/UART version) | CSN PB2 (DIP 16), SI PB3 (DIP 17), SCK PB5 (DIP 19), VCC +5 V, GND |
| Pushbutton | PD2 (DIP 4) to GND, internal pull-up enabled |
| Confirmation LED | PB1/OC1A (DIP 15) through 1 kΩ resistor to LED anode; cathode to GND |
| Pull-ups | I²C: one external 4.7 kΩ pair to bus voltage; SPI: 10 kΩ from CSN to +5 V |
| Pro Micro or Duemilanove ISP | Existing SPI/reset and common ground, no supply connection to externally powered target |

The display header, as marked on the older board, is RX, CSN, SI, RST,
SCK, SO, VCC, GND. Leave RX, RST and SO disconnected. The ISP shares
SCK and MOSI; a 10 kΩ pull-up from CSN to +5 V keeps the display
deselected while the target is in reset. Adding this resistor resolved
ISP programming failures with the display installed on the development
breadboard. The ISP must release
its signal outputs while idle; disconnect the ISP signal harness after
programming if necessary. No display wires go to I²C.

The DS3232N is a bare SOIC-20 chip on an adapter. Check pin 4 VCC with
decoupling, pin 15 GND, pin 16 VBAT (3 V backup or ground if unused),
pin 17 SDA, pin 18/20 SCL, and required NC-to-ground pins per the datasheet.
Confirm voltage compatibility and wiring before applying power. Use the
previously verified Bluetooth level matching. Do not join two power supplies.
No piezo or alarm is required. The original PD3 LED and RTC interrupt are not driven by this increment.

The RTC is read using a single 16-byte repeated-START transaction, including
the oscillator-stop flag (OSF) at register 0x0F. The standard DATETIME
handshake establishes console readiness only; it never writes the RTC.

## Wireless synchronization

Press **Synchronize Clock** to request a fresh local DATETIME from the
connected console. The full reply must be received within three seconds;
calendar values (including weekday) must be valid and year 2000–2099.
The RTC is written in 24-hour BCD using registers 0x00–0x06 in one
transaction. A readback must match the requested calendar (allowing up to
two seconds of elapsed RTC time) before OSF is cleared at 0x0F. The status
write preserves temperature-conversion rate, 32kHz settings and both
alarm flags. A final read validates the calendar and confirms OSF is clear.
I²C errors and mismatches are reported; failures are not retried automatically.
Disconnect before writing cancels a pending synchronization; once writing
has begun, the AVR completes the verification independently of JAC.
There is no rollback of a partially accepted RTC write on a bus failure.
The existing DATETIME protocol has no request identifier; only a complete
reply during the explicit request window is eligible to set the clock.

The clock uses console local time at synchronization, not UTC. It does not
automatically adjust for time-zone changes or daylight saving time. It
keeps running without JAC while powered; backup across a power interruption
requires a working VBAT supply and the RTC battery oscillator enabled.
This increment does not change the RTC control register or configure alarms.
Clock configuration is stored separately in the main AVR EEPROM.

## Display brightness

The original 2010 S7S brightness command is 0x7A followed by 0–254,
with 0 brightest. JAC uses 0–100 percent (100 brightest), with an inverted
linear conversion. SPI completion confirms local transmission only,
not that the display accepted the setting.

**Live preview requires volatile-brightness display firmware.** The original
2010 SparkFun controller writes its EEPROM on a brightness command.
The development display's firmware was patched to skip that EEPROM write,
leaving the RAM brightness change intact. Update 10 defaults to this
modified display: both day/night display sliders use LIVE ON, RATE 10.
For an unmodified display, set `JLOG_LIVE_DISPLAY` to 0 near the top of
`main.c` before compiling. Both display sliders then use LIVE OFF and
adjust only the draft values until Save Settings. LED previews remain live.

The patch was made against the actual development display flash image
(ATmega328P, fuse bytes E2/D9/F9, lock FF). At byte address 0x06B6,
the EEPROM-write CALL (0E 94 D5 01) was replaced by two NOPs; the RAM
update and other commands remain unchanged. This address and instruction
sequence are specific to that image, not a universal S7S patch. Do not
apply them to other firmware without verification. The factory image and
patched binary are not included in the JAC package. The original device
signature, fuse values and flash were read before patching; the modified
board was tested on the development logger. Newer S7S firmware may also
use a different brightness convention.

Ordinary display frames are now transmitted only when the formatted digits
or punctuation change, after an SPI fault, or after an explicit display test
or brightness command. The display multiplexes its LEDs independently of
jlog; rapid flickering with only power connected is not caused by the
jlog frame rate.

## Day/night schedule and 12/24-hour display

The default configuration is 07:00 / 80% daytime, 22:00 / 20% nighttime,
automatic scheduling enabled and 24-hour display. On an erased or invalid
EEPROM, the schedule is not active until **Save Settings** is pressed; the
existing display brightness remains unchanged until previewed, an operating
mode is selected, or settings are saved.

- Set **Automatic day/night** and **12-hour display**, edit the two start
  times in 24-hour HH:MM format, and choose the two brightness percentages.
  Both times must be valid and distinct. The console reads back both edit
  fields when saving, even if the field was still being edited.
- Press **Save Settings** to apply and persist all eight settings together.
  The day and night confirmation LED levels default to 20% and 2%,
  respectively, and are independently adjustable from 1–100%.
  The RTC is never rewritten by a configuration save. The 12-hour display
  uses 1–12 with a blank leading digit for 1–9; the rightmost decimal point indicates PM
  on the original display. JAC's diagnostic calendar remains 24-hour.
- Day mode begins at the configured day time, inclusive; night mode begins
  at the configured night time, inclusive. Either ordering across midnight
  is supported. If time is invalid or OSF is set, automatic mode uses the
  daytime level until a valid RTC time becomes available. With automatic
  mode off, the saved daytime level is the fixed brightness.
- With live display preview enabled, either brightness slider immediately
  previews its draft level regardless of the active day/night mode.
  Rapid changes are coalesced to the latest requested level while SPI is
  busy. The preview ends on mode selection, an automatic mode transition,
  successful settings save, leaving Settings, detected disconnect/reconnect,
  or reset. Only Save Settings persists the draft on the main AVR. The
  displayed percentage reports the last transmitted level, not a measured
  reading. The separate manual slider and Apply Brightness button are removed.
- **Auto**, **Day**, and **Night** select the temporary operating mode.
  Day and Night force both saved display and saved confirmation LED levels,
  independent of time; selecting either mode previews the corresponding LED
  for one second followed by a fade. Auto restores the saved scheduling
  policy (fixed day if Automatic day/night is disabled). The LED also
  follows the forced mode on a real event. A mode selection does not save
  EEPROM; reset returns to Auto. Save Settings still persists only the
  configured levels and times. The forced mode remains selected until
  another selection or reset. Explicit mode selection cancels the arbitrary
  display brightness preview.
- The AVR sends a brightness command upon startup with saved settings and
  mode transitions only when needed. It does not send the same automatic
  value every second. A failed automatic SPI transmission is not repeatedly
  retried; select an operating mode or Save Settings to retry deliberately.

The main AVR EEPROM record is 10 bytes, versioned, with CRC-8 validation.
Version 3 packs both LED levels into unused bits in the time and flag fields.
Version 1 loads with 20% day and 2% night LED levels; version 2 preserves
its existing LED level as the daytime setting and defaults night to 2%.
The next save migrates the settings to version 3. All existing log records
stay at their original addresses.
It is written one byte per foreground service when EEPROM is ready, with
an invalid marker first and the valid marker last. Readback is verified
before applying. Identical saves do not write again. A power failure during
save can invalidate the single record, in which case defaults load on the
next boot; it is not a two-copy journal. Normal power cycling retains saved
settings, but avrdude chip erase can erase EEPROM unless EESAVE is configured.
This increment does not change fuses. The DS3232N with its CR2032 backup keeps time when power is removed, provided
the oscillator is enabled and the battery is good. EEPROM configuration is
independent of the RTC backup battery.

## Activity logging

Press and release the active-low button for each event. The fixed 100 ms debounce
requires a stable release before another event; holding the button does not
repeat. A button held at power-on is ignored until released. A press during
an outstanding log operation is ignored (wait for the confirmation).
Hold the button for at least about a quarter second, particularly during console
screen construction. Button sampling is foreground, not an interrupt.

Each accepted press requests a fresh RTC read independent of JAC. A valid
calendar with OSF clear and year 2000–2099 is required. No invalid timestamp
is stored. Timestamp precision is one second at the RTC read, not an
interrupt-captured button edge. The ledger records local calendar time,
not UTC, so clock corrections and daylight saving time can affect ordering.

The PWM LED on PB1 uses Timer1 fast PWM at approximately 977 Hz for 16 MHz.
It is off normally; one smooth 400 ms fade confirms a verified EEPROM entry,
three quick flashes indicate invalid RTC time, and rapid flashing for two
seconds indicates a failed EEPROM record readback. Adjust the confirmation
LED sliders on Settings and press Save Settings. The LED follows the same
automatic day/night schedule or temporary mode override as the display;
in Auto, fixed or invalid time uses the daytime level. Moving either slider previews its draft level immediately
via PWM, with JAC LIVE ON and RATE 10 updates/s. The preview stays on for
one second after the last adjustment, then fades over 400 ms. Actual logging
uses saved levels; a real event cancels the LED preview. Both display and LED
brightness sliders give live previews with the modified display firmware.

EEPROM layout: offsets 0–9 are the unchanged clock settings; offsets
10–1019 hold 202 five-byte records; offsets 1020–1023 hold a four-byte
purge recovery marker. All 1024 bytes are allocated.
Each record holds four little-endian local seconds since 2000-01-01 and
one validation byte (CRC-derived tag, with 0 and FF reserved). A slot is
invalidated before writing its timestamp and committed last; each byte
is serviced when EEPROM is ready and readback is checked. A power cut
before commit can lose the current entry, but does not invalidate other
slots. The checksum is error detection, not a guarantee against all
possible corruption. No heap, per-record wear counter or repeatedly
rewritten index is used.

Reuse any invalid slot first, regardless of age. When full, invalidate
every record belonging to the oldest noon-to-noon group, then store the
new event. The oldest group is determined by calendar timestamps, not
insertion order. There is no fixed age limit; even a single night with
202 entries would be removed as a group on the next press. A committed
recovery marker allows an interrupted group purge to resume after reset;
an uncommitted new event may be lost during a power cut. The marker is
validated and read back, and erased records are verified before continuing.

## Console navigation and activity history

- **Clock:** local date/time, RTC health, synchronization, display brightness
  mode and last transmitted level, and logger status.
- **Settings:** live preview and scheduled brightness, 12/24-hour display and
  day and night confirmation LED brightness. Press Save Settings to persist changes.
  Navigation waits for outstanding edit readbacks before leaving the page.
- **Activity Log:** shows the count of retained records and logging status.
  Press **Upload Data** to append every retained timestamp in chronological
  order (one YYYY-MM-DD HH:MM:SS line per event) to the separate JAC
  Application Log. Duplicate timestamps remain separate. No day filtering,
  pagination or average is used for display. The fixed noon-to-noon
  retention groups remain unchanged.
  Upload never modifies EEPROM. It streams a record at a time and reports
  local transmission only; LOGWRITE has no storage acknowledgment. A button
  event, detected disconnect/reconnect or leaving the client Activity Log
  screen during transfer interrupts the transfer; it can be repeated.
  Switch to the console's document icon (not the client Diagnostics page)
  to inspect or save/share the text. Before repeating a full upload, clear
  the console Application Log to avoid duplicate copies. Only after
  verifying and saving data as desired should the operator clear AVR data.
- **Diagnostics:** RTC and SPI status, display test and firmware update.
- **Clear Stored Data** opens a separate confirmation screen. Cancel
  leaves all records intact; Erase log overwrites the 202 slots with FF
  one byte at a time, retaining the ten settings bytes and RTC. A committed
  clear resumes after power interruption. Physical button presses are
  ignored while an EEPROM log operation is ongoing. Automatic oldest-night
  eviction invalidates tags rather than overwriting timestamp payloads.

Normal ISP programming with EESAVE programmed preserves all EEPROM.
On the tested target high fuse was changed from DF to D7, leaving the
low (FF) and extended (FD) unchanged. Do not copy these complete fuse
values to another target blindly; read its actual fuses first. Only high
fuse bit 3 needs to be cleared. This source does not set fuses. Keep an
EEPROM backup before firmware migration if needed.

## Build and test

From the repository root:

```sh
cd libraries/AVR &&
make test-jlog &&
make EXAMPLE=jlog-avr MCU=atmega328p F_CPU=16000000UL BAUD=115200 COMPACT=1 &&
make size EXAMPLE=jlog-avr MCU=atmega328p F_CPU=16000000UL BAUD=115200 COMPACT=1
```

Firmware: `.build/atmega328p-16000000UL-115200-64-64-compact/jlog-avr.hex`.
Use the already verified ISP programmer port, protocol and baud to flash.
Do not set fuses or use the bootloader upload target for ISP. Allow the
ordinary avrdude erase/verify sequence; back up existing code if required.

## Expected operation

- The physical display shows 12:34 for approximately three seconds.
- Then it shows HH:MM when the RTC returns a valid calendar with OSF clear;
  otherwise it blanks all four digits. The oscillator-stop flag is normal
  when a new RTC has not been initialized, and does not indicate an I2C fault.
- Connect the existing Linux or Android JAC console over Bluetooth using
  Compact JSON. The panel shows the RTC's calendar value (if
  decodable), RTC transaction/OSF status and SPI transmission status.
- Press Synchronize Clock and wait for “Synchronized - verified”. The physical
  display should then show the current local time. Disconnect JAC and check
  that the display continues to advance. Reconnect to read the time again.
- The Display test button shows 12:34 for approximately three seconds again.
- SPI is mode 0, MSB first, F_CPU/128 (125 kHz at 16 MHz). The display
  receives the legacy 0x76 clear, four ASCII digits (or x blanks), and
  0x77 punctuation packets with millisecond pacing. SPI has no slave ACK:
  “SPI sent - check display” means only that the local AVR transmitted bytes.
- Unplugging the RTC should report its error, and the next cycle
  attempts normal communication again. Test only with power off when
  moving wires. The driver has bounded timeouts, not automatic GPIO bus
  recovery for a line physically held low.
- The RTC is serviced approximately once per second even without JAC; unchanged physical display frames are skipped.

Host tests exercise the real mock-register TWI and shared JAC state machines
in both JSON modes, calendar decoding, SPI register configuration, frame bytes,
chip select, timeout/retry, RTC errors, validated synchronization, flag
handling, failed writes/readbacks, offline operation and reconnection.
Update 02 hardware communication was verified on the ATmega328P with the
Android console, DS3232N and original SparkFun SPI display. Wireless synchronization and brightness were verified on the same hardware
with the Android console through Update 04. Update 05 scheduled brightness and 12-hour display were reported working.
Update 06 button, LED, rightmost PM dot and log storage were reported working.
Update 07 host tests verify settings migration, single pulse, night boundaries,
ordered log paging, duplicate timestamps, oldest-group eviction, interrupted
clear/eviction recovery, confirmation, and preservation of settings. Update 07 worked on the physical target during the first overnight field test,
including the automatic day/night brightness transition. Update 08 adds 100 ms
fixed debounce, separate saved day/night LED levels and live preview, with
version 1/2 migration and host tests. Update 08 was subsequently verified on hardware. Update 09 renames the
application, adds forced brightness modes, and replaces the paged viewer
with append-only export. Host tests verify record order, duplicate and epoch
zero timestamps, full capacity, repeat and interrupted uploads, no EEPROM
writes during upload or mode selection, and retained clear confirmation.
Update 09 was subsequently verified on the physical logger. Update 10
removes the manual brightness control and enables live day/night display
preview after the controller firmware modification. Host tests cover both
JSON modes and the stock-display compatibility configuration, preview
coalescing, bounds checking, restoration on leaving Settings, SPI failure,
and no EEPROM writes during preview. Native AVR compilation and physical
Update 10 operation were subsequently verified, including the live brightness
controls and activity log. The CSN pull-up resolved programming interference.
Update 11 clarifies the record-count caption and adds the quick-start
instructions; no logging, EEPROM or control behavior changes. Its host
tests pass; native build and operator acceptance remain to be confirmed.

References: [DS3232 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3232.pdf),
[Original SparkFun S7S datasheet, 2010](https://www.electan.com/datasheets/SFE-0012-DS-7segmentSerial-v41.pdf).
