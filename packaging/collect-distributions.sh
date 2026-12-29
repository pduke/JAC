#!/usr/bin/env bash
# JAC - Paul Duke - MIT
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
console_version=$(sed -n 's/^#define JAC_RELEASE_VERSION "\([^"]*\)".*/\1/p' consoles/Linux/jac-version.h)
files=(consoles/Linux/.build/packages/jac-console_${console_version}_{amd64,arm64}.deb
       libraries/Linux/.build/packages/jac-client-dev_1.0.0_{amd64,arm64,armhf}.deb
       consoles/Linux/.build/packages/jac-console-source-${console_version}.tar.gz
       libraries/Linux/.build/packages/jac-client-source-1.0.0.tar.gz
       downloads/JACClient-{AVR,Arduino}.zip)
mkdir -p .build
stage=$(mktemp -d .build/dist.XXXXXXXX)
trap 'rm -rf -- "$stage"' EXIT
for f in "${files[@]}"; do
    [[ -s "$f" ]] || { echo "Missing package: $f" >&2; exit 1; }
    cp -- "$f" "$stage/"
done
(cd "$stage" && sha256sum -- *.deb *.tar.gz *.zip > SHA256SUMS && sha256sum -c SHA256SUMS)
mkdir -p .build/distributions
# Publish only the known files; do not delete unrelated user files.
for f in "$stage"/*; do mv -- "$f" .build/distributions/; done
printf 'Nine development packages and SHA256SUMS: %s/.build/distributions/\n' "$PWD"
