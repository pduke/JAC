# jrlc — Phase 7 RC resistance experiment

First proof of concept, not a calibrated instrument. No range switching,
external amplifier, relay or new programmer firmware. Native PIC16F18446
firmware, shared JAC client, Compact protocol by default.

## Bench wiring

20-pin DIP, nominal 3.3 V supply and internal 32 MHz oscillator.
Keep existing ICSP and HC-05 115200 baud (pin 12 RB5 RX, pin 13 RB4 TX).
RC4 pin 6 drives the series circuit; RC3 pin 7 senses the capacitor:

```
pin 6 RC4 --- 1k --- OUT ---[ Rx ]--- RETURN ---+--- pin 7 RC3
                                               |
                                             100 nF (104)
                                               |
                                              GND
```

The two offboard leads are OUT and RETURN, not power rails.
Use only unpowered, isolated resistors; do not connect an external supply.
The 1k resistor limits the current even when OUT and RETURN are shorted.
No heartbeat is driven in this first experiment.

## Measurement

Drive RC4 low; verify the capacitor is discharged (12-bit ADC <= 8).
Arm SMT1 in time-of-flight mode; the RC4 pad rising edge starts timing,
and comparator 1 rising output captures time when the RC3 voltage
crosses the internal 5-bit DAC threshold (code 20, nominal 62.5% of VDD).
Comparator polarity is inverted because DAC is on its positive input.
The timer runs at Fosc/4, nominal 8 MHz, giving 125 ns per tick.
The GPIO drive returns low after every capture/error/disconnect.

t = -(Rx + 1000) * 100 nF * ln(1 - 20/32)
Rx = t / (100 nF * 0.980829253) - 1000 ohms

The result uses integer arithmetic, with a nominal scale of 1.2744 ohms
per tick and zero-clamping. This is resolution, not accuracy. Display raw
ticks, time in microseconds, initial ADC code and estimated ohms.
Charge timeout is 2 seconds, discharge timeout 8 seconds.
SMT counter is reset while disabled per the silicon errata.

Expected ideal readings (not measured):

| Rx | Charge time | SMT ticks |
|---:|---:|---:|
| short | 98.083 us | 785 |
| 1 kOhm | 196.166 us | 1569 |
| 10 kOhm | 1078.912 us | 8631 |
| 100 kOhm | 9906.375 us | 79251 |

Start with the short and 10 kOhm resistor, then try a few other values.
Record Fluke 179 readings and repeat each test several times before changing
the capacitor. Keep the fixed resistor and capacitor unchanged initially.
Open leads should time out (or fail the discharge check if residual charge
remains). The first milestone is consistent timing versus resistance.

The actual GPIO output resistance, comparator offset/delay, DAC error,
oscillator error, capacitor tolerance/leakage/voltage dependence, wiring
capacitance and the initial capacitor voltage can change the result.
Calibration, usable range, capacitance and inductance methods are later work.

## Build

From libraries/PIC:

```sh
make -f Makefile.jrlc test
make -f Makefile.jrlc OPT=-Os
```

Use the established XC8 and PIC16F1xxxx device pack (override XC8 and
PIC16_DFP if installed elsewhere). Output:
`.build/pic16f18446-jrlc-115200-1-Os/jrlc.hex`.

Program with existing jpic Update 27 and jpicdude. From examples/jpic:

```sh
time .build/host/jpicdude -p pic16f18446 -P /dev/ttyACM0 -w ../../libraries/PIC/.build/pic16f18446-jrlc-115200-1-Os/jrlc.hex --erase
```

Connect JAC Linux or Android to the existing HC-05 and press Measure 10.

## Verification

Host tests run against the real shared client in Compact and Verbose
modes with stubbed hardware. They exercise timing math, protocol,
discharge and charge timeouts, ADC errors, tick wrap and disconnect.
Target XC8/DFP are absent in the packaging environment; target compile
and physical SMT/comparator operation are not verified. No HEX or UF2
is included. Do not treat nominal values as calibrated measurements.

