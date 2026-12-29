#!/bin/sh
# JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17
set -eu
cd "$(dirname "$0")/.."
python3 tools/generate-keywords.py --check
classes=$(mktemp -d)
trap 'rm -rf -- "$classes"' EXIT HUP INT TERM
javac --release 17 -encoding UTF-8 -d "$classes" \
    app/src/main/java/org/jac/console/protocol/*.java \
    app/src/main/java/org/jac/console/session/*.java \
    app/src/main/java/org/jac/console/application/ConsoleVersion.java \
    app/src/main/java/org/jac/console/application/ScreenModel.java \
    app/src/main/java/org/jac/console/application/Allocation.java tests/SessionTest.java tests/BlockingStreamTest.java \
    app/src/main/java/org/jac/console/transport/UsbSerialSettings.java tests/UsbSerialSettingsTest.java
java -cp "$classes" org.jac.console.session.SessionTest
java -cp "$classes" org.jac.console.session.BlockingStreamTest
java -cp "$classes" org.jac.console.transport.UsbSerialSettingsTest
