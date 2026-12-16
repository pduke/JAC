#!/bin/bash
# JAC | Paul Duke | SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/.."
version=1.0.0
export LC_ALL=C
native=$(dpkg --print-architecture)
arch=${1:-$native}
sysroot=
case "$arch" in
    armhf) target=pi-zero ;;
    "$native") target=native ;;
    arm64) target=arm64
        sysroot=$(realpath "${ARM64_SYSROOT:-$HOME/Toolchains/arm64-bookworm}")
        [[ -f "$sysroot/var/lib/dpkg/status" ]] || { echo "Missing ARM64 sysroot: $sysroot" >&2; exit 1; } ;;
    *) echo "Unsupported architecture: $arch" >&2; exit 1 ;;
esac
triplet=$(dpkg-architecture -a "$arch" -qDEB_HOST_MULTIARCH)
compact=${COMPACT:-1}
case "$compact" in
    1) mode=Compact; build=".build/$target-compact" ;;
    0) mode=Verbose; build=".build/$target" ;;
    *) echo "COMPACT must be 0 or 1" >&2; exit 1 ;;
esac
make -B COMPACT="$compact" TARGET="$target" ${sysroot:+ARM64_SYSROOT="$sysroot"}
case "$arch" in
    amd64) machine='Advanced Micro Devices X86-64' ;;
    arm64) machine='AArch64' ;;
    armhf) machine='ARM' ;;
    *) echo "Unsupported ELF architecture: $arch" >&2; exit 1 ;;
esac
readelf -h "$build/LibrarySmokeTest" | grep -F 'Machine:' | grep -F "$machine" >/dev/null
readelf -h "$build/libjacclient.a" | awk -v machine="$machine" '/Machine:/ {n++; if (!index($0,machine)) bad=1} END {exit (!n || bad)}' 
if [[ "$arch" == armhf ]]; then
    # Check every archive member as well as the executable. ARMv6KZ is
    # the ARM1176 core's architecture; reject ARMv7 and newer objects.
    for elf in "$build/LibrarySmokeTest" "$build/libjacclient.a"; do
        readelf -A "$elf" | awk '
            /Tag_CPU_arch:/ {n++; if ($NF !~ /^v[456]([A-Z]+)?$/) bad=1}
            /Tag_ABI_VFP_args:/ {v++; if ($0 !~ /VFP registers/) bad=1}
            END {exit (!n || !v || bad)}' || {
            echo "Unexpected ARM architecture or floating-point ABI: $elf" >&2; exit 1;
        }
    done
    readelf -h "$build/LibrarySmokeTest" | grep -q 'hard-float ABI'
    readelf -l "$build/LibrarySmokeTest" | grep -q '/lib/ld-linux-armhf.so.3]'
