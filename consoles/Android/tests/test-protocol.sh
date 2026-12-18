#!/bin/sh
# JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17
# Compile and run pure Java protocol regression tests without Gradle or Android.
set -eu
cd "$(dirname "$0")/.."
python3 tools/generate-keywords.py --check
classes=$(mktemp -d)
trap 'rm -rf -- "$classes"' EXIT HUP INT TERM
javac --release 17 -encoding UTF-8 -d "$classes" \
    app/src/main/java/org/jac/console/protocol/*.java tests/ProtocolTest.java
java -cp "$classes" org.jac.console.protocol.ProtocolTest
