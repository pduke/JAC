# JAC Linux client — source distribution

JAC 1.0 (development; not an approved public release). MIT license: `LICENSE`.
This standalone archive includes the Linux client, common C library, example,
Bluetooth helper, regression tests, protocol and Debian packaging machinery.
It contains no compiled binaries and requires no Git checkout.

Install a C compiler, binutils, make and Python 3 (for regression tests).
Bluetooth operation also requires BlueZ and Python D-Bus and GLib bindings.
On Debian or Raspberry Pi OS, for example:

```sh
sudo apt install build-essential python3 bluez python3-dbus python3-gi
make -C libraries/Linux
make -C libraries/Linux test
libraries/Linux/.build/native-compact/LibrarySmokeTest --tcp 50000
```

Connect a JAC console in Compact JSON mode to this machine on TCP port 50000. To build your own
application, link against `libraries/Linux/.build/native-compact/libjacclient.a` and
include headers from `libraries/Linux` and `libraries/common`. For a native
Debian package, install `dpkg-dev` and `pkg-config` and run
`make -C libraries/Linux deb` (supported architectures as documented).
See `libraries/Linux/README.md` and `libraries/Linux/packaging/README.md` for
API, examples, hardware instructions and cross-compilation. Some procedures
refer to the separately distributed console or the full project tree.

The console is available separately. The full project is at https://github.com/pduke/JAC.
