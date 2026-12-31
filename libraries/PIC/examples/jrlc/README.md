# JRLC – two-terminal component tester

Engineering prototype jrlc-28, December 30, 2026. This replaces the
previous RC-timing resistance design. Resistance is the first bench
validation; a first manual capacitance experiment is included. Inductance
and automatic component identification are not implemented yet.

## Attribution and scope

The measurement network is inspired by the AVR TransistorTester originally
developed by Markus Frejek and developed further by Karl-Heinz Kübbeler.
Their original design uses three identical test points, each with a direct
ADC/GPIO connection and two selectable resistors, approximately 680 ohms and
470 kohms. See the [original project](https://www.mikrocontroller.net/articles/AVR_Transistortester)
and [engineering manual, version 1.13k](https://raw.githubusercontent.com/Mikrocontroller-net/transistortester/master/Doku/trunk/pdftex/english/ttester.pdf).
This prototype uses two test points and independently written resistance
measurement code, not a port of the original firmware. Any subsequent
reuse of upstream firmware must preserve its applicable license and notices.

## Hardware (Paul's breadboard)

PIC16F18446 20-pin PDIP, nominal 3.3 V supply and internal 32 MHz oscillator.
Actual reference resistors measured on a Fluke 179:

| Physical pin | GPIO | Connection |
|---|---|---|
| 5 | RC5 | 467.9 kohms to TP1 |
| 6 | RC4 | 673 ohms to TP1 |
| 7 | RC3 | Direct to TP1 |
| 8 | RC6 | 673 ohms to TP2 |
| 9 | RC7 | 468.8 kohms to TP2 |
| 14 | RC2 | Direct to TP2 |
| 12 | RB5 | EUSART1 RX, HC-05 TX |
| 13 | RB4 | EUSART1 TX, HC-05 RX |
| 17 | RA2 | Activity LED through resistor to real GND |
| 1, 20 | VDD, VSS | 3.3 V, GND |
| 4, 18, 19 | MCLR, ICSPCLK, ICSPDAT | Existing jpic ICSP connections |

No old RC capacitors or range resistors remain installed. TP1 and TP2 are
not power rails.

**For this prototype, connect only unpowered, out-of-circuit resistors or
fully discharged small nonpolar capacitors in capacitance mode. A known
10 uF tantalum is also suitable only with a verified voltage rating of at
least 6.3 V and its positive lead at TP1. Never use resistance or continuous
resistance mode on polarized capacitors.**
The direct test inputs do not have overvoltage protection. Do not connect
charged capacitors, inductors, powered circuits or external voltage sources.
Use the Fluke to verify the capacitor is discharged before inserting it.
Stop continuous resistance mode before connecting a capacitor.
The initial low-voltage check is not hardware protection. Keep the DUT
disconnected during programming and while the old firmware is present.

## Method

Both terminals are first pulled low through their 673-ohm resistors.
Firmware checks their ADC voltage, then releases both pins and switches
one direct terminal low. The opposite terminal is driven only through one
range resistor. The direct high-side terminal remains an ADC input.
The ADC samples the actual source GPIO pad, TP high and TP low. Calculation:

    R = Rref * (ADC_high - ADC_low) / (ADC_source - ADC_high)

The common ADC reference cancels. The GPIO source and sink voltage drops
are measured rather than assuming ideal logic levels. The source returns
low through the range resistor before GPIOs are released. Firmware starts
with 673 ohms and uses the high range if needed; it measures both polarities
but displays the forward result only, without averaging. The log reports
raw 12-bit ADC codes and each direction's computed resistance. Results show tenths of an ohm below 100 ohms on the low range, otherwise
integer ohms, with a nearest E24 bin from 1 ohm. Continuous mode and
optional ADC trace diagnostics are available.

Bench results below characterize the tested resistors, not a guaranteed
accuracy specification. High-impedance ADC settling remains unverified. ADC quantization and leakage can limit the ends of the
range. Do not assume the original AVR published specifications apply.

## Build and first tests

From the existing repository root:

    cd ~/Documents/WebSites/gethub/JAC
    cd libraries/PIC
    make -f Makefile.jrlc test && make -f Makefile.jrlc OPT=-Os
    cd ../../examples/jpic
    .build/host/jpicdude -p pic16f18446 -P /dev/ttyACM0 -w ../../libraries/PIC/.build/pic16f18446-jrlc-115200-1-Os/jrlc.hex --erase

Disconnect the unknown while flashing. The Pico programmer already works;
no UF2 update is needed. Connect JAC via Bluetooth Compact mode, and press
Measure. Start with open, short, then a known resistor around 1k, then 10k,
100k, 1M. Copy the Application Log and Fluke readings. Do not commit until
hardware build and tests succeed.

Host tests cover calculation, short/open mock, autorange, error, Compact/
Verbose client handshakes and disconnect. See the revision-specific
bench results below; the latest user interface still needs target validation.

## Bench results and jrlc-17 ADC diagnostic

jrlc-16 successfully built, flashed and connected on the actual breadboard.
Short: forward ADC 3871/96/94 (0 ohms rounded), reverse 3871/96/93
(1 ohm rounded). A Fluke-measured 984-ohm resistor returned 951–1015 ohms
across 16 forward/reverse measurements. The source ADC varied from 3952
to 4015 counts; the high terminal 2367 to 2399; the low terminal 38 to 40.
Direction was not consistently associated with the error.

jrlc-17 changes acquisition only: keep the same FRC ADC clock, range,
wiring, reference, acquisition delay and drive polarity. Record ten
individual conversions on each of source, high, low, selecting the
ADC channel once per group, without changing the excitation until all
30 conversions complete. Report raw groups after releasing the drive.
Use sample 0 from each group for the existing resistance result; no
averaging, filtering or calibration changes. This diagnostic distinguishes
within-channel variability from variation after channel changes; it does
not establish the root cause by itself. Compact and Verbose host tests
include the raw log content and confirm the displayed result still uses
the first samples. Target build and physical trace pending.

## jrlc-18 — change only ADC clock

With a 10 uF capacitor added to the power bus and the same 984-ohm resistor,
jrlc-17 FRC traces still showed source 3944–4015, high 2364–2407 and low
38–40. The issue persists within fixed-channel groups. Retain the capacitor
and unchanged wiring. Select the Fosc-derived ADC clock (ADCON0=0x84,
ADCLK=31, nominal Fosc/64 = 500 kHz, 2 us TAD), including timeout recovery.
Keep 150 us software acquisition, the same test timings, three groups of
ten conversions, and first-sample-only calculation. This isolates clock
selection as a firmware experiment; no averaging or calibration.

## jrlc-19 — isolated internal ADC test

jrlc-18 on hardware, same 984-ohm DUT and 10 uF bus capacitor: source
3940–4023, high 2367–2399, low 39–41. Fosc/64 did not eliminate the
variation. Add a separate ADC reference test button. With every test
GPIO high-Z, activity LED on, and no external component required, read
ten samples each of FVR ADC buffer 1 at 1.024 V and 2.048 V (ADPCH=0x3e),
and internal analog ground (ADPCH=0x3b). FVR gain selection is explicitly
settled for 5 ms before sampling; compare to DS40001985B sections 30.4.1
and 32.8.11. ADC AVDD/AVSS reference, Fosc/64 and acquisition delay
unchanged. Disable FVR at completion. Log raw counts; no averaging.
At exactly 3.3 V, nominal readings are approximately 1271, 2542 and 0;
absolute FVR tolerance and actual supply voltage affect these values.
Repeatability, rather than absolute counts, is the objective.
Host tests now also exercise the new button, trace output and error case;
target build and bench data pending.

## jrlc-20 — low resistance display and regulated supply result

Bench hardware now uses the LD1086V33 linear regulator powered from Pico
USB VBUS (physical pin 40), isolated from Pico's 3.3 V output, common
ground, 10 uF input/output capacitors and PIC local decoupling. Internal
reference spreads improved from 25/52 counts to 16/26 counts (1.024/2.048 V).
With the 984-ohm resistor, ten actual first-sample readings were 981–983
ohms (982.5 ohms mean, -0.15% versus Fluke). Raw source 3991–3995, high
2384–2388, low 39–41. The 4.6-ohm resistor returned 4 ohms rounded in all
six first-sample readings. Example raw 3852/117/93 implies 4.32 ohms,
and 3849/117/94 implies 4.15 ohms, before rounding. One ADC count of DUT
voltage represents about 0.18 ohms in this test.

jrlc-20 displays the correctly rounded tenth of an ohm below 100 ohms
on the 673-ohm range, in the app and CSV diagnostic. Other values remain
integer ohms. No acquisition changes, averaging, new calibration, or
E24 bin behavior change. Display precision is not accuracy. Verify a
new short reading with the linear supply before considering a zero offset.
Host tests replay bench-like low-ohm samples and verify exact decimal
formatting plus previous integer and open-range behavior.

## jrlc-21 — zero correction

With the linear regulator, jrlc-20 returned 4.1–4.3 ohms on the
Fluke-measured 4.6-ohm resistor. The Fluke reads 0.0 ohms shorted;
JRLC reads 0.4 ohms shorted. Apply a fixed, provisional 0.4-ohm
subtraction on the 673-ohm range in both directions, before display
rounding, with saturation at zero. The 470-kohm range is unchanged.
Raw ADC values remain in the log; the resistance column is corrected.
This is a zero adjustment only, not a two-point gain calibration.
It will reduce the previous 4.1–4.3-ohm readings to 3.7–3.9 ohms,
increasing the discrepancy against the Fluke on that resistor.
No averaging or wiring changes. Recheck the short, the 4.6-ohm
resistor and the 984-ohm resistor before accepting the adjustment.

## jrlc-22 — resistance sorting interface

Physical tests of jrlc-21, LD1086V33 supply, no averaging:

| Fluke 179 | JRLC | Observations |
|---|---|---|
| Short (0.0 ohms) | 0.0–0.1 ohm | 18 results; 13 zero, 5 at 0.1 |
| 99.4 kohms | 99.674–100.185 kohms | 6 results, maximum deviation 0.79% |
| 1.020 Mohms | 1.017064–1.029457 Mohms | 6 results, maximum deviation 0.93% |
| 9.89 Mohms | 9.964548–10.821007 Mohms | 6 results, +0.75% to +9.41%; high range usable for broad sorting |
| Open | Open/range | 3 runs, both high-range polarities correctly rejected |

The earlier 4.6-ohm and 984-ohm measurements were taken before the
zero adjustment. Post-adjustment accuracy at those two values has not
yet been verified. High-range measurements use the measured reference
resistors without further calibration. At 10 Mohms the small ADC drop
across the reference makes the result sensitive to even a few counts;
no claim of precision at that end of the range.

jrlc-22 makes no changes to GPIO assignments, ADC timing, sampling,
ratio arithmetic, zero adjustment, or automatic resistance range.
The Measure button logs the first ADC values and each polarity's result.
Measure + ADC trace adds all ten raw samples per channel. ADC reference
test remains available. Continuous mode starts immediately and begins
each subsequent measurement 500 ms after completion of the previous one,
keeps the display stable between readings, and logs one concise line per
valid result. An open/fault clears the display and updates the status
only on a state change. Repeated open readings do not flood the log.
Stop Continuous and protocol disconnect stop further cycles. Manual and
diagnostic buttons are ignored while continuous mode is active; stop it
first. A cycle completes before the next incoming action is processed.
Nearest E24 bin uses the calibrated tenths below 100 ohms, includes
1.0–9.1-ohm preferred values, and uses readable ohms/kOhm/MOhm labels.
Below 1 ohm, display the reading without a suggested bin; the ADC cannot
reliably distinguish closely spaced preferred values there. E24 bins are
suggestions, not component identification guarantees.

Host tests cover manual/trace actions, fractional bin selection,
short/open/fault, high range, continuous start/stop and cadence,
open recovery, unchanged steady status, and disconnect. Both Compact and
Verbose host tests passed. The PIC target build and continuous-mode
bench test also succeeded on December 29, 2026.

### Continuous-mode bench results

Several resistors were exchanged while continuous measurement was running.
The following are observed clusters from the log, not independent Fluke
references or specified accuracy limits. All values are in ohms.

| Cluster | Observed readings (both directions) |
|---|---|
| Around 100k | 90065–101705, including occasional outliers |
| Around 970 | 968–973 |
| Around 997 | 995–998 |
| Around 33 | 32.7–33.7, after a 54.5/79.8 pair |
| Around 980 | 977–986; settled readings mostly 979–982 |
| Around 22k | 21560–22061 after two initial less-consistent pairs |
| Around 461 | 461–462 |
| Around 994 | 992–995 |

The log includes some mismatched pairs (e.g. 90065/99506,
54.5/79.8, 23281/21315). They may be caused by changing components or
contact during a measurement, or by ADC/settling variability. The cause
was not isolated. The current firmware does not reject those readings,
and an incorrect bin may be displayed briefly. Consider a future
forward/reverse agreement check, without averaging, if it proves useful.

The continuous acquisition and reporting behavior was demonstrated
on real hardware; the measurement method and firmware are unchanged
by this documentation update. Capacitance and inductance are still
unimplemented. Only unpowered out-of-circuit resistors should be tested.

## jrlc-23 — first capacitance bench test (December 30, 2026)

No wiring changes. Keep the LD1086V33 supply and current reference
resistors. Resistance measurement, ADC timing and calibration are unchanged.
Use a known, fully discharged, out-of-circuit 100 nF nonpolar ceramic
capacitor (104) with its value independently measured by the Fluke 179.
Do not yet test electrolytics, inductors, or charged components.

The separate Measure capacitance button is a manual experiment; stop
continuous resistance mode before connecting the capacitor. TP1 is the
positive charge node and TP2 the return. Initially discharge through
the two 673-ohm paths and confirm both ADC values <= 4. Then hold TP2
(pin 14 / RC2) low and drive TP1 from pin 5 (RC5) through 467900 ohms.
The existing comparator configuration (DAC code 20 on a 5-bit DAC,
AVDD/AVSS reference, comparator negative input RC3) makes a rising
threshold at 20/32 of VDD. The SMT time-of-flight capture is armed
before RC5 rises, using RC5 as window via PPS and C1OUT as signal,
nominal 8 MHz. Same peripheral configuration as the previous physically
tested RC timing experiment. ADC is not polled during the timed charge.

    t = -R*C*ln(1 - 20/32) = 0.980829253 * R*C
    C(pF) = ticks * 0.2723726886  (R=467900 ohms, 8 MHz)

Expected for ideal 100 nF: 367144 ticks / 45.893 ms.
The provisional integer coefficient is 2724/10000 pF per tick, evaluated
without 32-bit overflow. No calibration for capacitor fixture parasitics,
comparator offset, DAC tolerance, oscillator frequency or residual charge
has yet been applied. Display estimates in nF; log raw ticks, initial ADC,
post-capture ADC and drain ADC, and calculated pF. The post-capture ADC
is read after the timed event and is not itself the threshold measurement.

The 24-bit SMT bounds capture to about 2.097 s; a separate 2.2 s software
timeout handles missing capture. After capture or timeout, disable charge,
retain the TP2 ground during discharge through TP1's 673-ohm resistor,
verify both nodes low, then release all test pins and restore ADC pin
configuration. The pre/post-discharge check has its own 1 s deadline.
If discharge fails, disconnect only after safely verifying capacitor
voltage; the software check is not hardware overvoltage protection.

Start with repeated 104 readings and a bare-fixture measurement for
parasitic baseline. No automatic capacitance range selection, open/short
classification, bin identification, averaging or continuous capacitance
mode yet. The high range is not appropriate for measuring large caps.
Host tests check conversion arithmetic, overflow bounds, separate C
action, timeout/fault reporting and resistance regression in both
protocols. The XC8 build and physical capacitance test are pending.

## jrlc-24 — inconsistent pF report

First physical capacitance test, Fluke 103 nF ceramic, reversed between
readings. Capture and discharge worked. Raw readings from jrlc-23:

| SMT ticks | Post-capture ADC | Reported pF | Expected pF with old coefficient |
|---:|---:|---:|---:|
| 392617 | 2562 | 107935 | 106949 |
| 397793 | 2561 | 107935 | 108359 |

Both reported pF readings were identical despite different capture values.
Host calculation was correct; the target cause is not established. Change
only foreground arithmetic/reporting: capture and derived pF are saved
separately in static volatile snapshots before any logging, and the
conversion uses a Q16 coefficient 17850/65536 (0.2723693848 pF per tick).
Split at 16 bits, multiply and shift rather than divide. It agrees with
the theoretical coefficient to about 0.0012%, and cannot overflow for
valid 24-bit inputs.

Replay the two actual captured values in host tests, including display and
log output: 106937 pF and 108347 pF, respectively. No acquisition, range,
hardware, timing or calibration changes. The raw estimates are about
3.8% and 5.2% above the Fluke reference; repeatability and absolute error
need measurement after the reporting discrepancy is resolved. Compact and
Verbose tests passed; XC8 build and repeat measurement pending.

## jrlc-25 — second capacitance range (manual comparison)

Physical jrlc-24 tests, all on 467.9 kohms and without calibration:

| Fluke 179 | JRLC pF (in measurement order) |
|---|---|
| 103 nF | 106160, 105485, 105301, 105336, 105320 |
| Empty fixture | 42, 42, 42, 41 |
| 11 nF | 10572, 10467, 10481, 10471, 10444 |
| 914 nF (105 nominal) | 1145657, 1038486, 1029725, 1024108, 1024070, 1024023 |

The inconsistent arithmetic report in jrlc-23 is resolved in these tests.
The 914 nF component settles at approximately 1.024 uF, about 12% above
the Fluke reference. The large first-sample excursion and slow convergence
also warrant investigation. Neither a gain calibration nor open-fixture
subtraction has been applied. The Fluke 179's capacitance resolution is
1 nF and its best specified accuracy is +/- (1.2% + 2 counts); see
https://www.fluke.com/en-us/product/electrical-testing/digital-multimeters/fluke-179.
Accuracy at small capacitances is not established by this meter comparison.

Add two manual buttons, C: 680 ohms (measured 673 ohms) and C: 470k
ohms (measured 467900 ohms). Same forward topology, threshold, discharge
checks and SMT capture; select source RC4 or RC5 via PPS and restore
the pin's analog configuration after capture. No hardware or resistance
mode changes. The low-range uncorrected coefficient is 189.3657964 pF/tick
(integer 189 plus Q16 fractional 23973/65536). All valid 24-bit results
fit in uint32_t. Expected ideal 914 nF low-range capture ~4827 ticks
(~603 us). Source/sink GPIO resistance and the nonzero return voltage
can affect the low-range timing; it is intentionally not yet corrected.
The post-capture ADC occurs after the conversion acquisition delay and
will be further above the threshold on the fast range; it is not the
captured threshold voltage.

Use the same discharged nonpolar 105 capacitor, compare multiple low
and high charge captures without changing any wiring. No averaging,
conditioning, automatic range, or calibration changes. Compact and
Verbose host tests passed, including low-range selection, arithmetic
bounds, and resistance regression. XC8 and bench tests of this revision
pending.

## jrlc-26 — ADC-gated capacitor conditioning

jrlc-25 physical comparison of the same nonpolar 105 capacitor
(Fluke initially 914 nF), without moving it between JRLC ranges:

- 673 ohms: 1042269, 1034505, 1033369, 1033369, 1032990 pF.
- 467900 ohms: 1016742, 1009522, 1007575, 1004903, 1006366 pF.
- Subsequent Fluke readings: 908, 909, 910, 913, 914 nF.

The repeatable but different readings and drift with measurement
history justify testing a consistent conditioning sequence. The cause
of the disagreement has not been established; no calibration adjustment.

For both manual capacitance ranges, after the existing initial verified
discharge, hold TP2 grounded and charge through RC4/673 ohms until
TP1 ADC reaches at least 4090 (over 99.8% of full scale). Switch RC4
low and retain TP2 ground while discharging via 673 ohms until both
ADC readings are <=4. Then perform exactly one existing SMT measurement
and its existing final discharge. The 1 s precharge and drain deadlines
are fault limits, not fixed charge or discharge durations. An incomplete
precharge still attempts a verified discharge before returning an error;
no timed measurement follows a failed conditioning sequence. Log the
actual precharge and pre-drain ADC readings and elapsed microseconds.
No averaging, dropped measurement, new correction factor, wiring, ADC
clock, comparator threshold or resistance-mode changes.

Host Compact and Verbose tests passed, including precharge diagnostic
fields and distinct timeout handling. Hardware-specific conditioning
logic remains to be verified with XC8 and the 105 capacitor. Continue
using only known, fully discharged, unpowered nonpolar capacitors;
stop continuous resistance mode first.

## jrlc-27 — calibrated low capacitance range and automatic selection

jrlc-26 conditioning was physically successful and improved repeatability.
Representative observed ranges (pF, no capacitance calibration):

| Fluke | 673-ohm range | 467900-ohm range |
|---|---:|---:|
| 11 nF | 11362 (5 identical readings) | 10358–10381 |
| 103 nF | 109643–110211 | 105181–105379 |
| 914 nF | 1018409–1021439 | 988777–992764 |
| 9.90 uF (tantalum) | 10496736–10510370 | SMT timeout as expected |

The tantalum is polarized; for this bench test the rated voltage must be
confirmed to be at least 6.3 V, positive lead at TP1, negative at TP2,
fully discharged before connecting, with all resistance modes stopped.
No reversing polarized capacitors. At 10 uF the high range needs about
4.6 s, beyond the current 24-bit SMT capture limit.

Low-range gain: multiply raw pF by 0.9425 (Q16 coefficient 61768,
approximately 0.9425049), derived from the 9.90 uF Fluke reference and
the approximately 10.504 uF result. High-range gain unchanged;
subtract provisional 42 pF empty-fixture offset, clamp at zero.
This is a bench correction, not traceable calibration; the 914 nF
sample still has a larger discrepancy. The empty fixture was measured
before conditioning, so verify the baseline again. Both raw and corrected
pF are logged. As before, no averaging.

Automatic C measurement first uses the low range. If the low capture
is <=1000 ticks (roughly 178 nF corrected), repeat the conditioned
measurement on the high range for finer timing resolution. Otherwise
use the initial result directly. A failed measurement reports an
error; it does not show a stale estimate. Manual buttons remain.
The display uses pF, nF (tenths), or uF (hundredths), depending on
magnitude; implied precision is not established accuracy. An open
fixture near the baseline shows about zero pF, not a confirmed
component identification. No continuous C mode or R/L/C detection yet.

Compact and Verbose host tests passed for calibration arithmetic,
clamping, range selection, formatting, timeout and existing R behavior.
XC8 build and physical automatic range tests pending. No changes to
platform timing, conditioning, pin wiring, or resistance calibration.

## jrlc-28 — capacitor sorting codes

Display a separate large suggested capacitor bin, derived from the
calibrated final measurement using nearest E12 nominal value (lower
on ties), with conventional three-digit pF marking. Examples:
102 = 1 nF, 103 = 10 nF, 104 = 100 nF, 105 = 1 uF, 106 = 10 uF;
472 = 4.7 nF, 226 = 22 uF. Below 10 pF, show the measurement but
no suggested bin, since fixture parasitics can dominate there.
This is a sorting suggestion, not a guaranteed original marking,
tolerance, dielectric or voltage rating. Log the code only for the
final selected capacitance range. Clear stale codes on faults or
when switching to resistance/ADC measurements. No changes to
measurement, conditioning, calibration, wiring or auto-range policy.
Host tests passed for code selection, decade rollover, tie breaking,
fractional/preferred values, limits, final UI/log and previous behavior.
Target build and bench UI validation pending.

## jrlc-28 bench results

Automatic range and suggested codes worked in actual PIC testing:
10.322 nF (103), 105.184 nF (104), 924.517 nF (105), 9.825581 uF
(106), and assorted unreferenced samples from 154 pF through 46.776 uF.
The open fixture measured 1 pF after correction, no suggested code.
These demonstrate sorting, not established accuracy over the range.

## jrlc-29 — first inductance timing diagnostic

Add measured 330.3 ohms from physical pin 10 (RB7) to TP2 (pin 14).
RB7 stays high impedance throughout this version: initially prove
the existing 673-ohm branch before using the new range.

For this experiment ONLY, fit a removable 1N5819 flyback diode across
the test terminals: banded cathode TP1, anode TP2. This is essential
for the experiment; its actual clamp waveform must be checked on the
scope. Remove the diode for R and C measurement (reverse conduction,
leakage, and junction capacitance invalidate those readings). Stop
continuous measurement before fitting it. Only use a known unpowered
inductor, preferably 10 mH or larger, initially. Never insert or remove
a component during excitation or decay. No automatic L identification.

One manual L test:
- Verify initial discharge using the existing two 673-ohm paths.
- Direct pin 7 (RC3, TP1) is the source; pin 8 (RC6) is low through
  673 ohms; pin 14 (RC2, TP2) is the comparator input.
- DAC 16/32 AVDD, SMT 8 MHz, RC3 window and rising comparator signal.
  20 ms capture fault deadline. No averaging or repeated measurement.
- On capture, wait 3 ms and measure TP1, TP2, and actual RC6 pad ADC
  values. Those are post-capture samples, not comparator-threshold
  samples; they may not be at steady state for high inductance.
- Switch RC3 LOW first, retain RC6 low, allow the diode to recirculate
  current, check both terminal ADC values <=4 (1 s fault deadline),
  then return to high impedance. Abnormal decay adds another second
  with both outputs low before returning an error.
- Report raw timer counts and ADC/decay diagnostics; no calibrated
  inductance or bin until physical validation. The new branch is
  intentionally not driven yet. No R/C math or range policy changes.

For the first L-only test, observe TP1 and TP2 relative to true circuit
GND (never use either test terminal as oscilloscope ground). Inspect
turn-off for excursions beyond the PIC rails and verify the actual
decay; do not proceed if there are negative or positive spikes that
violate device limits. The scope check is especially important because
the ADC cannot observe the short switching spikes. Both Compact and
Verbose host protocol/error regression tests passed; hardware registers,
XC8 memory fit and the electrical waveform remain unverified.

## jrlc-30 — two inductance ranges and ADC-derived calculation

JRLC-29 bench results with a nominal 4.7 mH coil: scope showed an
exponential TP2 rise; seven individual captures returned 39 SMT ticks.
Post-capture ADC TP1 3864–3869, TP2 3588–3590, sink 87; final ADCs zero,
decay check 440–441 us. Nominal 10 uH previously returned two ticks
(too short to resolve, not a valid 240 uH measurement).

Enable a second manual L range: pin 10 (RB7), 330.3 ohms to TP2.
ADC ANB7 samples the actual sink pad. Pin 8 (RC6) is unused in this
range; both ranges retain the selected low return until decay.
No additional hardware, no DAC change, no averaging or gain/offset
calibration. Keep the 1N5819 across TP1/TP2 (cathode TP1) for L only;
remove it for R/C. Stop continuous R mode before fitting the diode.
Inspect the 330-ohm turn-off transient with the scope before continued
use; 330.3 ohms limits current to about 10 mA even ignoring GPIO
resistance, above the conservative source-drive test condition.
Do not use a probe ground on a test node.

For each range, with ADC counts relative to AVDD:
  I = (V_TP2 - V_sink) / Rref
  R_total = Rref * 4095 / (ADC_TP2 - ADC_sink)
  R_coil = Rref * (ADC_TP1 - ADC_TP2) / (ADC_TP2 - ADC_sink)
  L = (ticks / 8 MHz) * R_total / [-ln(1 - 2048 / ADC_TP2)]

Round R_total to whole ohms; DCR is reported to 0.1 ohm.
Q15 logarithm via odd-term series, integer microhenries.
Post ADC values follow capture and a 3 ms wait; they approximate
steady state for the tested coil, not necessarily very large L.
Reject less than eight ticks as too short (show DCR only), ADC
threshold too near final voltage, invalid ADC values and out-of-range
capture. No claim of accuracy at the low limit; elapsed timer offset
has not been characterized. No inductance bin or automatic ranging yet.
For the recorded 673-ohm sample the calculation gives 4538 uH and
53.0 ohms, roughly 3.4% below the nominal 4.7 mH.

Both Compact and Verbose host tests passed for the captured bench
data, synthetic 330-ohm readings, range and low-count rejection,
dispatch, fault handling and existing R/C paths. Target XC8 build,
330-ohm waveform and physical validation remain pending.

## jrlc-31 — higher inductance timing threshold

JRLC-30 bench verification, nominal 4.7 mH, DAC 16/32:
673 ohms: 39 ticks, 4542 uH, DCR 52.8 ohms;
330.3 ohms: 82 ticks, 4453 uH, DCR 52.8 ohms, repeated at
82 ticks, 4448 uH and 53.0 ohms. The diode-fitted TP1 turn-off
scope trace at 10 us/div showed no obvious negative spike, but
this capture cannot exclude fast switching transients. The scope
statistics were for the pre-edge cursor interval, not peak
undershoot. Keep the removable flyback diode fitted for L tests.

Change only L DAC threshold from 16/32 to 22/32 AVDD (2816 nominal
ADC counts). Reuse the threshold constant in both capture and
calculation. Expected counts with the same coil: about 71 and 171,
using measured ADC plateau voltages. The higher threshold may not
be reachable on higher winding-resistance parts; report timeout or
range failure, no stale value. The calculation requires at least
128 ADC counts of headroom above the threshold. The 330-ohm branch
still limits current physically; higher threshold does not change
the steady-state current ceiling. No R/C changes, no new hardware,
no averaging, no gain/offset correction or automatic L ranging.

Host Compact/Verbose tests passed with synthetic higher-threshold
timings and previously observed ADC values. XC8 and physical
testing of the new threshold remain pending.

## jrlc-32 — 32 MHz inductance timer

The processor already operates at 32 MHz. Select FOSC (SMT1CLK=1)
instead of FOSC/4 only for inductance; the capacitance capture continues
to explicitly select FOSC/4 (8 MHz). See Microchip DS40001985B,
SMT clock source selection. L conversion now uses 32 MHz (31.25 ns
per tick), with the arithmetic upper bound scaled fourfold to preserve
the previous time bound. The physical 20 ms capture timeout is unchanged.

At DAC 22/32, the 330.3-ohm branch measured 4651 uH for nominal
4.7 mH, 1000 uH for 1 mH, 701 uH for 680 uH, and repeatedly
257 uH (8 old ticks) for 220 uH. The last case has roughly 32 uH per
old tick, or 8 uH per new tick. Actual comparator propagation delay,
synchronization, oscillator accuracy and part tolerance remain.
A provisional 16-tick (0.5 us) minimum allows shorter experimental
captures while rejecting the shortest measurements; it is not a
validated accuracy limit. No calibration, averaging, DAC threshold,
wiring or excitation-current changes. Keep the flyback diode fitted
for inductance (band to TP1 pin 7, anode to TP2 pin 14).
Remove it for resistance and capacitance.

Both host protocol modes test the scaled timing arithmetic, intermediate
tick resolution, range/fault behavior and unchanged R/C calculations.
Hardware capture timing and the XC8 target build remain to be verified.

## jrlc-33 — experimental inductance zero correction

JRLC-32 on the bench: both return resistors returned exactly seven
ticks in five shorted-terminal captures each (218.75 ns at 32 MHz).
The nominal 220 uH coil returned 20 raw ticks with 673 ohms (347 uH)
and 30 with 330.3 ohms (241 uH). Subtract seven ticks, saturating at
zero, before the L calculation only. Expected corrected readings
are 225 and 185 uH respectively. Log both raw and
corrected counts. Keep the existing 16-raw-tick minimum; shorter
captures remain below timing range even if their corrected count
is positive. DCR, DAC, clock, excitation, discharge and R/C paths
are unchanged. No averaging or additional gain calibration.
Comparator latency may depend on slew rate; the shorted-terminal
offset is experimental, not a verified universal delay correction.
Keep the flyback diode installed for L tests and remove it for R/C.

## jrlc-34 — higher-threshold low-inductance diagnostic

The 100 uH labelled part produced 97 uH on the 330.3-ohm range
(19 raw ticks, 12 corrected ticks); the 47 uH labelled part
returned just 7/8 raw ticks in the two ranges. Add a separate
"L: 330 ohms, DAC 26 test" button (action 119), with the same
330.3-ohm sink, 32 MHz SMT and safe source/decay sequence.
DAC code 26 gives 3328 nominal ADC counts (2.68125 V at 3.3 V).
The new mode logs raw ticks even below the old count floor, both
TP ADC voltages, sink ADC, drain time and DCR when valid. It
deliberately leaves the inductance estimate blank: the DAC-22
seven-tick zero is not applied to the DAC-26 capture. Measure
the shorted test terminals first, then small known coils.
The two existing L ranges, R/C paths, current limits, flyback
diode requirement and existing timing corrections remain unchanged.
Host Compact and Verbose tests pass including the new action,
raw-only reporting, faults and continuous-mode exclusion.
XC8 and physical testing remain pending.

### Bench checkpoint — December 30, 2026

JRLC-34 built and ran on the PIC16F18446 bench. The existing DAC
22/32 ranges preserved their JRLC-33 behavior. With the seven-tick
offset and 32 MHz SMT, the following individual readings were
observed (component markings, not traceable reference values):

| Nominal L | 673-ohm measured L | 330.3-ohm measured L |
| --- | --- | --- |
| 100 uH | Below range (14 raw ticks) | 97 uH (19 raw ticks) |
| 220 uH | 225–226 uH (20 raw ticks) | 185 uH (30 raw ticks) |
| 680 uH | 688 uH (47 raw ticks) | 664 uH (91 raw ticks) |
| 1 mH | 943 uH (62 raw ticks) | 946 uH (128 raw ticks) |
| 4.7 mH | 4398 uH (281 raw ticks) | 4664–4671 uH (722–723 raw ticks) |

The 4.7 mH coil initially gave erratic measurements with apparent
DCR of 65.7–113.1 ohms, including one erroneous 26.891 mH result.
After reseating the component, DCR returned to 51.3–52.2 ohms and
the captures stabilized. Suspected breadboard contact problems;
do not calibrate from the erratic measurements.

DAC 26/32 diagnostic, 330.3-ohm branch:
- Shorted terminals: 11 ticks in the two confirmed short captures.
- Nominal 47 uH: 12 ticks, twice; scarcely distinguishable from
  a short (DAC 22/32 also returned 7–8 ticks).
- Nominal 100 uH: 27 ticks, twice, DCR 2.0 ohms.
  A provisional subtraction of 11–12 ticks would imply about
  71–76 uH, not an improvement over the DAC 22/32 result.
  The baseline is threshold-dependent and is not necessarily
  the delay for a rising inductive waveform.

Stop point: R and C measurement functions remain working; L has
demonstrated useful sorting measurements from nominal 100 uH to
4.7 mH, but 47 uH has not been reliably resolved. This is a
bench-tested prototype range, not a guaranteed measurement
specification. No gain calibration from nominal coil markings,
no averaging, no additional GPIO current, and no automatic L
range selection yet. Keep the two DAC-22 measurements and the
raw-only DAC-26 diagnostic unchanged for the next session.

Next session: decide whether to accept the demonstrated L range
for sorting or investigate small-L timing with a different
threshold/timing approach. Characterize the comparator delay
and verify the suspect 47 uH parts before selecting a correction.
Consider an LC resonant-frequency approach only if the existing
RL method cannot meet the desired range. Retain physical current
limiting and flyback protection; do not sacrifice GPIO safety
for small-L measurements. Finish the L UI/autorange/bin decisions
before final JAC 1.0 release preparation.
