# JACClient — Arduino (JAC 1.0)

The Arduino metadata version `1.0.0` represents JAC release 1.0.

JACClient allows an Arduino application to construct and operate a JAC Console
interface without writing JSON directly.

## Installing the library for regular Arduino use

Download [`JACClient-Arduino.zip`](../../downloads/JACClient-Arduino.zip) from the JAC repository. This is the generated Arduino library ZIP, not a repository source ZIP or an incremental developer update.

1. Open Arduino IDE.
2. Select **Sketch > Include Library > Add .ZIP Library** and select `JACClient-Arduino.zip`.
3. Open **File > Examples > JACClient > jsmoke-arduino**.
4. Select the appropriate board, processor/bootloader and serial port under Tools.
5. Disconnect JAC Console from the port, then compile and upload the sketch.
6. Open JAC Console, select the device, and connect at 115200 baud, 8N1, no flow control, **Compact JSON**.

Your sketches can include the library with `#include <JACClient.h>`.
No Git checkout, Makefile, Arduino CLI configuration or symbolic links are
required for regular IDE use. The ZIP installs on the development computer;
the sketch and the required library code are compiled and uploaded to the board.
For an older ATmega328P Nano, select **Arduino Nano** and
**ATmega328P (Old Bootloader)** in the IDE's Tools menu.

## Developing JACClient (Linux)

We use Arduino CLI and Makefiles rather than Arduino IDE to develop JACClient.
The sole maintained common C sources (`jac-client-tx.c`, `jac-client-rx.c`, `jac-client-strings.c`, and their headers) are in `../common`. The adapter is
`JACClient.cpp` and `JACClient.h`. The Makefile stages an Arduino-compatible
library under ignored `.build/` for compilation and distribution. No sketchbook
installation or symbolic links are required. Do not edit generated files.

### Arduino CLI setup

If `arduino-cli version` works, use the existing installation. Arduino IDE 2
also bundles the CLI. On Linux, locate it if necessary:

```sh
find "$HOME" -type f -name arduino-cli 2>/dev/null
```

For example, on a machine with Arduino IDE 2.2.1 extracted into the home directory:

```sh
echo 'export PATH="$PATH:$HOME/arduino-ide_2.2.1_Linux_64bit/resources/app/lib/backend/resources"' >> ~/.bashrc
source ~/.bashrc
```

Adjust the directory for your own installation; add it only once. If Arduino IDE
is upgraded or moved, update the PATH entry. Alternatively install Arduino CLI
independently using https://arduino.github.io/arduino-cli/latest/installation/.

Check the installation and existing board support:

```sh
arduino-cli version
arduino-cli core list
arduino-cli board list
```

If Arduino AVR Boards is missing:

```sh
arduino-cli core update-index
arduino-cli core install arduino:avr
```

### Build, test and upload

From the JAC repository root:

```sh
cd libraries/Arduino
make test
make
```

`make` defaults to the Arduino Uno (`arduino:avr:uno`). Use the actual port
reported by `arduino-cli board list` or Linux device discovery. Disconnect JAC
Console before uploading so it does not compete for the serial port.

```sh
# Standard Uno (example port)
make upload PORT=/dev/ttyACM0

# Older Nano with ATmega328P and old bootloader (tested)
make upload FQBN=arduino:avr:nano:cpu=atmega328old PORT=/dev/ttyUSB0
```

The old Nano bootloader uploads at 57600 baud; the standard Uno uploads at
115200 baud. This does not change the smoke test's application serial rate,
which is 115200 baud on both boards. An FTDI interface can appear as `/dev/ttyUSB0`
without automatic board identification. Select the correct FQBN explicitly.
If the board does not appear, check the USB data cable and Linux device detection.

Other Makefile targets:

- `make test` runs the Linux host simulation without Arduino CLI.
- `make size` rebuilds and reports board memory usage through Arduino CLI (pass
  the same `FQBN` override as for upload when needed).
- `make package` generates the distributable library ZIP.
- `make clean` removes temporary build output and preserves downloads.

### Creating a distribution ZIP

From `libraries/Arduino`:

```sh
make clean
make package
```

