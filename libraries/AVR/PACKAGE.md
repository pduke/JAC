# JACClient-AVR — JAC 1.0 native C source distribution

Paul Duke — MIT license. Project: https://github.com/pduke/JAC

This self-contained source package supplies the native AVR client, not the Linux
console or ISP programmer firmware. Obtain the console separately from the project.

After extracting the ZIP, enter its `JACClient-AVR` directory. On Debian:

```sh
sudo apt install build-essential gcc-avr avr-libc binutils-avr avrdude zip unzip
make -C libraries/common test
cd libraries/AVR
make test && make && make size && make check-strings
```

The default build targets ATmega328P at 16 MHz, 115200 baud, 8N1.
For a standalone ATmega168 or ATmega328P with an 18.432 MHz crystal, see the
`libraries/AVR/README.md` build and programming reference. Verify the
actual clock, chip and programming port before uploading. No build changes fuses.

The common library reference (`libraries/common/README.md`),
wire protocol (`protocol/JAC-Protocol.md`) and MIT license (`LICENSE`) are included.
No prebuilt firmware, Arduino runtime, or binary toolchain is included.

The source distribution includes the Calculator example beside jsmoke-avr.
See `libraries/AVR/examples/jcalc-avr/README.md` for calculator builds,
optional LTO, SRAM diagnostics and current hardware validation status.

The optional interrupt-driven AVR [TWI master driver](libraries/AVR/TWI.md)
is included with its host tests. It is not required by the existing examples.
The [jlog-avr clock and activity logger example](libraries/AVR/examples/jlog-avr/README.md) exercises
the TWI driver with the DS3232N RTC and hardware SPI with the legacy
SparkFun serial display, including explicit DATETIME synchronization
and verified RTC readback, scheduled legacy display brightness, 12/24-hour
format, EEPROM configuration and a 202-entry standalone activity log
with pushbutton input, night-group eviction, Application Log export and live-adjustable day/night PWM LED confirmation with temporary Auto/Day/Night override.
Update 10 also previews day/night display brightness live on modified S7S
firmware; see the example README for the stock-display compatibility setting.
