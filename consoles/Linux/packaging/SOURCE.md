# JAC Linux console — source distribution

JAC 1.0 (development; not an approved public release). MIT license: `LICENSE`.
This standalone archive includes the console, required shared Bluetooth header,
icons, protocol, test procedures and Debian package builder. It contains no
compiled binaries and requires no Git checkout.

Install a C compiler, make, pkg-config, GTK 4.8 or newer and cJSON development
headers using your distribution's package manager. X11 development headers are
optional (window positioning under X11). BlueZ is needed for Bluetooth discovery.
On Debian 12 or Raspberry Pi OS Bookworm, for example:

```sh
sudo apt install python3 build-essential pkg-config libgtk-4-dev libcjson-dev libx11-dev bluez
make -C consoles/Linux
./consoles/Linux/jac
```

For a per-user desktop launcher (requires Python 3), run
`bash consoles/Linux/assets/install-launcher.sh` after building. For a native
Debian package install `dpkg-dev` and run `make -C consoles/Linux deb` instead.
See `consoles/Linux/packaging/README.md` for packaging and cross-build details.

The default build is the operator console. For disconnected manual protocol
requests, test suite painting and simulated errors only, run
`make -C consoles/Linux dev` followed by `./consoles/Linux/.build/dev/jac`.
This local developer executable has separate preferences and is not part of
the Debian binary packages. Run `make -C consoles/Linux test-log-retention`
for the host-only retention regression. Run
`make -C consoles/Linux test-bluetooth-pairing` for host-only PIN and
passkey validation checks.

The client library is available in a separate source archive. The complete
project, other platforms and development history are at https://github.com/pduke/JAC.

The console version is defined in `consoles/Linux/jac-version.h`. Use
`make -C consoles/Linux test-version` and `consoles/Linux/jac --version`.
