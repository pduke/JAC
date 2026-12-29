#!/usr/bin/env bash
# JAC - JSON Automation Console | MIT | Paul Duke
# Build standalone Linux source distributions from the working source tree.
set -euo pipefail
export LC_ALL=C
cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
if [[ ${1:-} == console ]]; then
    default_version=$(sed -n 's/^#define JAC_RELEASE_VERSION "\([^"]*\)".*/\1/p' consoles/Linux/jac-version.h)
else
    default_version=1.0.0
fi
version=${JAC_PACKAGE_VERSION:-$default_version}
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+([.-][A-Za-z0-9.+~-]+)?$ ]] || { echo 'Invalid source package version' >&2; exit 1; }
case ${1:-} in
    console)
        component=consoles/Linux
        name=jac-console-source-$version
        files=(LICENSE .gitignore packaging/build-source.sh
            protocol/JAC-Protocol.md docs/Client-Applications-and-Security.md
            assets/icons/jac-icon* "$component"/*.c "$component"/*.h
            "$component"/Makefile "$component"/assets/* "$component"/packaging/*
            libraries/Linux/jac-rfcomm-socket.h libraries/common/jac-client-keywords.h tests/linux-*.md tests/linux-*-transport-test.c tests/linux-compact-test.c tests/linux-log-retention-test.c tests/linux-bluetooth-pairing-test.c tests/linux-theme-test.c tests/linux-theme-gtk-test.c tests/console-version-test.sh)
        ;;
    client)
        component=libraries/Linux
        name=jac-client-source-$version
        files=(LICENSE .gitignore packaging/build-source.sh
            protocol/JAC-Protocol.md docs/Client-Applications-and-Security.md
            "$component"/*.c "$component"/*.h "$component"/*.py
            "$component"/Makefile "$component"/README.md "$component"/packaging/*
            "$component"/examples/jsmoke-linux/main.c "$component"/tests/*.c
            "$component"/tests/*.py "$component"/images/*
            libraries/common/*.c libraries/common/*.h libraries/common/Makefile
            libraries/common/README.md tests/client-*-test.c tests/linux-*.md
            consoles/Linux/packaging/README.md)
        ;;
    *) echo 'Usage: build-source.sh console|client' >&2; exit 1 ;;
esac
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
stage="$work/$name"
mkdir -p "$stage"
for f in "${files[@]}"; do
    [[ -f "$f" && ! -L "$f" ]] || { echo "Missing or invalid source file: $f" >&2; exit 1; }
    cp --parents -- "$f" "$stage/"
done
cp "$component/packaging/SOURCE.md" "$stage/README.md"
out="$component/.build/packages"
mkdir -p "$out"
tar -C "$work" -czf "$work/$name.tar.gz" "$name"
# Only publish completed archives; checksum names are relative for easy verification.
mv "$work/$name.tar.gz" "$out/"
(cd "$out" && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256")
printf 'Source package: %s/%s/%s.tar.gz\n' "$PWD" "$out" "$name"