Reference: Microchip PIC16(L)F18426/46 data sheet DS40001985C (ADC,
DAC, comparator, PPS, SMT) and device silicon errata.
https://www.microchip.com/en-us/product/PIC16F18446

## Update 02 — ten-reading batch (2026-12-23)

The first physical test of Update 01 produced the following raw SMT ranges:
1 kOhm nominal (Fluke 983 ohms) 1600–1630, 10 kOhm nominal 8912–9111,
100 kOhm nominal 81134–81628, 1 MOhm nominal 832102–834314.
The protection resistor measured 986 ohms on the Fluke 179.
Initial ADC was zero in these tests. At 10 MOhm, the user reported a
longer measurement and initial ADC codes such as 2 and 8. No calibration
or hardware changes have been made.

Update 02 changes the Measure button to Measure 10. Each cycle checks
discharge independently using the unchanged ADC <= 8 criterion, captures
the same raw timer value and drives the output low. Rows appear on screen
and append to the JAC Application Log as comma-separated values:
number, nominal ohms, SMT ticks, charge time (us), initial ADC.
The final line reports arithmetic mean, minimum and maximum of the
individual nominal resistance estimates. A new batch clears only screen
results, not the client log. Repeated button presses during an active
batch are ignored. An error aborts the batch, preserves prior rows and
reports partial statistics; disconnect cancels the batch.

At 10 MOhm, ten charge/discharge cycles may take around a minute
or longer. Do not change the resistor while measuring.
Open leads, disconnected or high-leakage components may time out.
The per-cycle 8-second discharge and 2-second charge limits are unchanged.

Update 02 host tests passed in Compact and Verbose modes: exactly ten
captures and ten CSV log rows, statistics, repeat-button suppression,
partial failure, ADC/discharge/charge timeout, timer wrap and reconnect.
XC8/DFP remain unavailable in the packaging environment; target build
and physical operation of Update 02 must be checked on the bench.

## Update 03 — independent capacitor discharge (2026-12-23)

Update 02 was physically tested by the user. The unchanged capacitor and
986-ohm series protection resistor produced these ten-reading batches:

| Fluke reference | Mean raw ticks (all 10) | Minimum ticks | Maximum ticks | Mean nominal ohms |
|---:|---:|---:|---:|---:|
| short | 827.5 | 817 | 836 | 54 |
| 983 ohms | 1622.6 | 1603 | 1641 | 1068 |
| 10.00 kOhm | 8895.5 | 8825 | 9007 | 10337 |
| 97.8 kOhm | 79847.5 | 79644 | 80165 | 100758 |
| 1.021 MOhm | 830896.7 | 829607 | 834548 | 1057895 |
| 10.12 MOhm | 8301440.0 | 8291675 | 8342366 | 10578355 |

ADC was zero for the short, 983 ohms, and 10 kOhm batches; 1–3 for
97.8 kOhm. The first 1 MOhm and 10 MOhm readings started at ADC zero,
while subsequent readings started at 6–8 and 8 respectively. The
first measurement was about 0.5% higher at both high resistances.
The prior open-circuit discharge check could time out.

Update 03 wiring adds only a nominal 470-ohm (measured 460.2 ohms)
resistor between physical pin 5 RC5 and physical pin 7 RC3.
All prior wiring is unchanged. RC5 is output LOW during idle/discharge,
then high-impedance analog input during charging. Its output latch
is kept low and weak pull-up disabled; RC4 is driven LOW before
enabling the discharge path. RC3 remains the comparator/ADC input.

Every charge requires an ADC code of exactly zero. Five-second
discharge limits apply both before charge and after capture. The
existing two-second charge timeout is unchanged. Open test leads
can now discharge via RC5 and should fail during charging, not
during discharge. ADC failure or timeouts leave RC4 LOW and RC5
discharging. No charge calibration or nominal scale changes.

