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

The source distribution includes the Calculator example beside LibrarySmokeTest.
See `libraries/AVR/examples/Calculator/README.md` for calculator builds,
optional LTO, SRAM diagnostics and current hardware validation status.
