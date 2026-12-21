# JAC 1.0 native AVR C client

Paul Duke — MIT license. Native C, without the Arduino runtime. Supported development targets are ATmega328P and ATmega168. The 16 MHz Nano and standalone ATmega328P and ATmega168 at 18.432 MHz have been hardware tested. The ATmega168 was the original NerdKits chip; the ATmega328P is our ongoing development target.

<img src="images/standalone-avr.webp" alt="Standalone AVR development breadboard" width="40%" align="right">

*December 2026: Pro Micro ISP programmer, standalone ATmega328P, 18.432 MHz crystal, application LED and original NerdKits serial cable.*

## Calculator example

See [Calculator](examples/jcalc-avr/README.md) for current features, build
commands, hardware results, Easy as π and the SRAM watermark diagnostic. The
example uses native AVR C and leaves the default smoke test unchanged.

The BM168 calculator was physically tested at 7.3728 MHz up to 921600 baud
and at 18.432 MHz at 1152000 baud, with `JAC_UART_RX_SIZE=128` for these
highest speeds. The default 64-byte ring failed the 921600-baud handshake.
The default baud and buffer settings remain unchanged. See the Calculator
README for the measured results, build flags and hardware constraints.

<br clear="all">

## Build and programming reference

All commands below run from `libraries/AVR` in the JAC repository or extracted AVR distribution. On the development desktop:

```sh
cd ~/Documents/WebSites/gethub/JAC/libraries/AVR
```

On another computer, use the corresponding checkout directory. Install tools on Debian if needed:

```sh
sudo apt install build-essential gcc-avr avr-libc binutils-avr avrdude zip unzip
```

### Makefile targets

| Target | Purpose |
| --- | --- |
| `make` | Compile the demo and generate ELF and HEX files. |
| `make calculator-test` | Run host calculator and Pi benchmark regression tests. |
| `make library` | Build the common core archive and UART object. |
| `make test-compact` | Run compact client TX/RX with the AVR flash-access shim. |
| `make test` | Run host UART/demo simulations at 16 and 18.432 MHz (demo), plus host linker checks. |
| `make size` | Report linked flash and static SRAM and individual object sizes. |
| `make check-strings` | Verify actual AVR linker removal of unused strings. |
| `make upload` | Build and upload via a serial bootloader; specify PORT. |
| `make package` | Generate the self-contained `../../downloads/JACClient-AVR.zip` source distribution. |
| `make clean` | Remove local `.build/` output for all configurations. |

### Configurable variables

| Variable | Default | Meaning |
| --- | --- | --- |
| `EXAMPLE` | `jsmoke-avr` | Select `jcalc-avr` for the scientific calculator. |
| `COMPACT` | `0` | Set to 1 to compile compact JSON strings; match the console JSON mode. |
| `LTO` | `0` | Set to 1 for link-time optimization. |
| `STACK_CHECK` | `1` for jcalc-avr, otherwise `0` | Enable calculator SRAM watermark diagnostics. |
| `MCU` | `atmega328p` | Target AVR; also `atmega168`. |
| `F_CPU` | `16000000UL` | Actual processor clock in Hz. |
| `BAUD` | `115200` | JAC application UART baud. |
| `JAC_UART_RX_SIZE` | `64` | UART RX ring allocation. |
| `JAC_RX_SIZE` | `64` | Common parser value buffer. |
| `PORT` | unset | Serial programming device. |
| `PROGRAMMER` | `arduino` | avrdude programmer protocol for upload. |
| `UPLOAD_BAUD` | `57600` | Programmer/bootloader communication baud, not JAC baud. |

Pass the same MCU, clock, baud and buffer overrides to each build, size and check command. Build output is separated by configuration under `.build/MCU-F_CPU-BAUD-JAC_UART_RX_SIZE-JAC_RX_SIZE/`. Enabled LTO, stack and compact options append `-lto`, `-stack` and `-compact` to the output directory; LTO size reports omit individual object sizes. `F_CPU` does not set clock fuses or change the physical clock.

