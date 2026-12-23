# JAC native PIC client — development preview

December 22, 2026. First target: PIC18F27Q43, native C with MPLAB XC8
4.00 and PIC18F-Q DFP 1.31.492. No Arduino or generated MCC framework.
The allocation-free shared JAC client is reused unchanged. The native
platform supplies interrupt-driven UART receive, blocking UART transmit,
and a microsecond timer. No application heartbeat LED is required. The first
application is [jcalc-pic](examples/jcalc-pic/README.md). PIC16 and PIC24
support, further hardware regression testing and distribution packaging
remain future work. The first PIC18 calculator is physically demonstrated
over Bluetooth Classic SPP with the Android console. No production package is changed by this preview.

The separate [jbtconfig-pic](examples/jbtconfig-pic/README.md) utility
prepares recognized HC-06 Linvor and HC-05 modules without an external
serial adapter. It probes UART rates and verifies configuration before
showing a success LED. Host simulation, native compilation, programming
and the physical success LED passed. Bluetooth name discovery and
calculator communication were subsequently confirmed. It is not linked into the calculator.

<!-- PIC24 hardware acceptance 2026-12-22 -->
## PIC24FJ64GA002 hardware-tested calculator

The PIC24FJ64GA002 port is no longer a compile-only preview. The
calculator, Info and 50-digit Easy as π screens were demonstrated on
Android over an external HC-05. The 50-digit result is 23,662 us
(23.662 ms), nominal 32 MHz Fosc / 16 MHz instruction clock, Timer1
at 2 MHz, 32-bit software float/double, 382-byte spigot workspace.
XC16 v2.10 free edition, -O1; no paid optimization license.
The PIC16 preview does not have a hardware benchmark.

See the PIC24 hardware notes for wiring, build and programming.

[PIC24 hardware notes](PIC24-PREVIEW.md)

<!-- PIC-BENCHMARK-FINAL:BEGIN -->
## Physical benchmark status

PIC18 and PIC24 full calculators and PIC16 standalone integer π are
hardware-tested using Bluetooth Classic SPP at 115200 baud. See
[benchmark and memory results](../../docs/PIC-Benchmarks.md).
<!-- PIC-BENCHMARK-FINAL:END -->
