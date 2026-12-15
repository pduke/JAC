#!/usr/bin/env bash
# JAC - Paul Duke - MIT
set -euo pipefail
cd "$(dirname "$0")/.."
common=../common
sketch=examples/Calculator
for board in UNO NANO; do
for mode in 0 1; do
    out=.build/test-calculator-$board-$mode
    mkdir -p "$out"
    flags=(-DARDUINO_AVR_$board -DJAC_CLIENT_COMPACT=$mode -Wall -Wextra -Werror)
    for f in jac-client-tx jac-client-rx jac-client-strings; do
        "${CC:-cc}" -std=c99 "${flags[@]}" -c "$common/$f.c" -o "$out/$f.o"
    done
    "${CC:-cc}" -std=c99 "${flags[@]}" -c "$sketch/calculator.c" -o "$out/calculator.o"
    for f in JACClient.cpp tests/calculator-test.cpp "$sketch/Calculator.ino"; do
        "${CXX:-c++}" -std=c++11 "${flags[@]}" -DF_CPU=16000000UL -Itests -I. -I"$common" -I"$sketch" -x c++ -c "$f" -o "$out/$(basename "$f").o"
    done
    "${CXX:-c++}" "$out"/*.o -lm -o "$out/test"
    "$out/test"
done
done