The ten-reading log adds drain us: elapsed microseconds from the
post-capture discharge command to observing zero on the ADC. The
firmware waits for that observation before reporting each reading.
A fresh zero check precedes each charge as well. The measurement is
software-observed at nominal 100-us ADC polling intervals plus ADC
acquisition/conversion time, not a 1-us-resolution measurement of
the physical RC transition. For 460.2 ohms and 100 nF, the nominal
time constant is 46 us; expect a few hundred microseconds to zero.
GPIO low-level voltage, ADC offset, and added RC5 input leakage
may affect measurements. A zero ADC reading is not proof of exact
zero volts.

Update 03 host tests passed (Compact and Verbose), including the
zero-only gate, discharge state sequencing, drain log timing,
ten readings, open/charge timeout, five-second discharge timeout,
ADC fault, partial results, timer wrap and disconnect.
Target compile/physical validation pending; XC8/DFP absent here.
Repeat open leads, short, 1 MOhm and 10 MOhm first to evaluate the
new discharge path and high-range behavior.

## Update 04 — forward capacitor conditioning (2026-12-23)

Update 03 physically tested: 10.00 kOhm nominal batch mean 10372 ohms,
8923.1 ticks, drain mean 572.5 us, ADC zero. At 10.07 MOhm on the
Fluke 179, mean 10477058 ohms, drain mean 679.8 us, ADC zero for all
ten readings. The first estimate was 10564974 ohms, versus mean
10467289.6 ohms for the remaining nine (first was 0.93% higher).
The remaining nine had 0.216% peak-to-peak resistance variation.
The first-reading discrepancy persisted despite fast discharge to
zero, motivating a trial of conditioning. Dielectric absorption,
settling, leakage and other effects remain possible; no cause proven.

No wiring change. In particular, the ceramic capacitor remains
connected to real ground, not RC6. Before each of the ten readings:

1. Disable SMT and make RC4 high impedance to eliminate the deliberate
   load through the unknown resistance during precharge.
2. Drive RC5 HIGH through the existing 460.2-ohm discharge resistor.
3. Hold for 5000 us (about 109 nominal RC time constants), then sample
   ADC; abort if the ADC reads below 4080 or conversion fails.
4. Drive RC5 and RC4 LOW; restore RC4 as an output. Wait for ADC zero,
   timing this precharge discharge with the same software polling as
   Update 03. Five-second discharge timeout unchanged.
5. Release RC5 to high impedance and perform the original timed charge.
6. Discharge to ADC zero immediately after capture, then report the row.

The precharge output is never active during measured charging.
The log appends two columns, pre ADC and pre drain us, after the
existing post-capture drain us column. The precharge and both
discharge periods exclude JAC reporting time. Drain times are
software-observed, not precision hardware captures. Keep charge
timeout, nominal ohm calculation, fixed components and batch size
unchanged to isolate the effect of conditioning. Update 03 remains
the comparison baseline. Reverse conditioning is not implemented.

Both host test modes passed: precharge dwell and near-full ADC gate,
zero-only discharge gate, ten completed conditioning/measurement
cycles, both discharge timings in log rows, open circuit timeout,
low precharge ADC, ADC faults, five-second drain timeout, partial
batch, timer wrap and disconnect during precharge or measurement.
XC8/DFP unavailable here; target build and physical operation not
verified. Repeat tests with the same 10 MOhm reference, including
first reading versus following nine.

## Update 05 — ADC-driven conditioning (2026-12-23)

Update 04 target compilation initially failed XC8 automatic allocation
of captured@buf (96 bytes); reduced it to 72 bytes, previously proven
in Update 03. The target then ran. The fixed five-ms precharge check
at 4080 rejected readings of 4079 and 4063; other readings reached
4095. Two successful samples had pre-drain times of 950 us. User
requested ADC-driven conditioning rather than a fixed dwell or a
relaxed threshold.

