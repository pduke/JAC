#!/bin/sh
# JAC - Paul Duke - MIT. Verify the actual linked demo, not the archive.
set -eu
nm_tool=$1
elf=$2
symbols=$($nm_tool -S --defined-only "$elf")
# The demo uses exactly these six public values, some repeatedly.
for item in CENTER:7 LARGE:6 SMALL:6 MEDIUM:7 ON:3 OFF:4; do
    name=${item%:*}
    bytes=${item#*:}
    [ "${3:-0}" != 1 ] || bytes=3
    hex=$(printf '%x' "$bytes")
    printf '%s\n' "$symbols" | awk -v name="jac_value_$name" -v size="$hex" '
        $NF == name { n++; actual=$2; sub(/^0+/, "", actual); if (actual != size || $3 ~ /^[bBdD]$/) bad=1 }
        END { exit !(n == 1 && !bad) }' || { echo "Wrong storage/count for $name" >&2; exit 1; }
done
count=$(printf '%s\n' "$symbols" | awk '$NF ~ /^jac_value_/ { n++ } END { print n+0 }')
[ "$count" -eq 6 ] || { echo "Expected six live public strings, found $count" >&2; exit 1; }
for name in ID TEXT STATE DATETIME; do
    printf '%s\n' "$symbols" | awk -v name="jac_wire_$name" '$NF == name { n++; if ($3 ~ /^[bBdD]$/) bad=1 } END { exit !(n == 1 && !bad) }' || { echo "Wrong storage/count for wire token $name" >&2; exit 1; }
done
if printf '%s\n' "$symbols" | grep -q ' jac_wire_GETEDIT$'; then
    echo 'Unused wire token GETEDIT was retained' >&2; exit 1
fi
printf '%s\n' "$symbols" | awk '$NF ~ /^jac_(value|wire)_/ { if ($3 ~ /^[bBdD]$/) bad=1 } END { exit bad }' || { echo 'A shared string occupies SRAM' >&2; exit 1; }
echo 'Shared-string link check passed: six public values, shared wire tokens, unused strings discarded.'
