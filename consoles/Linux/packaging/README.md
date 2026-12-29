# Linux console Debian package

Development packaging for JAC 1.0. The package builder supports native AMD64 or ARM64 builds and ARM64 cross-compilation from Debian AMD64 (GTK 4.8 or newer). The package is not the complete public release; examples and calculator will be distributed separately alongside it.

From the repository root:

```sh
sudo apt install build-essential pkg-config libgtk-4-dev libcjson-dev libx11-dev dpkg-dev
make -C consoles/Linux deb
```

The package and SHA256 checksum are written to `consoles/Linux/.build/packages/` (ignored by Git). The build forces a fresh compile and derives shared-library dependencies using `dpkg-shlibdeps`; BlueZ is explicitly required for SDP discovery. Build on the oldest supported distribution for each architecture to avoid unnecessary ABI requirements. ARM64 and AMD64 packages must be tested on their respective systems.

## ARM64 cross-build on Debian AMD64

Use an isolated Debian 12 ARM64 sysroot rather than installing foreign GTK development packages on the host. The default location is `~/Toolchains/arm64-bookworm`; override with `ARM64_SYSROOT` if needed.

```sh
sudo apt install gcc-aarch64-linux-gnu debootstrap qemu-user-static
mkdir -p ~/Toolchains
sudo debootstrap --arch=arm64 --foreign --variant=minbase bookworm "$HOME/Toolchains/arm64-bookworm" https://deb.debian.org/debian
sudo cp /usr/bin/qemu-aarch64-static "$HOME/Toolchains/arm64-bookworm/usr/bin/"
sudo chroot "$HOME/Toolchains/arm64-bookworm" /debootstrap/debootstrap --second-stage
sudo chroot "$HOME/Toolchains/arm64-bookworm" apt update
sudo chroot "$HOME/Toolchains/arm64-bookworm" apt install --no-install-recommends libgtk-4-dev libcjson-dev libx11-dev pkg-config dpkg-dev
make -C consoles/Linux deb-arm64
```

The compiler runs natively on AMD64, using the sysroot's ARM64 headers and libraries. The package builder uses sudo only to stage the executable temporarily inside the sysroot and run the target's `dpkg-shlibdeps` via QEMU/chroot, so dependency versions come from the target database. Temporary files are removed afterward. Host pkg-config settings are isolated for both builds. The sysroot setup and a small GTK/cJSON cross-compiled program were verified on paul-i5, followed by a successful full JAC ARM64 cross-build. The sysroot is reusable for other ARM64 projects. QEMU user-mode emulation is invoked automatically by the host kernel through binfmt_misc; check `/proc/sys/fs/binfmt_misc/qemu-aarch64` if chroot execution fails. The sysroot shares the host kernel and is not a security sandbox.

The ARM64 package is `consoles/Linux/.build/packages/jac-console_0.0.0.43_arm64.deb`. Package builds use separate architecture-specific object directories and do not replace the development `./jac`. Both packages can coexist. Test on Raspberry Pi OS before distribution.

On AMD64:

```sh
dpkg-deb -I consoles/Linux/.build/packages/jac-console_0.0.0.43_amd64.deb
dpkg-deb -c consoles/Linux/.build/packages/jac-console_0.0.0.43_amd64.deb
sudo apt install ./consoles/Linux/.build/packages/jac-console_0.0.0.43_amd64.deb
/usr/bin/jac
```

Run `/usr/bin/jac --version` to identify the installed binary without starting GTK.
The number at the right of the Appearance heading in Configuration identifies the actual running console.
The executable, desktop launcher, icons and license are system-wide. Existing per-user JAC settings are not changed. If you previously ran `assets/install-launcher.sh`, its per-user desktop entry takes precedence over the system entry and may launch the development binary instead. Rename that entry to a filename not ending in `.desktop` before testing the packaged launcher (restore it later if desired):

```sh
launcher="${XDG_DATA_HOME:-$HOME/.local/share}/applications/org.jac.console.desktop"
if [ -f "$launcher" ]; then mv -i "$launcher" "$launcher.dev-backup"; fi
```

Check the desktop menu and launch JAC, then test removal with `sudo apt remove jac-console`. User configuration remains intact. Reinstall using the same apt command. No special privileges or serial group changes are performed by the package; serial access follows the system's existing device permissions (usually the `dialout` group).

`make clean` also removes generated packages. Copy release candidates elsewhere before cleaning. No GitHub release or upload is performed by this build target.

## Development verification — December 12, 2026

The AMD64 package built on Debian 12 and was successfully installed using APT.
The console opened and its icon appeared in GNOME. Package size was 113,548
bytes; declared installed size was 404 KiB. Generated dependencies include
GTK4, cJSON, X11 and BlueZ. The generated GTK minimum was 4.7.2; the supported
minimum remains 4.8. The updated builder consolidates the generated GTK
requirement with the supported floor, retaining any stricter version.

## Development verification — December 13, 2026

The ARM64 package (108,404 bytes before packaging cleanup) was cross-built on
Debian 12 AMD64 using GTK 4.8.3 and cJSON 1.7.15 in the ARM64 sysroot.
APT installed it successfully on Raspberry Pi OS based on Debian 13. The
console opened with its taskbar icon and displayed the connected smoke test
with zero errors. The dependency analysis staging path and redundant GTK
requirement were subsequently consolidated and both packages rebuilt successfully.
ARM64 dependency analysis still emits a nonfatal staging warning.

Still pending: verification that the desktop launcher resolves to the packaged
executable rather than any existing development launcher; clean-system
installation and removal/reinstallation on both architectures.
A clean virtual machine will be used for AMD64 acceptance testing; the Raspberry
Pi 5 will be used for ARM64 package and calculator development testing.
No official release has been approved.

## Portable source distribution

Run `make -C consoles/Linux dist-source` from the project root to generate
`jac-console-source-0.0.0.43.tar.gz` and its SHA256 checksum in the component
`.build/packages/` directory. The archive preserves required source paths,
includes the license, build instructions and protocol, and excludes compiled
outputs. Extract it and read its top-level README.md. No Git checkout required.

The master distribution update creates the missing `DEBIAN/` directory in the
ARM64 dependency-analysis staging tree. This addresses the previously recorded
staging warning; verification on the ARM64 sysroot is pending.
