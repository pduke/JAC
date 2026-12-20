#!/usr/bin/env bash
# JAC - Paul Duke - MIT
set -euo pipefail
cd "$(dirname "$0")/.."
common=${1:-.build/libraries/JACClient/src}
sketch=examples/jcalc-arduino
# Both modes must be configured in the library header, never by -D.
grep -qx '#define JAC_CLIENT_COMPACT 1' "$common/jac-client-keywords.h"
if printf '#include "jac-client-keywords.h"\n' |     "${CC:-cc}" -I"$common" -DJAC_CLIENT_COMPACT=1 -E -x c - > /dev/null 2>.build/compact-override.log; then
    echo "External mode definition was unexpectedly accepted" >&2
    exit 1
fi
grep -q 'Set JAC_CLIENT_COMPACT in jac-client-keywords.h' .build/compact-override.log
# A sketch cannot override the setting before including the public API either.
if printf '#define JAC_CLIENT_COMPACT 0\n#include "JACClient.h"\n' |     "${CXX:-c++}" -Itests -I"$common" -E -x c++ - > /dev/null 2>.build/compact-override.log; then
    echo "Sketch mode definition was unexpectedly accepted" >&2
    exit 1
fi
grep -q 'Set JAC_CLIENT_COMPACT in jac-client-keywords.h' .build/compact-override.log
verbose=.build/test-calculator-verbose-src
mkdir -p "$verbose"
cp "$common"/* "$verbose/"
sed -i 's/^#define JAC_CLIENT_COMPACT 1$/#define JAC_CLIENT_COMPACT 0/' "$verbose/jac-client-keywords.h"
for board in UNO NANO PICO2W ESP32 ESP32_ALT; do
for mode in 0 default; do
    out=.build/test-calculator-$board-$mode
    mkdir -p "$out"
    if [[ $board == PICO2W ]]; then
        flags=(-DARDUINO_RASPBERRY_PI_PICO_2W -Wall -Wextra -Werror)
        clock=150000000UL
    elif [[ $board == ESP32 ]]; then
        flags=(-DARDUINO_ESP32_DEV -Wall -Wextra -Werror)
        clock=240000000UL
    elif [[ $board == ESP32_ALT ]]; then
        flags=(-DARDUINO_ARCH_ESP32 -DCONFIG_IDF_TARGET_ESP32=1 -Wall -Wextra -Werror)
        clock=240000000UL
    else
        flags=(-DARDUINO_AVR_$board -Wall -Wextra -Werror)
        clock=16000000UL
    fi
    if [[ $mode == default ]]; then flags+=(-DEXPECT_DEFAULT_COMPACT=1); src=$common; else src=$verbose; fi
    for f in jac-client-tx jac-client-rx jac-client-strings; do
        "${CC:-cc}" -std=c99 "${flags[@]}" -c "$src/$f.c" -o "$out/$f.o"
    done
    "${CC:-cc}" -std=c99 "${flags[@]}" -c "$sketch/calculator.c" -o "$out/calculator.o"
    for f in "$src/JACClient.cpp" tests/calculator-test.cpp "$sketch/jcalc-arduino.ino"; do
        "${CXX:-c++}" -std=c++11 "${flags[@]}" -DF_CPU=$clock -Itests -I"$src" -I"$sketch" -x c++ -c "$f" -o "$out/$(basename "$f").o"
    done
    "${CXX:-c++}" "$out"/{jac-client-tx,jac-client-rx,jac-client-strings,calculator,JACClient.cpp,calculator-test.cpp,jcalc-arduino.ino}.o -lm -o "$out/test"
    "$out/test"
done
done