fi
out=$(realpath -m .build/packages)
mkdir -p "$out"
work=$(mktemp -d)
target_work=
cleanup() {
    if [[ -n "$target_work" ]]; then sudo rm -rf -- "$sysroot$target_work"; fi
    rm -rf -- "$work"
}
trap cleanup EXIT
stage="$work/debian/jac-client-dev"
libdir="/usr/lib/$triplet"
doc=/usr/share/doc/jac-client-dev
install -d "$stage/DEBIAN" "$stage$libdir/pkgconfig" "$stage/usr/include/jac" "$stage/usr/bin" "$stage/usr/libexec/jac" "$stage$doc/examples/LibrarySmokeTest"
install -m644 ../common/*.h ./*.h "$stage/usr/include/jac/"
# Installed keyword header reports the mode of the packaged static library.
sed -i "s/^#define JAC_CLIENT_COMPACT 0$/#define JAC_CLIENT_COMPACT $compact/" "$stage/usr/include/jac/jac-client-keywords.h"
install -m644 "$build/libjacclient.a" "$stage$libdir/"
install -m755 "$build/LibrarySmokeTest" "$stage/usr/bin/jac-smoketest"
install -m755 jac-spp-helper.py "$stage/usr/libexec/jac/"
install -m644 examples/LibrarySmokeTest/main.c "$stage$doc/examples/LibrarySmokeTest/"
install -m644 README.md "$stage$doc/README.md"
install -m644 packaging/README.md "$stage$doc/packaging.md"
install -m644 ../../LICENSE "$stage$doc/copyright"
cat > "$stage$libdir/pkgconfig/jac-client.pc" <<PC
prefix=/usr
libdir=\${prefix}/lib/$triplet
includedir=\${prefix}/include/jac
Name: JAC client
Description: JSON Automation Console Linux client library
Version: $version
json_mode=$mode
Libs: -L\${libdir} -ljacclient
Cflags: -I\${includedir}
PC
cat > "$work/debian/control" <<CONTROL
Source: jac-client
Section: electronics
Priority: optional
Maintainer: Paul Duke

Package: jac-client-dev
Architecture: any
Description: JAC Linux client development library
CONTROL
if [[ "$arch" == armhf ]]; then
    # The Pi cross-toolchain has no dpkg database. Fail closed if a new
    # shared library appears; do not silently omit its package dependency.
    needed=$(readelf -d "$stage/usr/bin/jac-smoketest" | sed -n 's/.*(NEEDED).*\[\(.*\)\].*/\1/p')
    [[ "$needed" == libc.so.6 ]] || { echo "Unexpected ARMv6 shared libraries: $needed" >&2; exit 1; }
    glibc=$(readelf -V "$stage/usr/bin/jac-smoketest" | awk '/Version needs section/ {needs=1} needs' | grep -oE 'GLIBC_[0-9]+(\.[0-9]+)+' | sort -Vu | tail -1)
    [[ -n "$glibc" ]] || { echo "Missing GLIBC version requirements" >&2; exit 1; }
    deps="libc6 (>= ${glibc#GLIBC_})"
    dpkg --compare-versions "${glibc#GLIBC_}" le 2.36 || { echo "ARMv6 executable exceeds Bookworm GLIBC baseline" >&2; exit 1; }
elif [[ -n "$sysroot" ]]; then
    target_work=$(sudo chroot "$sysroot" mktemp -d /tmp/jac-client-package.XXXXXXXX)
    sudo install -D -m644 "$work/debian/control" "$sysroot$target_work/debian/control"
    sudo install -d "$sysroot$target_work/debian/jac-client-dev/DEBIAN"
    sudo install -D -m755 "$stage/usr/bin/jac-smoketest" "$sysroot$target_work/debian/jac-client-dev/usr/bin/jac-smoketest"
    deps=$(sudo chroot "$sysroot" /bin/sh -c 'cd "$1" && LC_ALL=C dpkg-shlibdeps -O -edebian/jac-client-dev/usr/bin/jac-smoketest' sh "$target_work")
else
    deps=$(cd "$work" && dpkg-shlibdeps -O -edebian/jac-client-dev/usr/bin/jac-smoketest)
fi
deps=${deps#shlibs:Depends=}
[[ -n "$deps" && "$deps" != *$'\n'* ]] || { echo "Could not determine dependencies" >&2; exit 1; }
cat > "$stage/DEBIAN/control" <<CONTROL
Package: jac-client-dev
Version: $version
Architecture: $arch
Maintainer: Paul Duke
Section: electronics
Priority: optional
Depends: $deps, bluez, python3, python3-dbus, python3-gi
Recommends: build-essential, pkg-config
Installed-Size: $(du -sk "$stage" | cut -f1)
Homepage: https://github.com/pduke/JAC
Description: JAC Linux client development library and smoke test
 Static C library, headers, examples and Bluetooth SPP helper.
CONTROL
pkg="jac-client-dev_${version}_${arch}.deb"
dpkg-deb --root-owner-group --build "$stage" "$out/$pkg"
(cd "$out" && sha256sum "$pkg" > "$pkg.sha256")
