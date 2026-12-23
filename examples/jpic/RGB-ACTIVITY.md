# Update 27 — RGB programming activity

The common-anode RGB indicator now displays both status and programming
progress. Remove the separate activity LED on Pico physical pin 26
(GP20); the firmware no longer initializes or drives GP20.

Existing LED connections remain unchanged: blue GP27 (physical 32),
red GP26 (physical 31), green GP22 (physical 29), each with a series
resistor and common anode at 3.3 V. ICSPDAT remains GP19 (physical 25),
ICSPCLK GP18 (physical 24), MCLR GP15 (physical 20).

| State | Blue | Green | Red |
| --- | --- | --- | --- |
| Idle | Off | Breathing | Off |
| Busy | On | Initially off | Off |
| Programming activity | On | Alternates 50% and 0% PWM | Off |
| Success (2 seconds) | Off | On | Off |
| Error (latched) | Off | Off | On |

The common-anode PWM uses a wrap of 255; compare 128 corresponds
to 50% on time. Blue remains on throughout programming. The green
PWM is changed directly at programming group starts with no delay,
extra timer, USB transfers or NVM reads. PIC16 toggles at the first
of every eight actually programmed rows (17 toggles for 131 rows);
PIC18 at the first actual word write in a page; PIC24 retains its
existing eight-row address-page grouping. Read-only operations,
preflight, erase and final verification do not generate activity
toggles. A guarded replay that skips all existing rows does not flash.
Returning to success or error clears the activity phase.

All host regressions passed: LED duty-cycle sequence, status transitions,
PIC16 sparse nine-row grouping, PIC18 page progress and guarded skips,
PIC24 existing page progress, and exact ICSP/verification test streams.
Pico SDK build and PIC16 hardware validation passed. Blue remained lit with green activity flashes, followed by solid green on success and the normal green heartbeat.
The host CLI, physical ICSP wiring, flash algorithms and PIC application
firmware are unchanged.
