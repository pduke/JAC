#!/usr/bin/env bash
# JAC - JSON Automation Console | MIT | Paul Duke
# Build a native or ARM64 Debian binary package from the current source tree.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
linux=$(cd -- "$here/.." && pwd)
root=$(cd -- "$linux/../.." && pwd)
default_version=$(sed -n 's/^#define JAC_RELEASE_VERSION "\([^"]*\)".*/\1/p' "$linux/jac-version.h")
version=${JAC_PACKAGE_VERSION:-$default_version}
dpkg --validate-version "$version"
native=$(dpkg --print-architecture)
arch=${1:-$native}
# Do not inherit target pkg-config settings from an interactive shell.
unset PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
sysroot=
case "$arch" in
    "$native") compiler=gcc; pc=pkg-config; ;;
    arm64) compiler=aarch64-linux-gnu-gcc; pc=pkg-config
        sysroot=$(realpath "${ARM64_SYSROOT:-$HOME/Toolchains/arm64-bookworm}")
        [[ -f "$sysroot/var/lib/dpkg/status" && -d "$sysroot/usr/lib/aarch64-linux-gnu/pkgconfig" ]] || {
            echo "ARM64 sysroot not initialized: $sysroot" >&2; exit 1;
        }
        export PKG_CONFIG_SYSROOT_DIR="$sysroot"
        export PKG_CONFIG_LIBDIR="$sysroot/usr/lib/aarch64-linux-gnu/pkgconfig:$sysroot/usr/share/pkgconfig" ;;
    *) echo "Unsupported package architecture: $arch" >&2; exit 1 ;;
esac
export DEB_HOST_ARCH="$arch"
export DEB_HOST_MULTIARCH="$(dpkg-architecture -a "$arch" -qDEB_HOST_MULTIARCH)"
build=".build/package-$arch"
binary="$build/jac"
for cmd in dpkg-deb dpkg-shlibdeps dpkg-architecture pkg-config "$compiler" readelf; do
    command -v "$cmd" >/dev/null || { echo "Missing build tool: $cmd" >&2; exit 1; }
done
pkg-config --atleast-version=4.8 gtk4 && pkg-config --exists libcjson || {
    echo 'GTK 4.8+ and libcjson development packages are required.' >&2; exit 1;
}
# Rebuild rather than accidentally package a stale binary from another architecture.
if [[ -n "$sysroot" ]]; then
    make -C "$linux" -B all CC="$compiler --sysroot=$sysroot" PKG_CONFIG="$pc" BUILD="$build" TARGET="$binary"
else
    make -C "$linux" -B all CC="$compiler" PKG_CONFIG="$pc" BUILD="$build" TARGET="$binary"
fi
# Verify ELF architecture before packaging, independently of package metadata.
case "$arch" in
    amd64) machine='Advanced Micro Devices X86-64' ;;
    arm64) machine='AArch64' ;;
    *) echo "Unsupported ELF architecture: $arch" >&2; exit 1 ;;
esac
readelf -h "$linux/$binary" | grep -F "Machine:" | grep -F "$machine" >/dev/null
work=$(mktemp -d)
target_work=
cleanup() {
    if [[ -n "$target_work" ]]; then sudo rm -rf -- "$sysroot$target_work"; fi
    rm -rf -- "$work"
}
trap cleanup EXIT
stage="$work/debian/jac-console"
install -Dm755 "$linux/$binary" "$stage/usr/bin/jac"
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
# Resolve dependencies using the target architecture and installed target libraries.
if [[ -n "$sysroot" ]]; then
    # Use the target's dpkg database and paths, not the host's package metadata.
    target_work=$(sudo chroot "$sysroot" mktemp -d /tmp/jac-package.XXXXXXXX)
    sudo install -D -m644 "$work/debian/control" "$sysroot$target_work/debian/control"
    sudo install -d "$sysroot$target_work/debian/jac-console/DEBIAN"
    sudo install -D -m755 "$stage/usr/bin/jac" "$sysroot$target_work/debian/jac-console/usr/bin/jac"
    deps=$(sudo chroot "$sysroot" /bin/sh -c 'cd "$1" && LC_ALL=C dpkg-shlibdeps -O -edebian/jac-console/usr/bin/jac' sh "$target_work")
else
    deps=$(cd "$work" && dpkg-shlibdeps -O -edebian/jac-console/usr/bin/jac)
fi
deps=${deps#shlibs:Depends=}
[[ -n "$deps" && "$deps" != *$'\n'* ]] || { echo 'Could not determine shared library dependencies.' >&2; exit 1; }
# Enforce the supported GTK floor without duplicating a generated dependency.
# Preserve any stricter version required by the linked symbols.
IFS=',' read -r -a relationships <<< "$deps"
gtk_min=4.8
merged=()
for relationship in "${relationships[@]}"; do
    relationship="${relationship#"${relationship%%[![:space:]]*}"}"
    if [[ "$relationship" =~ ^libgtk-4-1[[:space:]]+\(\>=\ ([^[:space:]\)]+)\)$ ]]; then
        if dpkg --compare-versions "${BASH_REMATCH[1]}" gt "$gtk_min"; then
            gtk_min=${BASH_REMATCH[1]}
        fi
    elif [[ "$relationship" != libgtk-4-1 ]]; then
        merged+=("$relationship")
    fi
done
merged+=("libgtk-4-1 (>= $gtk_min)" bluez)
deps=$(printf '%s, ' "${merged[@]}")
deps=${deps%, }
cat > "$stage/DEBIAN/control" <<CONTROL
Package: jac-console
Version: $version
Architecture: $arch
Maintainer: Paul Duke
Section: electronics
Priority: optional
Depends: $deps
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
