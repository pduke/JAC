# Linux console Debian package

Development packaging for JAC 1.0. The current package builder builds natively on Debian or Raspberry Pi OS (GTK 4.8 or newer). Centralized cross-compilation on the AMD64 development machine is planned but not yet implemented. The package is not the complete public release; examples and calculator will be distributed separately alongside it.

From the repository root:

```sh
sudo apt install build-essential pkg-config libgtk-4-dev libcjson-dev libx11-dev dpkg-dev
make -C consoles/Linux deb
```

The package and SHA256 checksum are written to `consoles/Linux/.build/packages/` (ignored by Git). The build forces a fresh compile and derives shared-library dependencies using `dpkg-shlibdeps`; BlueZ is explicitly required for SDP discovery. Build on the oldest supported distribution for each architecture to avoid unnecessary ABI requirements. ARM64 and AMD64 packages must be tested on their respective systems.

On AMD64:

```sh
dpkg-deb -I consoles/Linux/.build/packages/jac-console_1.0.0_amd64.deb
dpkg-deb -c consoles/Linux/.build/packages/jac-console_1.0.0_amd64.deb
sudo apt install ./consoles/Linux/.build/packages/jac-console_1.0.0_amd64.deb
/usr/bin/jac
```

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
minimum remains 4.8 and the package dependency should be aligned with that
policy before release.

Still pending: verification that the desktop launcher resolves to the packaged
executable rather than any existing development launcher; clean-system
installation, removal/reinstallation, and ARM64 cross-build and installation.
A clean virtual machine will be used for AMD64 acceptance testing; the Raspberry
Pi 5 will be used for ARM64 package and calculator development testing.
No official release has been approved.
