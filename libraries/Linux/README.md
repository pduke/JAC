# Native Linux C client

JAC uses the same common C core as the AVR and Arduino clients. The optional
POSIX serial adapter provides `jac_write()` and `jac_read()`; it requires no GTK,
Arduino, threads or external runtime libraries beyond libc. The application owns
its timing and callback. One connection per process, single-threaded.

## Build and test

From the repository root:

```sh
sudo apt install build-essential python3 socat
make -C libraries/Linux
make -C libraries/Linux test
```

`make` produces `.build/libjacclient.a` and `.build/LibrarySmokeTest` under
`libraries/Linux/`. `make test` runs the common regression suite, real Linux
pseudoterminal (PTY) transport tests and a demo with a simulated console.
`make clean` removes local build outputs. `CC`, `AR`, `CFLAGS`, `LDFLAGS` and
`LDLIBS` may be overridden. Build natively on the Pi with the same commands.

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
.build/LibrarySmokeTest /tmp/jac-client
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
folder, and link `.build/libjacclient.a` after your application object(s).
For example, from this folder:

```sh
cc -std=c99 -I. -I../common myapp.c .build/libjacclient.a -o myapp
```

## Physical serial (next hardware test)

Use the same executable with the Pi's enabled UART device path, e.g.
`.build/LibrarySmokeTest /dev/serial0` on a Pi where that alias points to the
GPIO UART. Disable the serial login console for that UART first. Verify exact
model and device path; use a 3.3 V logic adapter, cross TX/RX and connect GND,
not the power wire. Do not connect 5 V logic directly to Pi GPIO. Hardware UART,
USB gadget, Bluetooth and alternate physical settings have not yet been tested
with this client. TCP/IP is a future transport.
