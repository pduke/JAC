# Easy as pi — PIC16F18446 standalone benchmark

This target is intentionally separate from the calculator feasibility
build. It includes the existing jcalc-pic/benchmark-pi.h directly
(identical algorithm, 16-bit work array, 10/25/50 decimal places,
382 bytes maximum workspace). The scientific calculator and its
floating-point libraries are not linked. It uses the existing JAC
client for the same benchmark screen and datetime/reconnect protocol.
The elapsed timer interval contains only pi_compute, as in jcalc.
Timing formatting is integer-only and occurs after the measurement.

Physical PIC pins: RB5 pin 12 RX from HC-05 TXD; RB4 pin 13 TX
to HC-05 RXD; common ground. 3.3V logic. The HC-05 must be in
normal data mode at 115200 baud. PIC supply remains 3.3V.
RA2 pin 17 and RC0 pin 16 are both driven low to leave the LED off.
Neither ICSP pin is used by the application.

The approved heartbeat configuration is retained. HFINTOSC is
set to 32 MHz (8 MHz instruction clock); Timer0 counts at nominal
1 MHz from Fosc/4 divided by 8, with a software overflow epoch.
EUSART1 uses BRGH and BRG16. Actual timing is nominal oscillator
timing, not calibrated. No Bluetooth traffic or formatting is
included deliberately in the measured interval.

From libraries/PIC:

    make -f Makefile.pi16 test
    make -f Makefile.pi16 OPT=-Os

Then from examples/jpic, using the working programmer Update 26 or later:

    time .build/host/jpicdude -p pic16f18446 -P /dev/ttyACM0 \
        -w ../../libraries/PIC/.build/pic16f18446-pi-115200-1-Os/jpi-pic16.hex --erase

The erase is program flash only, replacing the heartbeat. Connect
with the Linux or Android JAC console via the paired Bluetooth
module. Run 10, 25 and 50 digits. Save the compiler memory summary
and benchmark results. Use the same optimizer option recorded for
the comparison; if trying another optimizer, record separately.

Both compact and verbose host tests pass, including numerical
results, timing formatting, 32-bit timer wrap and reconnect.
XC8 compilation, hardware UART and nominal timer operation were demonstrated.

<!-- PIC-BENCHMARK-FINAL:BEGIN -->
## Physical acceptance — December 23, 2026

XC8 -Os; 32 MHz nominal, 1 MHz Timer0. Android Easy as π displayed
the correct 50-place result in 741,124 µs. Normal --erase programming
verified 4,176 nonblank words across 131 rows in 1.628 s, including
configuration verification. No full scientific calculator is linked.
[Full PIC comparison](../../../../docs/PIC-Benchmarks.md).
<!-- PIC-BENCHMARK-FINAL:END -->
