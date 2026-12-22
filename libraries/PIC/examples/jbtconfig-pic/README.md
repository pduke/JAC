# JAC Bluetooth configuration utility (jbtconfig-pic)

Standalone, bare-metal PIC18F27Q43 utility for preparing serial Bluetooth
modules for JAC, independent of the console and calculator. Default name
PIC27Q43; target UART 115200, 8N1. Change BT_NAME and BT_BAUD in config.h.
The supported HC-06 Linvor baud choices are 1200 through 460800; the
HC-06 parity/stop bits are not changed. Pairing PIN is never changed.

## Wiring and mode

Same PIC UART and supplies as jcalc-pic (RC4 pin 15 = RX from module TXD,
RC5 pin 16 = TX to module RXD, 3.3 V logic and shared ground).
For the marked JY-MCU carrier use 5 V on its VCC, not PIC VDD or signal
pins. Temporarily fit the original LED on RC7 pin 18 through 330 ohms to
ground (active high). Keep all jpic programming wires unchanged.

HC-06 Linvor: turn off or disconnect all Bluetooth connections and power
the board. No KEY connection is needed. HC-05: full AT mode, KEY high
at 3.3 V before power-on and held high for configuration. If the carrier
has no functional KEY input the utility cannot force it into AT mode.

Scans 9600, 38400, 115200, 19200, 57600, 4800, 2400, 1200, 230400 and
460800. Rates above 460800 are not supported by this preview.
Only writes after both attention and firmware/dialect identification
(Linvor version response, or HC-05 version plus OK). The Linvor branch
requires OKsetname and confirms AT and version at the new UART rate;
the final Bluetooth name must be checked by discovery, since Linvor
V1.5 does not provide name read-back. The HC-05 branch verifies role,
name and UART settings via AT queries in full AT mode. Unknown dialects
fail without configuration writes. Changes are attempted once per
reset, not continually retried. An error may leave an already accepted
name change in place; the utility is not transactional.

| LED | Meaning |
|---|---|
| Slow blink | Scanning UART rates |
| Fast blink | Recognized module; configuring |
| Solid on | Supported read-back and/or acknowledgement passed |
| Repeating double flash | Failed or unsupported module/mode |

Scan can take about a minute. Once complete, power-cycle the module
(remove KEY high if HC-05) into normal data mode. The name can be
verified in the console's Bluetooth discovery; no JAC connection is
expected from this utility itself.

## Build and program

```sh
cd ~/Documents/WebSites/gethub/JAC/libraries/PIC &&
make test-btconfig &&
make btconfig
```

Only after a successful build:

```sh
cd ~/Documents/WebSites/gethub/JAC/examples/jpic &&
make jpicdude &&
.build/host/jpicdude -P /dev/ttyACM0 --erase \
-w ../../libraries/PIC/.build/pic18f27q43-btconfig/jbtconfig-pic.hex
```

After success, remove the temporary LED if desired and load jcalc-pic
using its own README. Existing programmer firmware and fixed
configuration are not changed.

Host simulated module tests cover both dialects, successful scan, existing
baud, new baud without ACK, rejected name/baud, verification failures,
unknown devices and no response. Native build and physical module
verification: native XC8 compilation, 20-page programming and the
success LED were physically demonstrated on December 22. Discovery
name and jcalc Bluetooth communication were subsequently confirmed.
A complete power cycle (both Pico and Bluetooth supplies) was needed
after replacing the PWM heartbeat: PPS routing survives ordinary MCLR
reset on this device.
