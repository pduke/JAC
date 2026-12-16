# Linux client Debian package (development build)

Build natively on Debian with `build-essential`, `dpkg-dev` and `pkg-config`:

    make -C libraries/Linux deb

Install the resulting `.build/packages/jac-client-dev_1.0.0_amd64.deb`
(relative to libraries/Linux) using `sudo apt install ./path/to/package.deb`.
The package includes the static library, headers, Bluetooth helper and smoke test.
The default is Compact JSON on all three architectures. Select Compact on
the console. To build a Verbose package explicitly, use
`make -C libraries/Linux COMPACT=0 deb` (or the corresponding cross target).
The installed mode can be checked with
`pkg-config --variable=json_mode jac-client`. Reinstall the package and
rebuild applications when changing mode; the static library fixes wire mode
at build time.
For example, start a TCP listener with `jac-smoketest --tcp 50000`.
For your own application, compile with:

    gcc myapp.c $(pkg-config --cflags --libs jac-client) -o myapp

The installed smoke test source is in
`/usr/share/doc/jac-client-dev/examples/LibrarySmokeTest/main.c`.
Bluetooth uses BlueZ and Python D-Bus/GLib bindings. The helper is found next
to the executable first, then at `/usr/libexec/jac/jac-spp-helper.py`;
`JAC_SPP_HELPER` overrides both. Bluetooth pairing behavior is unchanged.
AMD64 installation, independent compilation from the installed example, and TCP
operation have been verified. Build ARM64 on the AMD64 host with:

    make -C libraries/Linux deb-arm64

This uses the console's existing Bookworm sysroot (default
`~/Toolchains/arm64-bookworm`, override `ARM64_SYSROOT`), native cross GCC
and binutils. See `consoles/Linux/packaging/README.md` for setup. Target
Debian dependency analysis uses sudo/chroot and QEMU; compilation does not.
The result is `jac-client-dev_1.0.0_arm64.deb` and its SHA256 checksum in
`.build/packages/`. ARM64 installation and local application operation were verified on Pi 5.

Build the original Pi Zero / Zero W client on the AMD64 host with:

    make -C libraries/Linux deb-armv6

This uses the existing Raspberry Pi cross-toolchain (default
`~/toolchains/cross-pi-gcc-12.2.0-0`, override `PI_ZERO_TOOLCHAIN`).
The target is ARMv6 hard-float, not standard Debian ARMv7 armhf. The
package is named `jac-client-dev_1.0.0_armhf.deb` and targets Raspberry
Pi OS 32-bit Bookworm. The executable and archive architecture are checked;
GLIBC dependencies are derived from the executable version requirements,
and unexpected shared libraries cause the build to fail. No chroot or
sudo is required to build this package. Installation, independent compilation against the installed library, and
TCP smoke-test operation on the original Pi Zero were verified on December 13,
2026.

All three client packages were built on the AMD64 host and tested on existing
development systems. Their declared runtime dependencies match, including
libc6 (>= 2.34), BlueZ and the Python D-Bus/GLib bindings. Clean-system
installation, removal/reinstallation and Bluetooth operation using the installed
helper remain to be verified. The ARM64 dependency analysis still emits a
nonfatal dpkg-shlibdeps staging warning. The AMD64 package was rebuilt and reinstalled in Compact mode on paul-i5 on
December 15, 2026; installed mode reporting and calculator operation over
TCP/IP were verified. ARM64 and ARMv6 Compact packages remain to be tested.
The Linux calculator source example is operational on AMD64 but has not yet
been added to the client distributions. It will be included before the first
public release.
No public release yet.

## Portable source distribution

Run `make -C libraries/Linux dist-source` from the project root to generate
`jac-client-source-1.0.0.tar.gz` and its SHA256 checksum in the component
`.build/packages/` directory. The archive preserves required source paths,
includes the license, build instructions and protocol, and excludes compiled
outputs. Extract it and read its top-level README.md. No Git checkout required.

The master distribution update creates the missing `DEBIAN/` directory in the
ARM64 dependency-analysis staging tree. This addresses the previously recorded
staging warning; verification on the ARM64 sysroot is pending.
