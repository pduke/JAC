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
