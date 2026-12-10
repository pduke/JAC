# Native Linux C client

JAC uses the same common C core as the AVR and Arduino clients. The optional
POSIX serial and TCP adapters provide `jac_write()` and `jac_read()`; it requires no GTK,
Arduino, threads or external runtime libraries beyond libc. The application owns
its timing and callback. One connection per process, single-threaded.

## Build and test

From the repository root:

```sh
sudo apt install build-essential python3 socat
make -C libraries/Linux
make -C libraries/Linux test
```

`make` produces `.build/native/libjacclient.a` and `.build/native/LibrarySmokeTest` under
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
file libraries/Linux/.build/pi-zero/LibrarySmokeTest
scp libraries/Linux/.build/pi-zero/LibrarySmokeTest paul@pi-zero-1:~/
```

Override `PI_ZERO_TOOLCHAIN=/absolute/path/to/toolchain` if installed elsewhere.
The compiler and archiver both come from the selected toolchain. CPU flags
select ARM1176JZF-S, VFP and hard-float. Native outputs live in `.build/native/`
and cross outputs in `.build/pi-zero/`; no cleaning is required when switching
between targets. Old flat `.build/` outputs from previous versions are not used.
Run `make -C libraries/Linux test` on the i5 for native regressions. The
cross-target `test` deliberately rejects host execution of ARM binaries.

On the Pi, after enabling the UART (serial login disabled), run:

```sh
~/LibrarySmokeTest /dev/serial0
```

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

![Pi Zero W with hardware UART adapter, voltage divider and lit GPIO17 LED](images/pi-zero-uart.webp)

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
.build/native/LibrarySmokeTest /tmp/jac-client
```

The client requests DATETIME until it receives a valid reply, paints the familiar
counter screen, updates once per second and accepts Reset counter and Software
LED actions. LED changes are printed to the client terminal. Stop with Ctrl+C.
The demo ignores protocol CONNECT/DISCONNECT, just like the AVR demo; reconnecting
to the same console should retain the running counter. A fresh console will not
receive a new screen automatically. Restart the demo for a fresh screen.
Stopping socat breaks the transport; restart socat and the client to recover.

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
stop sending on failure. The adapter uses no user-space TX buffer; the kernel
provides buffering. The common core's default receive field limit remains 64
bytes. The demo polls every 10 ms and exits on transport failure. Automatic
transport reconnection is deliberately deferred; application may implement it.

For your own C application, supply `jac_receive`, include `../common` and this
folder, and link `.build/native/libjacclient.a` after your application object(s).
For example, from this folder:

```sh
cc -std=c99 -I. -I../common myapp.c .build/native/libjacclient.a -o myapp
```

## Physical serial

Use the same executable with the Pi's enabled UART device path, e.g.
`.build/native/LibrarySmokeTest /dev/serial0` on a Pi where that alias points to the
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
scp libraries/Linux/.build/pi-zero/LibrarySmokeTest paul@pi-zero-1:~/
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

The same ARMv6 executable and GPIO17 LED were tested successfully using USB
CDC ACM gadget serial on Raspberry Pi OS Bookworm. A single USB data cable
provides power and communications from the i5. No UART adapter, voltage divider,
or JAC source changes are needed.

![Pi Zero W with lit GPIO17 LED and a single USB cable to the i5](images/pi-zero-usb-gadget.webp)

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
serial adapter and console, without source changes. Both machines had BlueZ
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
Actual RFCOMM teardown causes the console to report disconnected and the
Linux demo to exit on transport error. Restart the connection and demo to
recover; automatic transport recovery remains pending. If a device remains
busy, stop readers and RFCOMM processes on both machines, then run
`sudo rfcomm release 0` on each before restarting the listener and connection.
Native Bluetooth discovery and connection management are planned separately.

## TCP/IP (initial Linux transport)

The same LibrarySmokeTest executable accepts `--tcp PORT` in place of a
serial device. The application listens on all IPv4 interfaces, accepts one
console connection, closes its listening socket and exchanges the same
newline-delimited JSON over TCP. The initial open waits for a connection;
connected reads are nonblocking and writes retain the existing approximately
250 ms per-byte readiness timeout. TCP_NODELAY is enabled. The common client,
AVR and Arduino sources are unchanged. No extra native client dependencies.

On the i5, from the repository root:

```sh
make -C libraries/Linux test
make -C consoles/Linux
make -C libraries/Linux TARGET=pi-zero
scp libraries/Linux/.build/pi-zero/LibrarySmokeTest paul@pi-zero-1:~/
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
For a local software LED test, run `.build/native/LibrarySmokeTest --tcp 50000`
from libraries/Linux and connect to `127.0.0.1`.

**Trusted local network only:** the listener binds all IPv4 interfaces and
accepts the first connection without authentication or encryption. Do not
forward the port or expose it on an untrusted network. See the project's
[security notes](../../docs/Client-Applications-and-Security.md).

The initial implementation deliberately exits the demo on loss of TCP, even
when the operator selects Disconnect. Restart the demo before reconnecting.
No general transport recovery, idle-peer timeout, IPv6 or multi-console
support has been implemented. These limitations are not intended as the final
JAC behavior. Next: general recovery preserving application state.

The native TCP loopback regression and console POSIX TCP framing regression
passed in the development sandbox. GTK console compilation, GUI behavior,
ARMv6 cross-build and physical Pi testing remain to be verified on the
project machines. See [TCP test procedure](../../tests/linux-tcp-test.md).
