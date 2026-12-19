# JAC 1.0 native Linux C client

JAC uses the same common C core as the AVR and Arduino clients. The optional
POSIX serial, TCP and native RFCOMM adapters provide `jac_write()` and `jac_read()`; it requires no GTK,
Arduino, threads or external runtime libraries beyond libc. The application owns
its timing and callback. One connection per process, single-threaded.

## Install the development package

For application development without a source checkout, use the appropriate
`jac-client-dev` Debian package (AMD64, ARM64 or Raspberry Pi ARMv6 hard-float).
See [packaging instructions](packaging/README.md) for build and installation
steps. The installed library is used with:

```sh
gcc myapp.c $(pkg-config --cflags --libs jac-client) -o myapp
```

Run the packaged smoke test with `jac-smoketest --tcp 50000`, or copy its
source from `/usr/share/doc/jac-client-dev/examples/LibrarySmokeTest/main.c`
and build it against the installed library. These are development packages,
not a public release.

## Build and test

From the repository root:

```sh
sudo apt install build-essential python3 socat
make -C libraries/Linux
make -C libraries/Linux test
```

`make` produces `.build/native-compact/libjacclient.a` and `.build/native-compact/LibrarySmokeTest` under
`libraries/Linux/`. `make test` runs the common regression suite, real Linux
pseudoterminal (PTY) transport tests, a demo with a simulated console and a
TCP loopback demo regression.
`make clean` removes the selected target build directory. The default is
`TARGET=native`; use `make TARGET=pi-zero clean` for the cross-build. `CC`, `AR`, `CFLAGS`, `LDFLAGS` and
`LDLIBS` may be overridden. Build natively on the Pi with the same commands.

## Cross-compiling for the original Pi Zero / Zero W (ARMv6)

The original Zero runs ARMv6, not ARMv7. Use an ARMv6 hard-float toolchain
with compatible Raspberry Pi OS runtime libraries. Our target is 32-bit
Bookworm, GCC 12.2.0 and glibc 2.36. The ordinary Debian armhf cross-toolchain
may contain ARMv7 runtime code even when CPU flags select ARMv6.

