#!/usr/bin/env bash
# JAC - JSON Automation Console | MIT | Paul Duke
# Build a native Debian binary package from the current source tree.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
linux=$(cd -- "$here/.." && pwd)
root=$(cd -- "$linux/../.." && pwd)
version=${JAC_PACKAGE_VERSION:-1.0.0}
dpkg --validate-version "$version"
arch=$(dpkg --print-architecture)
for cmd in dpkg-deb dpkg-shlibdeps dpkg-architecture pkg-config; do
    command -v "$cmd" >/dev/null || { echo "Missing build tool: $cmd" >&2; exit 1; }
done
pkg-config --atleast-version=4.8 gtk4 && pkg-config --exists libcjson || {
    echo 'GTK 4.8+ and libcjson development packages are required.' >&2; exit 1;
}
# Rebuild rather than accidentally package a stale binary from another architecture.
make -C "$linux" -B all
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
stage="$work/package"
install -Dm755 "$linux/jac" "$stage/usr/bin/jac"
install -Dm644 "$linux/assets/org.jac.console.desktop" "$stage/usr/share/applications/org.jac.console.desktop"
install -Dm644 "$root/assets/icons/jac-icon.svg" "$stage/usr/share/icons/hicolor/scalable/apps/org.jac.console.svg"
for size in 16 24 32 48 64 128 256 512; do
    install -Dm644 "$root/assets/icons/jac-icon-$size.png" "$stage/usr/share/icons/hicolor/${size}x${size}/apps/org.jac.console.png"
done
install -Dm644 "$root/LICENSE" "$stage/usr/share/doc/jac-console/copyright"
mkdir -p "$work/debian" "$stage/DEBIAN"
cat > "$work/debian/control" <<CONTROL
Source: jac-console
Section: electronics
Priority: optional
Maintainer: Paul Duke

Package: jac-console
Architecture: any
Description: JSON Automation Console
CONTROL
# Let Debian calculate dependencies for the actual build host and ABI.
deps=$(cd "$work" && dpkg-shlibdeps -O -e"$stage/usr/bin/jac")
deps=${deps#shlibs:Depends=}
[[ -n "$deps" && "$deps" != *$'\n'* ]] || { echo 'Could not determine shared library dependencies.' >&2; exit 1; }
cat > "$stage/DEBIAN/control" <<CONTROL
Package: jac-console
Version: $version
Architecture: $arch
Maintainer: Paul Duke
Section: electronics
Priority: optional
Depends: $deps, bluez
Installed-Size: $(du -sk "$stage" | cut -f1)
Homepage: https://github.com/pduke/JAC
Description: JSON Automation Console
 GTK desktop console for JSON-controlled applications over serial,
 TCP/IP and Bluetooth serial connections.
CONTROL
out="$linux/.build/packages"
mkdir -p "$out"
name="jac-console_${version}_${arch}.deb"
dpkg-deb --root-owner-group --build "$stage" "$out/$name"
(cd "$out" && sha256sum "$name" > "$name.sha256")
printf '\nPackage: %s\n' "$out/$name"
