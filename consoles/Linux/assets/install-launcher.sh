#!/usr/bin/env bash
# JAC - JSON Automation Console
#
# File:        install-launcher.sh
# Description: Install per-user desktop launcher and application icons.
#
# Author:      Paul Duke
# Created:     2026-11-30
# Project:     https://github.com/pduke/JAC
# License:     MIT
#
# SPDX-License-Identifier: MIT

set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
linux=$(cd -- "$here/.." && pwd)
root=$(cd -- "$linux/../.." && pwd)
if [[ ! -x "$linux/jac" ]]; then
    printf 'Build JAC first: make -C "%s"\n' "$linux" >&2
    exit 1
fi
data=${XDG_DATA_HOME:-"$HOME/.local/share"}
icons="$data/icons/hicolor"
install -Dm644 "$root/assets/icons/jac-icon.svg" "$icons/scalable/apps/org.jac.console.svg"
for size in 16 24 32 48 64 128 256 512; do
    install -Dm644 "$root/assets/icons/jac-icon-$size.png" "$icons/${size}x${size}/apps/org.jac.console.png"
done
# Desktop Entry Exec quoting: escape backslashes, quotes, dollars and backticks;
# double percent signs so they cannot be interpreted as field codes.
python3 - "$here/org.jac.console.desktop" "$linux/jac" "$data/applications/org.jac.console.desktop" <<'PY'
import pathlib, sys
src, exe, dst = sys.argv[1:]
exe = exe.replace('%', '%%')
exe = ''.join('\\' + c if c in '\\"$`' else c for c in exe)
exe = exe.replace('\\', '\\\\')
content = pathlib.Path(src).read_text().replace('Exec=jac\n', 'Exec="' + exe + '"\n')
p = pathlib.Path(dst)
p.parent.mkdir(parents=True, exist_ok=True)
p.write_text(content)
p.chmod(0o644)
PY
if command -v update-desktop-database >/dev/null; then
    update-desktop-database "$data/applications"
fi
if command -v gtk-update-icon-cache >/dev/null && [[ -f "$icons/index.theme" ]]; then
    gtk-update-icon-cache -f "$icons" || true
fi
printf 'JAC launcher installed. Search for JAC in GNOME Applications.\n'