### Native C on an older Arduino Nano (ATmega328P, 16 MHz)

Disconnect the JAC console before uploading. The following uses the previously tested old bootloader and FTDI port (confirm your actual device):

```sh
make test && make MCU=atmega328p F_CPU=16000000UL && make size MCU=atmega328p F_CPU=16000000UL && make check-strings MCU=atmega328p F_CPU=16000000UL
make upload MCU=atmega328p F_CPU=16000000UL PORT=/dev/ttyUSB0 UPLOAD_BAUD=57600
```

For a board with a compatible 115200 baud serial bootloader, such as a standard Uno, use `UPLOAD_BAUD=115200` and its actual port (example `/dev/ttyACM0`). This is a native C build, not an Arduino sketch. The standard Uno example has not been physically verified in this native development increment.

```sh
make upload MCU=atmega328p F_CPU=16000000UL PORT=/dev/ttyACM0 UPLOAD_BAUD=115200
```

### Standalone ATmega328P, 18.432 MHz (hardware tested)

```sh
make MCU=atmega328p F_CPU=18432000UL && make size MCU=atmega328p F_CPU=18432000UL && make check-strings MCU=atmega328p F_CPU=18432000UL
```

The generated firmware is `.build/atmega328p-18432000UL-115200-64-64/jsmoke-avr.hex`.

Our tested ISP setup is a Pro Micro (ATmega32U4) running the separate ArduinoISP-v1.1 programmer firmware, using avrdude's `arduino` protocol at 115200 baud. The programmer firmware is not supplied by JAC. Do not substitute the stock Uno ArduinoISP settings without checking its protocol and baud. Identify the programming port and the separate JAC UART port:

```sh
ls -l /dev/serial/by-id/
```

The following examples assume the programmer is `/dev/ttyACM0`; substitute its actual port. Read signature and existing fuses before programming a new chip:

```sh
avrdude -p atmega328p -c arduino -P /dev/ttyACM0 -b 115200 \
    -U lfuse:r:-:h -U hfuse:r:-:h -U efuse:r:-:h
```

Confirm the external crystal configuration, clock divider disabled, and reset vector configured for the application (no bootloader). Fuse settings depend on the exact device and hardware; the following flash command does not write fuses. It allows avrdude's normal erase and verification; ISP erase may also erase EEPROM depending on EESAVE. Back up any existing firmware/data if needed. Unlike bootloader upload, do not blindly use `-D` with ISP.

```sh
avrdude -p atmega328p -c arduino -P /dev/ttyACM0 -b 115200 \
    -U flash:w:.build/atmega328p-18432000UL-115200-64-64/jsmoke-avr.hex:i
```

### Standalone ATmega168 (18.432 MHz hardware tested)

For a chip actually running at 16 MHz:

```sh
make MCU=atmega168 F_CPU=16000000UL && make size MCU=atmega168 F_CPU=16000000UL && make check-strings MCU=atmega168 F_CPU=16000000UL
```

For a chip actually running at 18.432 MHz:

```sh
make MCU=atmega168 F_CPU=18432000UL && make size MCU=atmega168 F_CPU=18432000UL && make check-strings MCU=atmega168 F_CPU=18432000UL
```

Hardware-tested ISP upload for the latter configuration with the same Pro Micro programmer. Verify the signature and fuses first, using the read command above with `-p atmega168`. A 16 MHz build instead uses the `16000000UL` directory. Do not use a 328P HEX file or force a mismatched device signature.

```sh
avrdude -p atmega168 -c arduino -P /dev/ttyACM0 -b 115200 \
    -U flash:w:.build/atmega168-18432000UL-115200-64-64/jsmoke-avr.hex:i
```

### Standalone serial connection and smoke test