The resulting `../../downloads/JACClient-Arduino.zip` contains a top-level `JACClient/` directory
with `library.properties`, `src/` (including generated copies of the common C
sources and Arduino adapter), and `examples/`. This finished ZIP is tracked in Git and directly downloadable. No GitHub Releases step is required. Regenerate it after client changes and commit it with the source. Do not publish the internal incremental development ZIPs as Arduino libraries. The staged source files are not maintained separately or committed to Git.

## Hardware validation

The host simulation passed. Arduino CLI 0.34.0 with Arduino AVR Boards 1.8.6
successfully compiled jsmoke-arduino for the Uno: 5,708 bytes flash and 294
bytes global SRAM. The older ATmega328P Nano also compiled (294 bytes global
SRAM), uploaded and passed the physical console smoke test using its old
bootloader. The counter increments once per second, the reset button resets it,
and the switch controls the onboard LED. These figures include the application
and Arduino runtime, not just the library, and exclude temporary stack usage.
The Uno has not yet been physically tested in this development increment.

`jac_begin(Serial)` attaches an existing Stream after configuring Serial.
One stream is supported; reads are nonblocking, writes may block for buffer
space. Do not call from interrupts. `jac_end()` detaches. AVR `F()` overloads
read program memory. No XON/XOFF is implemented by this adapter. The sketch
probes DATETIME until a validated response arrives. CONNECT restarts that exchange and redraws the current values; DISCONNECT suspends screen updates. Other transports may need application-specific reconnection handling.

Host simulation alone does not measure AVR memory or exercise real Arduino hardware.

## Shared protocol values

```cpp
jac_addtext(0, F("Heading"));
jac_size(JAC_LARGE);
jac_gravity(JAC_CENTER);
jac_send();
```

The symbolic values are shared with the native C API. On AVR Arduino the
adapter selects the flash-string overload, so `F("CENTER")` is not needed for
predefined protocol values. Keep using `F()` for other constant application
strings as appropriate. Use `jac_value_is(value, JAC_ON)` to compare received
RAM strings with predefined values; ordinary `strcmp` is not appropriate for
AVR flash strings. The portable core supplies the single definitions; no
runtime string table or lookup is required. `make test-avr-api` exercises the
AVR overloads with host mocks, using the native AVR test flash shim.


## Compact JSON

The Arduino distribution and repository CLI build use Compact by default.
To use Verbose in the Arduino IDE, open the installed library file
`JACClient/src/jac-client-keywords.h` (typically under
`~/Arduino/libraries/`) with a text editor. Near the top, change:

```c
#define JAC_CLIENT_COMPACT 1
```

Use 0 for Verbose or 1 for Compact. Save, recompile and upload the sketch;
then select the matching JSON mode in the console. This setting affects all
sketches compiled against that installed copy of the library. The header is
the only supported place to select the mode. Do not define it in a sketch or
compiler flag: outside definitions are rejected. Reinstalling the distributed
library ZIP restores Compact (1). Use `JAC_*` constants for protocol enumeration
values, not literal strings.

## Scientific calculator example

The standalone `examples/jcalc-arduino` sketch targets the Arduino Uno and
classic ATmega328P Nano, Raspberry Pi Pico 2 W and original ESP32. The default
application baud is 115200 for AVR and nominal USB CDC, and 921600 for ESP32. The Nano
passed physical testing in Verbose JSON at 115200 baud and, with the draft 0.21
distribution, in Compact JSON at 1000000 baud on December 15, 2026. The latter
used the standard Arduino IDE, no compiler flags and the original 64-byte
serial RX buffer. A 2000000-baud experiment was unsuccessful; do not modify the
Arduino core for normal JAC operation. Uno hardware testing remains open.
Pico 2 W and ESP32 both passed physical calculator demonstrations on December
16, 2026. Pico USB reconnection passed; ESP32 USB-UART reconnection generally
worked with one observed failure. Wireless calculator tests are deferred until
after 1.0.
See [Calculator README](examples/jcalc-arduino/README.md) for the results.
For repository development, select it using `make EXAMPLE=jcalc-arduino`.
The existing jsmoke-arduino remains the default example. Both examples
are included in the generated Arduino library ZIP.

For protocol draft 0.21, install the regenerated ZIP and rebuild sketches. Use `jac_settitle(F("My application"))` and `jac_send()` to set the console title; navigation is exclusively operator-controlled.
