# JAC 1.0 — Linux scientific calculator

Phase 5 development example, protocol draft 0.21. This is a native C
application, separate from the AVR and Arduino calculators. It uses the installed
JAC Linux client static library and does not require a console or GTK on
the calculator host.

## Prerequisites and build

Install the current, architecture-appropriate JAC Linux development package
(`jac-client-dev`) and build tools. Check that the package matches the
current protocol draft; the Debian package version alone does not identify
the protocol draft. Standard installed development packages use Compact JSON. Check the installed mode
with `pkg-config --variable=json_mode jac-client`.

From this example directory:

```sh
pkg-config --modversion jac-client
pkg-config --cflags --libs jac-client
make
make test
make test-tcp
```

The last test requires Python 3 and tests using local TCP, no GUI. The
calculator itself is linked through pkg-config, using the public installed
headers and archive. The numeric engine and tests are local application
sources. No JAC library source is compiled into the application.

## Run on a Pi or Linux desktop

```sh
./Calculator --tcp 50000
```

Select TCP/IP and Compact JSON on the JAC console (or Verbose if the library
was explicitly built in Verbose mode). Enter the calculator
host's IP address and port 50000. The calculator host listens for a
connection, performs a DATETIME exchange, and paints the screen.
Use a trusted local network. The TCP transport itself is not encrypted
or authenticated.

Other supported configurations:

```sh
./Calculator /dev/serial0
./Calculator /dev/ttyGS0 115200
./Calculator --bluetooth
```

Select the actual configured serial device and matching baud on both ends
(8N1, no flow control); USB gadget mode needs prior OS configuration.
Bluetooth SPP requires the installed JAC helper and working BlueZ setup.
Direct RFCOMM channel selection (`--bluetooth CHANNEL`) is for
diagnostic use. These transports use the same managed connection API as
LibrarySmokeTest. Ctrl+C stops the application.

## Calculator

Immediate-execution arithmetic and scientific functions match the
embedded calculator. The calculator engine, input capacity and pi benchmark
are unchanged copies of the embedded sources. The fixed/scientific display
cutoffs are unchanged; calculated results use native double precision
(DBL_DIG significant digits, normally 15).
The hardware information page reads kernel/device-tree information where
available; unavailable data is explicitly identified. The CPU clock is a
snapshot taken when the page is painted, not a fixed clock or continuous
measurement. The maximum is the configured CPU 0 scaling limit. Hardware
FP reporting uses kernel CPU feature names; an unreported flag does not
prove hardware FP is absent. Native double arithmetic is used; software
FP and optional FP32 mode are not implemented yet.

Easy as π retains the microcontroller screen, with 10, 25 and 50 decimal
places, one result field, the same colors and the same 382-byte workspace.
The integer spigot source is unchanged; the timing source is Linux-specific.
The regression test compares all three results to known correct digits.
Longer benchmarks and different layouts are deferred.

Timing uses CLOCK_MONOTONIC and displays elapsed microseconds to three
decimal places. It excludes communication, UI painting and result
formatting, but includes the calculation call and clock measurement
overhead; scheduler preemption may affect the result. Displayed
decimal places do not guarantee nanosecond measurement accuracy.

Calculator and benchmark state are retained across managed connection
recovery; queued actions from the previous connection are cleared.

## Status — December 15, 2026

Initial AMD64 compiler, arithmetic, benchmark and TCP loopback regression
tests passed against independently installed copies of the development
library in Compact and Verbose modes. The simulator verifies the embedded
calculator button rows, Easy as π layout and colors, all three results,
timing and reconnection with retained application state.

The AMD64 Compact Debian package was rebuilt and installed successfully
on paul-i5. The operator confirmed that the installed library reported
Compact and that the Linux calculator connected to the JAC console over
TCP/IP port 50000. The calculator, hardware information and Easy as π
screens were exercised.

| Property | Observed on paul-i5 |
| --- | --- |
| Processor | Intel Core i5-12600K |
| Architecture / OS | x86_64 / Debian 12 Bookworm |
| Logical CPUs | 16 |
| OS-visible RAM | 15766 MiB |
| Configured CPU 0 maximum | 4900 MHz |
| Double / guaranteed decimal digits | 64-bit / 15 |
| Timer | CLOCK_MONOTONIC, reported 1 ns resolution |
| Easy as π — 50 decimal places | 51.127 µs (0.051127 ms) |
| Benchmark working array | 382 bytes |

The benchmark time is one observed run, not an average. The configured CPU
limit is not a measured clock during the calculation. The reported timer
resolution is not measurement accuracy. The benchmark is integer-only;
it does not measure floating-point performance.

Pi 5, Pi 4, Pi 2 and Pi Zero calculator testing remains pending, along with
physical calculator serial, USB gadget and Bluetooth tests. The calculator
is not yet included in the Linux development distributions. Distribution
integration, acceptance testing and release review follow physical testing.