Update 05 polls every nominal 100 us during precharge and transitions
to discharge only on ADC 4095. If full scale is not observed in five
seconds, report failure and latest ADC code, leaving the sink enabled.
ADC zero remains required before timed charge and after capture. No
fixed precharge dwell; no change to wiring, charge timing or calibration.
Successful rows replace the constant pre ADC column with pre us
(elapsed software-observed microseconds to ADC 4095); pre drain us is
elapsed to ADC zero. The first ADC sample is taken no sooner than the
nominal 100-us polling interval. ADC acquisition/conversion and loop
timing contribute to these diagnostic intervals. Full-scale and zero
codes do not independently guarantee exact rail voltages. If ADC
offset prevents a rail code on a given board, this experiment can
time out intentionally; don't infer that the capacitor is defective.

Host tests passed in both Compact and Verbose modes with exact 4095
gate, exact zero gate, five-second precharge/drain timeouts, logged
precharge and discharge timing, wrap and disconnect. XC8 target build
and bench test still pending. Keep the 72-byte formatting buffer.

## Update 06 — practical single-result resistance meter (2026-12-23)

Update 05 physically tested successfully with full-scale precharge and
rapid discharge. Four further 10 MOhm batches showed the first reading
0.698%, 0.646%, 0.585%, and 0.885% higher than the means of readings
2–10. User restarted batch 3 immediately and waited at least 30 s for
batch 4. Across the four batches the 36 non-first readings averaged
10445582 ohms using nominal conversion. The batch means differed by
0.143% peak-to-peak. No cause proven; user chose a sacrificial measure
rather than pursuing timing or dielectric experiments for now.

Offline calibration uses the existing recorded data, only readings 2–9
of each batch (eight values). No new reference measurement requested.
The short and 97.8 kOhm measurements provide two points:

  N0 = 826.75 ticks (Update 02 short)
  K = 97800 / (79872.25 - 826.75) = 1.237262083 ohms/tick

Firmware uses 1.2373 ohms/tick and retains the fractional zero offset,
rounds to nearest ohm and clamps negative results to zero. The formula
is R = max(0, (N - 826.75) * 1.2373). Calculation uses 32-bit unsigned
arithmetic; split division/multiplication avoids overflow. No run-time
averaging is used. The two points were taken before fast discharge /
precharge hardware/firmware changes; this is a provisional bench
calibration, not a traceable accuracy specification.

| Fluke reference | Update | Mean ticks, readings 2–9 | Predicted R (unrounded K) | Error |
|---:|---:|---:|---:|---:|
| short | 02 | 826.750 | 0 | reference |
| 983 ohm | 02 | 1620.125 | 981.6 ohm | -0.14% |
| 10.00 kOhm | 03 | 8930.125 | 10026 ohm | +0.26% |
| 97.8 kOhm | 02 | 79872.250 | 97800 ohm | reference |
| 1.021 MOhm | 02 | 830459.750 | 1026473 ohm | +0.54% |
| 10.07 MOhm | 05 | 8199165.000 | 10143493 ohm | +0.73% |
| 10.07 MOhm | 05 | 8196708.250 | 10140453 ohm | +0.70% |
| 10.07 MOhm | 05 | 8190900.125 | 10133267 ohm | +0.63% |
| 10.07 MOhm | 05 | 8202334.625 | 10147415 ohm | +0.77% |

The four recent 10 MOhm batches use the latest reported Fluke 10.07 MOhm
reference, assumed unchanged. These predictions are from prior data,
not observed Update 06 results. Single readings may vary more than
averaged readings. Very small resistances remain limited by short-circuit
variation, GPIO effective series resistance and contact resistance.

