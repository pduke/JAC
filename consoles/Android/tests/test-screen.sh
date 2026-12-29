#!/bin/sh
# JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17
set -eu
cd "$(dirname "$0")/.."
classes=$(mktemp -d)
trap 'rm -rf -- "$classes"' EXIT HUP INT TERM
javac --release 17 -encoding UTF-8 -d "$classes" \
    app/src/main/java/org/jac/console/protocol/*.java \
    app/src/main/java/org/jac/console/application/ConsoleVersion.java \
    app/src/main/java/org/jac/console/application/ScreenModel.java \
    app/src/main/java/org/jac/console/application/Allocation.java \
    app/src/main/java/org/jac/console/application/AppTheme.java tests/ScreenTest.java tests/AppThemeTest.java
java -cp "$classes" org.jac.console.application.ScreenTest
java -cp "$classes" org.jac.console.application.AppThemeTest