<img src="images/standalone-avr-wiring.webp" alt="Top-down view of the standalone AVR breadboard wiring" width="40%" align="right">

*Top-down view of the Pro Micro ISP programmer and standalone ATmega328P, showing the breadboard jumpers, crystal, programmer status LEDs, application LED and serial cable connections.*

For the 28-pin DIP ATmega328P/168, use a logic-level UART adapter compatible with target voltage, not RS-232. Our original NerdKits cable wiring (verify if using another cable):

<br clear="all">

| Cable | Target |
| --- | --- |
| Black (GND) | Common ground |
| Yellow (adapter TX) | PD0/RXD, pin 2 |
| Green (adapter RX) | PD1/TXD, pin 3 |
| Red (+5 V) | Insulated, disconnected when target is powered by programmer |

LED: PB5 (pin 19), with a series resistor. Provide appropriate power, decoupling, reset pull-up, crystal and load capacitors. Do not join independent power supplies. ISP and JAC UART use separate connections.

Connect JAC to the UART adapter (not the ISP programmer) at 115200 baud, 8N1, no flow control. Verify screen construction, counter, reset button and LED switch. Disconnect/reconnect and confirm the standalone processor retains its state. Without DTR wired to RESET, reconnecting does not reset the target. The demo ignores connection notifications and does not rebuild its screen for a new console session automatically.

### Recorded measurements

| Native demo build | Flash | Static SRAM |
| --- | ---: | ---: |
| Original 16 MHz, 328P/168 | 5270 | 172 |
| Shared strings, 16 MHz, 328P | 5198 | 172 |
| Shared strings, 18.432 MHz, 328P | 5196 | 172 |

The last build passed actual AVR linker checks and standalone hardware testing. Static SRAM excludes stack. The updated standalone ATmega168 and Arduino Nano also passed hardware regression testing. The updated Nano Arduino sketch reported 6062 bytes flash and 286 bytes global SRAM. The updated ATmega168 memory figures were not recorded separately.

### Static SRAM breakdown

The following measurements are from the linked native AVR smoke test at 16 MHz (172 bytes total):

| Component | Static SRAM (bytes) |
| --- | ---: |
| Common JAC TX core | 1 |
| Common JAC RX core (including 64-byte value buffer) | 83 |
| Shared protocol strings | 0 |
| **Common JAC client core subtotal** | **84** |
| Native UART driver (including 64-byte RX ring) | 68 |
| Demo application | 20 |
| **Complete native demo** | **172** |

The common core and supplied UART driver together use 152 bytes of static SRAM with the default buffer sizes. Shared protocol strings reside in flash; the AVR linker discards unused constants. The flash figures above describe the complete linked demo, not the library alone: unused functions and strings are removed at link time, and actual flash use depends on the application. Stack usage is additional and has not been measured.

## UART transport

The maintained common source is in `../common/`. Link the archive with `jac-uart.o`, or provide your own `jac_write` and `jac_read` implementations instead. Include `jac-client.h` and, for the supplied driver, `jac-uart.h`. Call `jac_uart_init()` once before enabling global interrupts (`sei()`). Poll `jac_poll()` frequently from foreground code; callbacks must not reenter the receiver. All JAC calls are foreground-only. The driver owns USART0 and its RX interrupt, not any timer. TX polls UDRE and writes directly to UDR0; RX uses an ISR and a ring. There is no TX software queue, flow control, or dynamic allocation. UART format is 8N1. avr-libc setbaud selects normal/double speed; at 16 MHz and 115200 actual baud is about 117647 (+2.12%). Default tolerance is 3 percent; verify communication with the actual clock and adapter.

