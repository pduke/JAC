#!/bin/sh
# JAC - JSON Automation Console | Paul Duke | MIT
set -eu
cd "$(dirname "$0")/.."
linux=$(sed -n 's/^#define JAC_RELEASE_VERSION "\([^"]*\)".*/\1/p' consoles/Linux/jac-version.h)
printf '%s\n' "$linux" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$'
android_file=consoles/Android/app/src/main/java/org/jac/console/application/ConsoleVersion.java
if [ -f "$android_file" ]; then
    android=$(sed -n 's/^[[:space:]]*public static final String VERSION = "\([^"]*\)";/\1/p' "$android_file")
    test "$linux" = "$android"
    printf 'Linux and Android console version: %s\n' "$linux"
else
    printf 'Linux source archive version: %s\n' "$linux"
fi