Update 06 operational UI: one Measure button, large calibrated whole-ohm
result, status. Each press executes two complete Update 05 cycles.
Measurement 1 is logged but discarded; no average or displayed result
from warm-up. Measurement 2 alone determines the displayed reading.
Both raw rows and failure diagnostics go to Application Log. Any
failure leaves the result blank rather than displaying warm-up or stale
data. Conditioning, ADC gates, hardware timing and wiring unchanged.

Both host tests passed: calibration bounds/rounding, precisely two
cycles, warm-up not displayed, correct actual value displayed, failure
does not show stale or warm-up value, ADC gates, timeout, wrap and
reconnect. XC8/DFP unavailable here; target and bench test pending.

## Update 07 — nearest standard-value sorting bin (2026-12-23)

Update 06 physically tested successfully. Independent Fluke/jrlc
comparisons reported:
- 101.2 kOhm / 101.5 kOhm (rounded report), +0.30%.
- 470.00 kOhm / 472.34 kOhm, +0.50%.
- 21.72 kOhm / 21461, 21763, 21638 ohms, mean 21620.67 ohms
  (-0.46%); initially erroneous Fluke measurement made in-circuit
  was corrected by disconnecting the resistor.
- Shorted-lead actual measurements 9, 10, 6, 6 ohms (834, 835,
  832, 832 ticks; mean 833.25 ticks).
These validate practical sorting utility, not an instrument accuracy
specification. Disconnect unknown parts from other circuitry and power.

Update 07 adds a separate large "Nearest E24 bin" field under the
existing measured whole-ohm result. No change to calibration, hardware,
timed measurement, two-cycle operation, or logged diagnostics.
The E24 series spans 24 preferred values per decade; choose minimum
absolute resistance difference (lower candidate on exact tie).
Text is in ohms, kOhm or MOhm with one decimal digit when needed, e.g.
21638 ohms -> 22 kOhm, 472340 -> 470 kOhm, 9657 -> 10 kOhm.
The bin is a suggested sorting destination, not proof of original
nominal resistor value or tolerance; other E-series exist. Below
100 ohms don't suggest a bin because current short uncertainty is
significant; measured resistance still displays. On measurement
start or failure clear both fields. Warm-up never populates either.

Compact and Verbose host tests passed, including bin selection
across decades, tie handling, decimal formatting, low-range bin
suppression, warm-up discard and failure clearing. XC8/DFP still
unavailable in packaging environment; target/physical test pending.

## Update 08 — continuous resistor sorting

Add Start Auto / Stop Auto button alongside Measure. Manual mode remains
one warm-up plus one actual capture per press, with the same calibration
and nearest E24 bin. Auto repeatedly performs the same two-capture
cycle and waits a nominal 250 ms between completed cycles. On entry
clear old result; while refreshing, retain the last completed reading
and bin with explicit "last result" status. Completion updates both.
If the unknown is removed and charge times out (2 seconds), clear
both fields, show open/out of range and retry after the gap. Other
ADC/conditioning faults stop Auto and reset the button. Stop Auto
aborts a pending capture or condition immediately on receipt, drives
RC4 LOW and RC5 sinking, preserves the last completed result, and
returns to manual mode. Connect/disconnect resets to manual; no
automatic restart across connections.

Hold each resistor connected until a fresh completed result is seen;
changing during the timed charge can produce an invalid transient
reading. Open detection uses the normal charge timeout, not immediate
contact detection. A component inserted mid-open warm-up will be
followed by an actual cycle; the next complete pair corrects any
mid-measurement transient. Logs retain both raw readings per cycle
and timeout entries, so Auto generates more diagnostic traffic; the
JAC client manages its log retention. No hardware or calibration
changes. Only the PIC application needs rebuilding/reprogramming.

Compact and Verbose host tests passed including manual regression,
auto repeat gap, hold result while refreshing, open timeout/retry,
stop during active capture, fault stop, disconnect/reconnect,
calibrated result and bin. XC8/DFP unavailable in packaging
environment; target compilation and physical verification pending.