On the x86-64 development machine, install the third-party [Raspberry Pi GCC
12.2.0 Bookworm cross-toolchain](https://sourceforge.net/projects/raspberry-pi-cross-compilers/files/Raspberry%20Pi%20GCC%20Cross-Compiler%20Toolchains/Bookworm/GCC%2012.2.0/)
for Raspberry Pi 1 / Zero (`cross-gcc-12.2.0-pi_0-1.tar.gz`). Verify the download
against publisher checksums if available, then extract under `~/toolchains`.
The expected compiler is
`~/toolchains/cross-pi-gcc-12.2.0-0/bin/arm-linux-gnueabihf-gcc`.
A simple cross-compiled hello-world executable has been run successfully on
our Pi Zero. The cross-built JAC demo has also run successfully on the Zero over its hardware UART.

From the repository root on the i5:

```sh
make -C libraries/Linux TARGET=pi-zero
file libraries/Linux/.build/pi-zero-compact/LibrarySmokeTest
scp libraries/Linux/.build/pi-zero-compact/LibrarySmokeTest paul@pi-zero-1:~/
```

Override `PI_ZERO_TOOLCHAIN=/absolute/path/to/toolchain` if installed elsewhere.
The compiler and archiver both come from the selected toolchain. CPU flags
select ARM1176JZF-S, VFP and hard-float. Native outputs live in `.build/native-compact/`
and cross outputs in `.build/pi-zero-compact/`; no cleaning is required when switching
between targets. Old flat `.build/` outputs from previous versions are not used.
Run `make -C libraries/Linux test` on the i5 for native regressions. The
cross-target `test` deliberately rejects host execution of ARM binaries.

On the Pi, after enabling the UART (serial login disabled), run:

```sh
~/LibrarySmokeTest /dev/serial0
```

<img src="images/pi-zero-uart.webp" alt="Pi Zero W with hardware UART adapter, voltage divider and lit GPIO17 LED" width="40%" align="right">

On the i5 select the physical USB serial adapter in JAC and use 115200 8N1,
no flow control. Stop any manual serial readers before running JAC. The
original Pi Zero W has been tested with `/dev/serial0` pointing to `/dev/ttyS0`,
GPIO14 TX (pin 8), GPIO15 RX (pin 10), and common ground (pin 6). The NerdKits
adapter's TX (yellow) is connected through a 1 kΩ series / 10 kΩ to ground
voltage divider, measured at 3.23 V; adapter RX (green) connects to Pi TX.
The black ground wire is connected and the red power wire is disconnected.
This divider is specific to the measured 3.545 V adapter, not a 5 V adapter.
Raw serial data and JAC application communication have been verified on the Zero.
Physical GPIO17 LED control has also been verified on the Zero.

<br clear="all">

## Virtual serial cable

Run in a separate terminal, leaving it running:

```sh
socat -d -d pty,raw,echo=0,link=/tmp/jac-console pty,raw,echo=0,link=/tmp/jac-client
```

These aliases are temporary socat-created links, not repository files. Select
Custom device in the Linux JAC console, enter `/tmp/jac-console`, set 115200,
8 data bits, no parity, 1 stop bit, no flow control, and connect. From the
repository root, run:

```sh
cd libraries/Linux
.build/native-compact/LibrarySmokeTest /tmp/jac-client
```

The client requests DATETIME until it receives a valid reply, paints the familiar
counter screen, updates once per second and accepts Reset counter and Software
LED actions. LED changes are printed to the client terminal. Stop with Ctrl+C.
The demo handles protocol CONNECT/DISCONNECT to redraw the interface after a
new DATETIME exchange, and suppresses screen updates while disconnected.
The counter runs independently. Stopping socat breaks the transport; restart
socat and the console connection without restarting the client. The client
retries opening its configured device every second.

## Serial API

```c
#include "jac-client.h"
#include "jac-serial.h"
/* Check return value before using JAC. */
int result = jac_serial_open("/tmp/jac-client", 115200, 8, 'N', 1, 'N');
```

Arguments: path, baud (1200/2400/4800/9600/19200/38400/57600/115200/230400),
data bits (7/8), parity (N/E/O), stop bits (1/2), flow control (N/S/H for
none/software/hardware). Use 8N1 and no flow control for initial tests. PTYs
may not implement physical UART settings. `jac_serial_open` returns zero or -1
with errno. `jac_serial_error` returns a sticky errno on I/O failure; close and
open again to recover. A successful open resets both common parser states.
`jac_read` is nonblocking; `jac_write` waits at most approximately 250 ms per
byte for output readiness on backpressure (not a whole-message timeout).
Check the return values of JAC requests and `jac_send` in production code;
stop sending on failure. The manual low-level adapter writes directly to the kernel. The common core's default receive field limit remains 64
bytes. The low-level API above retains its original bounded write behavior. The demo
instead uses the managed connection API below and polls every 10 ms.

## Managed connection API

```c
#include "jac-connection.h"
/* Start once; the serial path must remain valid until close. */
int result = jac_connection_serial("/tmp/jac-client", 115200, 8, 'N', 1, 'N');
/* Alternatively: jac_connection_tcp(50000); */
/* Optional: jac_connection_retry(1000); */
/* In each application loop, after advancing independent application state: */
/* if (jac_connection_poll()) { reset_screen_session(); } */
/* if (jac_connection_connected()) { jac_poll(); ... } */
/* On application shutdown: jac_connection_close(); */
```

Start returns zero or -1 with errno for invalid configuration or TCP listener
setup failure. A missing serial device is retried, including at startup.
`jac_connection_poll()` returns 1 once per newly opened stream, resetting both
common parser states; otherwise it returns 0. It uses a monotonic clock and
never sleeps for the retry interval (default 1000 ms). TCP accepts on a
persistent nonblocking listener. `jac_connection_connected()` reports stream
availability, not completion of a JAC handshake. Do not mix managed and manual
transport calls. Managed writes enqueue bytes into a shared 16 KiB transmit ring (override
`JAC_LINUX_TX_CAPACITY` at library compile time). Each connection poll drains
queued bytes in blocks without waiting. Partial writes and EAGAIN retain
unsent bytes in order; EINTR defers the write until the next poll. A full ring
reports ENOBUFS and invalidates the stream rather than dropping bytes silently
or blocking application processing. Fatal I/O errors trigger recovery; queued
bytes are discarded when the stream closes, never replayed on a new connection.
This applies to managed serial, TCP and RFCOMM; the manual API is unchanged.
Call the connection poll frequently even when no application data changes. The demo redraws after a fresh DATETIME handshake,
including after protocol CONNECT on an otherwise intact serial stream. An
explicit DISCONNECT suppresses updates without changing application state.
Abrupt console-only loss on an intact serial link cannot always be detected;
a subsequent CONNECT notification triggers redraw. The console now repeats CONNECT once per second until it processes a valid DATETIME request, on all transports. The existing Linux demo already supports this exchange. TCP has no idle-peer timeout.


For your own C application, supply `jac_receive`, include `../common` and this
folder, and link `.build/native-compact/libjacclient.a` after your application object(s).
For example, from this folder:

```sh
cc -std=c99 -I. -I../common myapp.c .build/native-compact/libjacclient.a -o myapp
```

## Physical serial

Use the same executable with the Pi's enabled UART device path, e.g.
`.build/native-compact/LibrarySmokeTest /dev/serial0` on a Pi where that alias points to the
GPIO UART. Disable the serial login console for that UART first. Verify exact
model and device path; use a 3.3 V logic adapter, cross TX/RX and connect GND,
not the power wire. Do not connect 5 V logic directly to Pi GPIO. Hardware UART has been tested on the Zero.
USB gadget serial and manual Bluetooth Classic RFCOMM have also been tested
(see below). Alternate physical serial settings remain untested.

## Optional physical LED

The same executable supports a software LED (one argument) or an active-high
GPIO output (three arguments). On the Zero, connect GPIO17 (physical pin 11)
through a current-limiting resistor and LED to ground. GPIO17 is line 17 on
`/dev/gpiochip0` on our Zero. Other boards may use different chip numbers;
check `gpioinfo`. The GPIO character-device v1 ioctl interface requires
Linux UAPI headers at build time (`linux-libc-dev` on Debian), but no
libgpiod or WiringPi library at runtime. The kernel must support GPIO ABI v1.

On the i5, from the repository root:

```sh
make -C libraries/Linux test
make -C libraries/Linux TARGET=pi-zero
scp libraries/Linux/.build/pi-zero-compact/LibrarySmokeTest paul@pi-zero-1:~/
```

Stop any previous demo on the Pi with Ctrl+C before copying. On the Pi:

```sh
~/LibrarySmokeTest /dev/serial0 /dev/gpiochip0 17
```

The Board LED switch controls the real LED; the program also prints the state.
The line is requested exclusively, initially low, and set low before release
on orderly exit. The kernel may change its configuration after release. If
GPIO access fails the demo reports an error rather than silently simulating.
Check `id`, `ls -l /dev/gpiochip0`, and `gpioinfo` for permissions or busy lines.
On Raspberry Pi OS the gpio group typically grants access. Without the last
two arguments the original software LED behavior is unchanged. GPIO handling
is entirely in the demo application, not the client library.


## USB gadget serial (Raspberry Pi Zero W)

<img src="images/pi-zero-usb-gadget.webp" alt="Pi Zero W with lit GPIO17 LED and a single USB cable to the i5" width="40%" align="right">

The same ARMv6 executable and GPIO17 LED were tested successfully using USB
CDC ACM gadget serial on Raspberry Pi OS Bookworm. A single USB data cable
provides power and communications from the i5. No UART adapter, voltage divider,
or JAC source changes are needed.

<br clear="all">

On the Zero, back up the boot configuration:

```sh
sudo cp /boot/firmware/config.txt /boot/firmware/config.txt.bak
sudo nano /boot/firmware/config.txt
```

Add the overlay under the existing `[all]` section (do not duplicate an existing
DWC2 overlay that applies to the Zero). Keep `enable_uart=1` if hardware UART
support is also wanted. The existing `[cm4]` and `[cm5]` USB host settings do
not apply to the Zero and can remain unchanged.

```ini
[all]
enable_uart=1
dtoverlay=dwc2,dr_mode=peripheral
```

Reboot, reconnect over SSH, and load the gadget driver:

```sh
sudo reboot
```

```sh
sudo modprobe g_serial
ls -l /dev/ttyGS0
ls /sys/class/udc/
```

On our Zero the USB device controller appears as `20980000.usb`.
Shut down with `sudo poweroff`, remove the separate power supply and UART
adapter, and connect a USB data cable from the host to the Zero's **USB data
port**, not PWR IN. Use a host port capable of supplying sufficient power.
Keep the GPIO17 LED and its current-limiting resistor connected.

After boot, reconnect over SSH and run `sudo modprobe g_serial` again.
On the host, locate the new serial port:

```sh
ls -l /dev/ttyACM*
```

Select that port in JAC (our i5 used `/dev/ttyACM0`), with 115200, 8N1 and
no flow control. Device numbers may differ on other hosts. Run the previously
cross-built executable on the Zero:

```sh
~/LibrarySmokeTest /dev/ttyGS0 /dev/gpiochip0 17
```

The counter, reset button and physical LED were verified by the developer
on this setup. The nominal baud setting is not a physical UART bit-rate limit
for CDC ACM USB transfers. Observed responsiveness was faster than hardware
UART; quantitative throughput has not been measured.

To load the gadget driver automatically on subsequent boots:

```sh
echo g_serial | sudo tee /etc/modules-load.d/jac-gadget.conf
```

Automatic loading after reboot has not yet been independently confirmed in this
test sequence. Wi-Fi and SSH are unaffected by the gadget setup; no change to
`cmdline.txt` is required. Shut down the Zero before unplugging its USB power.


## Bluetooth Classic RFCOMM (manual serial transport)

Tested on December 10, 2026 between paul-i5 and pi-zero-1 using the existing
serial transport and console, without source changes. Both machines had BlueZ
and the `rfcomm` utility installed. Bluetooth addresses in the commands below
are specific to our test machines; substitute your own addresses.

On the Pi, enter `bluetoothctl`, then enter these commands individually:

```text
agent on
default-agent
pairable on
discoverable-timeout 0
discoverable on
```

On the console host, enter `bluetoothctl`, then enter each command individually:

```text
agent on
default-agent
scan on
```

After the Pi appears, **keep scanning** and enter `pair B8:27:EB:29:93:6F`.
Confirm matching passkeys if requested on both machines. Stopping scanning
before pairing removed the unpaired device in our test. After pairing,
enter `scan off`, then `trust B8:27:EB:29:93:6F` on the host. On the Pi,
enter `trust 00:1A:7D:DA:71:13`, `discoverable off`, and
`discoverable-timeout 180`. Use `info ADDRESS` on each to verify Paired
and Trusted are both yes. Exit both bluetoothctl sessions with `quit`.

On the Pi, leave this running in its own terminal:

```sh
sudo rfcomm listen 0 1
```

On the host, leave this running in its own terminal:

```sh
sudo rfcomm connect 0 B8:27:EB:29:93:6F 1
```

Both systems should now have `/dev/rfcomm0`. For manual testing only, set
raw mode on both before transmitting to avoid a terminal echo loop:

```sh
stty -F /dev/rfcomm0 raw -echo
```

Use `cat /dev/rfcomm0` on the receiving side and
`echo 'Hello' > /dev/rfcomm0` on the sending side, then reverse directions.
Stop all manual readers before starting JAC. On the Pi:

```sh
~/LibrarySmokeTest /dev/rfcomm0 /dev/gpiochip0 17
```

On the console select USB Serial, Custom device, `/dev/rfcomm0`, 115200
8N1, no flow control. Baud is nominal for RFCOMM. Bidirectional text,
the JAC application, console disconnect/reconnect and buffering were verified.
Actual RFCOMM teardown previously terminated the demo. With managed recovery,
recreate the RFCOMM connection and reconnect the console without restarting
the demo. Physical RFCOMM recovery passed on December 10, 2026: the console
returned to the test screen on link loss and automatically restored the live
screen after the link was recreated, without restarting the demo. Stopping
the host rfcomm command alone did not necessarily break an open link;
`sudo rfcomm release 0` on the host did. If a device remains busy, stop readers and RFCOMM processes on both machines, then run
`sudo rfcomm release 0` on each before restarting the listener and connection.
Native RFCOMM sockets have subsequently passed initial physical communication testing (see below). Service discovery and pairing management remain planned. Initial Pi Zero testing exposed EAGAIN during screen drawing; the shared managed transmit ring resolved the observed failure.

## TCP/IP (Linux transport)

The same LibrarySmokeTest executable accepts `--tcp PORT` in place of a
serial device. The application listens on all IPv4 interfaces, accepts one
console connection at a time and exchanges the same newline-delimited JSON
over TCP. The listener stays open throughout the application lifetime; accept,
reads and managed writes are nonblocking. TCP_NODELAY is enabled. The common client,
AVR and Arduino sources are unchanged. No extra native client dependencies.

On the i5, from the repository root:

```sh
make -C libraries/Linux test
make -C consoles/Linux
make -C libraries/Linux TARGET=pi-zero
scp libraries/Linux/.build/pi-zero-compact/LibrarySmokeTest paul@pi-zero-1:~/
```

On the Pi (stop any previous demo first):

```sh
~/LibrarySmokeTest --tcp 50000 /dev/gpiochip0 17
```

Omit the GPIO arguments for a software LED. On the console host launch JAC,
choose TCP/IP in Configuration, set Host to `pi-zero-1` (or its IPv4 address),
Port to `50000`, and Connect. Serial settings are hidden in TCP mode and
retained for later serial use. Host and port are saved independently of the
serial settings. The console uses asynchronous GIO hostname resolution and
connection attempts, with cancellation and the existing auto-connect / retry
controls. Use `hostname -I` on the Pi if hostname resolution is unavailable.
For a local software LED test, run `.build/native-compact/LibrarySmokeTest --tcp 50000`
from libraries/Linux and connect to `127.0.0.1`.

**Trusted local network only:** the listener binds all IPv4 interfaces and
accepts the first connection without authentication or encryption. Do not
forward the port or expose it on an untrusted network. See the project's
[security notes](../../docs/Client-Applications-and-Security.md).

The initial TCP implementation was tested successfully on the Pi Zero. The
managed recovery version keeps the application running during disconnects,
preserves LED and counter state and repaints on reconnection. Native TCP and
PTY recovery regressions passed; physical TCP recovery on the Pi Zero with
GPIO17 also passed on December 10, 2026. No idle-peer timeout, IPv6 or multi-console support is provided.
See [TCP test procedure](../../tests/linux-tcp-test.md).

## Physical transport regression — December 10, 2026

Tested on paul-i5 and the original Pi Zero W using the same managed Linux
LibrarySmokeTest executable and the GTK console with live/test screen switching.

| Transport | Pi device / endpoint | Console endpoint | Result |
| --- | --- | --- | --- |
| Hardware UART | `/dev/serial0` | `/dev/ttyUSB0` | Communications and reconnect passed |
| USB gadget serial | `/dev/ttyGS0` | `/dev/ttyACM0` | Communications and cable unplug/replug followed by reconnect passed |
| Bluetooth Classic RFCOMM | `/dev/rfcomm0` | `/dev/rfcomm0` | Link release/recreation and automatic reconnect passed |
| TCP/IP | `--tcp 50000` | `pi-zero-1:50000` | Disconnect/reconnect and recovery passed |

The TCP and RFCOMM tests verified application continuity and restoration of
current state on reconnection. Actual RFCOMM link loss restored the test
screen. For a USB cable removal test, keep the Pi independently powered;
removing its only power source is not a transport recovery test. For hardware
UART, retain the tested voltage divider on adapter TX and the common ground.

These recovery results predate the native Bluetooth socket and transmit-ring changes. Native socket results are recorded separately below. These results do not claim exhaustive coverage of all console GUI edge cases or a throughput benchmark.

## Native Bluetooth Classic — initial direct-channel test

This development stage uses an already paired/trusted Bluetooth peer and
Linux RFCOMM sockets. No virtual TTY, `rfcomm listen` or `rfcomm connect` is
needed. Stop any manual RFCOMM sessions on both hosts and release any existing
RFCOMM device before testing. Bluetooth must be powered on.

Build and transfer the demo as described above. On pi-zero-1:

```sh
~/LibrarySmokeTest --bluetooth 1 /dev/gpiochip0 17
```

In the console select Bluetooth, enter the Pi address `B8:27:EB:29:93:6F`
(or your device address), channel 1, and Connect. Enable automatic reconnect
if desired. The listener remains active across disconnects; no baud rate
applies to the native socket. Confirm the counter advances before connecting,
LED state survives disconnect, and live/test screens switch correctly.
Disconnect and reconnect several times. Try powering off the console-side
Bluetooth adapter and restoring it with auto-reconnect enabled. A listener
whose local adapter is removed may require restarting the demo; not tested.

The sockets request Linux Bluetooth medium security; this is not application
authentication or a guarantee of MITM resistance. Use trusted paired devices.
This stage does not advertise an SDP service or discover a channel by UUID.
Android and other consoles should ultimately discover the standard SPP UUID
`00001101-0000-1000-8000-00805F9B34FB` through native APIs; explicit channel
selection is for development. No Linux-specific settings enter the JAC wire
protocol.

**Physical result, December 10, 2026:** The GTK console on paul-i5 and
ARMv6 demo on the original Pi Zero W successfully communicated over native
RFCOMM after rebuilding and transferring the updated executable. The initial
connection failed during screen construction; strace confirmed a one-byte
`send()` returned `EAGAIN`. The shared 16 KiB managed transmit ring batches
output, retains partial writes and retries transient backpressure without
blocking. The subsequent physical test passed. The console connection
indicator visibly blinked during the Bluetooth connection attempt. Native Bluetooth reconnection after application restart was subsequently verified with standard SPP. Physical Bluetooth adapter removal remains unverified. Serial and TCP regression results after buffering are recorded below. SDP advertisement, UUID discovery and pairing management are implemented in the standard SPP mode described next.


## Standard Bluetooth SPP

The Linux application can now advertise standard Bluetooth Classic Serial Port
Profile UUID `00001101-0000-1000-8000-00805F9B34FB`. BlueZ manages the service
registration and passes an authenticated RFCOMM socket to the existing native
C transport over a private inherited Unix socket. The common JSON library is
unchanged. The Linux-only helper is not used by serial, TCP, or explicit-channel
Bluetooth operation. The existing ARMv6 cross-toolchain needs no additional
libraries to compile the client.

Prerequisites: Bluetooth powered on, BlueZ running, and its normal D-Bus
permissions. On the Pi install `python3-dbus` and `python3-gi` if absent. The
console's automatic channel lookup uses BlueZ's `sdptool` executable (normally
provided by the Debian `bluez` package). No daemon compatibility-mode changes
or manual RFCOMM virtual serial devices are needed.

From the repository root on the development desktop:

```sh
make -C libraries/Linux TARGET=pi-zero
scp libraries/Linux/.build/pi-zero-compact/{LibrarySmokeTest,jac-spp-helper.py} paul@pi-zero-1:~/
```

On the Pi stop any previous demonstration, then start (first-time and previously paired peers use the same command):

```sh
~/LibrarySmokeTest --bluetooth /dev/gpiochip0 17
```

The helper must be next to the executable (or set `JAC_SPP_HELPER` to its path).
Omit GPIO arguments for the software LED. Select Bluetooth in JAC, choose the
device, Pair if necessary, set RFCOMM channel to **0 (Auto)**, and Connect. Existing saved
explicit channel values are preserved; change to zero once. SDP is searched
for the standard Serial Port service on each connection attempt, with a
15-second lookup timeout. The console logs lookup start, resolved channel
and RFCOMM errors. If the resolved channel refuses the connection, it retries
once after one second with fresh SDP discovery, even for a manual Connect.
Cancel stops the pending retry. Further retries follow the existing automatic
reconnection policy. If several distinct SPP channels are advertised,
select the intended channel manually. The old `--bluetooth CHANNEL` command
remains available for direct-channel tests; it does not advertise SPP.

For first-time pairing, use the same startup command above. No separate
pairing mode or terminal input is required. The helper makes the powered
adapter discoverable and pairable and automatically accepts incoming pairing
requests for the application's lifetime. Scan, select, Pair if necessary,
confirm on the console if prompted, and Connect. For an older serial
module rather than a Pi, see the [legacy PIN pairing guide](../../tests/linux-bluetooth-discovery-test.md#legacy-pin-pairing--phase-6-linux-update-02).
Pairing does not close
discovery or require an application restart. Previously paired consoles can
reconnect directly.

Use on a dedicated headless controller: any nearby device may pair, and
there is no independent passkey comparison on the client. The helper needs
permission to register a default BlueZ agent and change adapter properties;
exactly one powered adapter is currently supported. Close leftover terminal
Bluetooth agents before testing. The helper attempts to restore the previous
adapter settings on exit. Only one paired SPP peer may connect at a time;
the headless **client helper** does not support legacy PIN and keyboard
passkey methods. This is independent of the newer Linux console pairing
dialog. A stopped helper
or BlueZ daemon requires an application restart to restore advertisement;
application processing continues after helper loss. This is not application
authentication.

### Verification status

On December 11, 2026, the operator verified SPP advertisement on channel 3,
automatic channel discovery, successful retry after a transient connection
refusal, graphical console pairing, headless pairing with manual confirmation
and then automatic Pi-side acceptance in the temporary pairing mode, normal
operation after pairing, automatic reconnection after application restart,
and corrected screen navigation. Earlier intermittent authentication failures
were not conclusively diagnosed; closing leftover agents and retrying worked.
The one-second SPP retry recovered the observed transient refusal; its root
cause is not established.

The operator verified the final always-available pairing mode on the Pi Zero on December 11. The following is a reproducible test procedure; not every edge case has been verified:

1. Start the Pi application with the ordinary Bluetooth command and no terminal
   authentication agent. Remove only the intended test pairing using each
   adapter's current address, if present. A device not available response
   means there is no entry to remove.
2. Wait more than two minutes, then scan, select, pair and connect. No Pi
   terminal input or restart should be required.
3. Disconnect/reconnect and verify current application state. Restart the
   application and verify console automatic reconnection.
4. Verify another new pairing is possible after the first successful pairing.
5. Test actual adapter loss, console rejection, cancellation during SPP retry,
   service removal and adapter settings restoration separately.
6. Repeat physical explicit-channel Bluetooth regression after the shared buffering change if needed. The standard SPP, serial and TCP results are recorded below.

### December 12 physical regression and handshake recovery

| Transport | After shared TX buffering | After draft 0.17 handshake |
| --- | --- | --- |
| Hardware UART | Normal operation; adapter recovery initially failed | Adapter removal/reinsertion recovery passed |
| USB gadget serial | Passed, including cable removal/reinsertion | Not physically repeated |
| TCP/IP | Passed | Not physically repeated |
| Native Bluetooth SPP | Operation after desktop reboot passed | Not physically repeated |

The hardware UART remained open on the Pi when the desktop USB adapter was
removed. The original single CONNECT did not restore the screen; its exact
failure mechanism was not established. The console now retries CONNECT until
DATETIME is processed, using the same handshake for all transports. Serial
CONNECT is prefixed with an empty line for framing recovery. The existing
Linux smoke-test executable required no changes. The operator confirmed
successful UART recovery after rebuilding the console. USB gadget device
numbers may change: the Leonardo occupied `/dev/ttyACM0` during the test,
and the Pi gadget appeared as `/dev/ttyACM1`. Select the actual device.

Native tests cover descriptor handoff, reconnection, common client, serial,
TCP and transmit buffering. The helper passes Python syntax compilation.

## Debian development package

See [packaging instructions](packaging/README.md) for the installable native client package.


## Compact JSON

Linux source builds and Debian development packages default to Compact JSON.
Select Compact in the console. Use `make COMPACT=0` for a Verbose source build,
or `make -C libraries/Linux COMPACT=0 deb` from the repository root for a
Verbose development package. Compact build directories have the `-compact`
suffix; Verbose builds retain the unsuffixed directory. A package's
`pkg-config --variable=json_mode jac-client` reports its wire representation.
The default native regression runs Compact TCP and common tests plus the
existing Verbose transport regressions. Compact TCP operation was verified
on paul-i5 with the installed development library and the Linux calculator
on December 15, 2026. Physical Compact serial, USB gadget and Bluetooth
regressions remain pending.

Protocol draft 0.21 replaces the old SETMODE API with `jac_settitle("My application")` followed by `jac_send()`. Rebuild against the new library and use a matching console.

## Scientific calculator example

The [Calculator](examples/Calculator/README.md) is a separate installed-library
application alongside LibrarySmokeTest. The same calculator engine, screens
and 10/25/50-digit Easy as π integer spigot benchmark are used across the
microcontroller and Linux demos. Physical Compact TCP/IP calculator tests
passed on Pi Zero W, Pi 2, Pi 3, Pi 4, Pi 5, Core i7-3770K and Core i5-12600K.
See the calculator README for the measured results, target CPU flags and
photographs. The Linux calculator remains a separate example rather than an
installed distribution component. Its physical serial, USB gadget and Bluetooth
tests, distribution integration and release review remain pending.