`JAC_UART_RX_SIZE=64` reserves 64 bytes (63 usable slots), configurable to powers of two from 2 through 256. The common parser independently uses `JAC_RX_SIZE=64` bytes including NUL. A full ring or UART framing, parity or hardware overrun error clears queued input and discards bytes through a clean LF (the overflow byte itself may be LF). The driver then feeds a synthetic invalid byte and LF to the common parser, causing a `JAC_ERROR` callback and cancellation of provisional fields. Unread valid lines may be lost; repeated errors may coalesce. No callback runs in the ISR. Applications should poll regularly and keep interrupt latency low; loss recovery cannot guarantee delivery. The driver reserves four additional static bytes for ring indices and recovery state. No stack usage estimate has been verified on AVR.

## Demo

Connect the JAC console at 115200 8N1, no flow control. The demo probes DATETIME once per second until a complete reply, then draws the existing Arduino smoke test screen. The counter increments each second, the button resets it, and the switch controls PB5 (Nano D13, DIP pin 19). CONNECT restarts the DATETIME exchange and screen redraw without resetting the LED or counter. DISCONNECT suspends screen updates; the demo resumes DATETIME probing. Timer0 is configured for a 1 ms CTC interrupt and is owned by the demo only; the demo selects prescaler 64 or 256 at compile time, requiring an exact 1 ms tick and 1–256 timer counts. At 16 MHz it uses 64 and OCR0A=249; at 18.432 MHz it uses 256 and OCR0A=71. UART RX/TX are PD0/PD1 (DIP pins 2/3). A standalone target needs the appropriate clock, power, reset, decoupling and logic-level UART adapter; no RS-232 voltage levels. No fuse or ISP settings are changed by the build.

Both standalone processors retained application state across disconnect/reconnect in hardware testing.

## JAC Event Logger (jlog-avr)

See the [clock and activity logger example](examples/jlog-avr/README.md)
for DS3232N I²C, legacy SparkFun SPI display and explicit JAC wireless
time synchronization, day/night brightness scheduling, 12/24-hour display,
EEPROM configuration, independent clock operation and a physical button
logger with 202 retained timestamps, oldest-night eviction, Application Log
export and live-adjustable day/night PWM LED confirmation with temporary Auto/Day/Night override.
Update 10 also previews day/night display brightness live on modified S7S
firmware; see the example README for the stock-display compatibility setting.

## Optional native I²C/TWI master driver

The [TWI driver](TWI.md) modernizes Paul Duke's original 2011 interrupt-driven
driver for use in embedded applications, beginning with jlog-avr.
It is independent of the client library and builds separately with
`make twi-driver`; `make test-twi` runs its host simulation. The original
master/slave source remains untouched in the JAC 0.1 archive.

## Shared protocol values

```c
jac_addtext_P(0, PSTR("Heading"));
jac_size_P(JAC_LARGE);
jac_gravity_P(JAC_CENTER);
jac_send();
```

`JAC_CENTER` and the other symbolic values point directly into program memory.
Use `_P` variants for these values and `jac_value_is(value, JAC_ON)` for
received RAM strings. Do not call ordinary `strcmp` on a flash constant.
The common library archive now includes `jac-client-strings.o` alongside TX/RX.
`make check-strings` checks the linked ELF with `avr-nm`; it requires exactly
the six public constants used by this demo and rejects unused public constants,
selected duplicate/missing wire symbols, and shared strings in data/BSS.
`make test` also runs a host section-GC simulation, not an AVR flash measurement.

## Source distribution

Run `make package` here to regenerate `../../downloads/JACClient-AVR.zip`.
The ZIP preserves the repository-relative layout and includes the shared C core,
UART driver, demonstration, host tests, protocol specification, documentation and
MIT license. No Arduino runtime or repository checkout is required. See
[package quick start](PACKAGE.md). `make clean` removes staging/build output,
not the downloadable ZIP. The shared core is maintained only in `libraries/common`;
packaged copies are generated, not separately maintained.

Protocol draft 0.21 replaces SETMODE with SETTITLE. Use `jac_settitle_P(PSTR("My application"))` followed by `jac_send()` for flash-resident titles; navigation is exclusively operator-controlled. Rebuild the console and clients together.
