# JAC Android — native console, Phase 6

<img src="images/oneplus-calculator-update05.webp" alt="OnePlus 11 running the actual Android development console with the Linux calculator client, update 05" width="40%" align="right">

JAC for Android is a native Java application using Android Views, not a
WebView or a calculator port. It implements the same flat JSON wire protocol
as the Linux console, with Compact as the default and Verbose available.
The client constructs the application screen dynamically; the client owns
the calculations and application state.

On December 17, 2026, development updates 01–06 progressed from a native
Android smoke test to a working scientific calculator over TCP/IP on a
physical OnePlus 11 (CPH2451, ARM64, Android 16/API 36). The existing
[Linux Calculator](../../libraries/Linux/examples/jcalc-linux/README.md)
ran on the Debian i5-12600K client host with no changes to its source or the
wire protocol. The screenshot is from update 05; the operator subsequently
approved the appearance of update 06, which refined the toolbar, LEDs,
navigation order and bottom status line.

This is a development checkpoint toward JAC 1.0, not a production release.
Update 09 introduces native Bluetooth Classic SPP with Android-managed
pairing and UUID/SDP lookup. On December 19 the operator verified SPP
calculator operation with a Pi 4, Pi Zero W, Intel i5 and a 16 MHz
ATmega328P with an HC-06 UART bridge. Update 10 adds USB host serial;
the operator reported successful initial USB serial calculator operation
on December 19 with the same ATmega328P via a USB-to-UART adapter. Broader
USB hardware and reconnect acceptance remain open. Update 11 adds native
switches, checkboxes, editable fields and integer sliders, with GET/SET and
operator events in both wire modes. The jclock-avr application is the initial
physical acceptance target; it requires no client modifications. Remaining
widget and console-service compatibility and broader acceptance tests remain open.

<br clear="all">

## Development environment

The project builds entirely from the Linux command line. Android Studio
and a virtual phone/emulator are not needed. The tested development host
is Debian 12 (Bookworm), x86-64.

| Component | Installed / pinned version |
| --- | --- |
| OpenJDK | 17.0.19 (full JDK, including javac) |
| Android SDK platform | 37.0 |
| Android SDK build-tools | 37.0.0 |
| Android platform-tools / ADB | 37.0.3 |
| Gradle wrapper | 9.6.1 |
| Android Gradle Plugin | 9.5.3 |
| Minimum Android API | 26 |
| Compile / target SDK | 37 |

These are the versions used or selected for this development checkpoint,
not a recommendation to automatically upgrade to later releases.
The minimum API is a build setting, not a claim of physical testing of
all Android versions. Android 17 behavior has not been verified on hardware.
A network connection is needed for initial Gradle dependency resolution.
Use the official Android SDK under `$HOME/Android/Sdk` and the Debian JDK.

If needed, install the full JDK and prerequisite command-line utilities:

```bash
cd ~/Documents/WebSites/gethub/JAC &&
sudo apt install openjdk-17-jdk python3 unzip
```

Set the SDK/JDK environment in the shell used for builds:

```bash
cd ~/Documents/WebSites/gethub/JAC/consoles/Android &&
export JAVA_HOME=/usr/lib/jvm/java-17-openjdk-amd64 &&
export ANDROID_HOME="$HOME/Android/Sdk" &&
export PATH="$JAVA_HOME/bin:$ANDROID_HOME/cmdline-tools/latest/bin:$ANDROID_HOME/platform-tools:$PATH" &&
java -version &&
javac -version &&
adb version
```

The SDK, Gradle download and device-specific settings are not included in
Git. The official generated Gradle wrapper scripts, JAR and pinned
properties belong in Git. In a source checkout containing the wrapper,
use it directly. If reconstructing the initial project without the wrapper,
generate it once using the verified Gradle installation:

```bash
cd ~/Documents/WebSites/gethub/JAC/consoles/Android &&
"$HOME/.local/opt/gradle-9.6.1/bin/gradle" wrapper \
  --gradle-version 9.6.1 --distribution-type bin \
  --gradle-distribution-sha256-sum 9c0f7faeeb306cb14e4279a3e084ca6b596894089a0638e68a07c945a32c9e14
```

## Regression tests and debug APK

```bash
cd ~/Documents/WebSites/gethub/JAC/consoles/Android &&
sh tests/test-protocol.sh &&
sh tests/test-screen.sh &&
sh tests/test-session.sh &&
./gradlew assembleDebug
```

The independent host suites passed 603 checks on December 17. Update 07
adds diagnostics and malformed-frame tests: 688 checks passed in the
host environment (439 protocol, 51 screen and 198 session/diagnostics). Update 09 extends coverage to 830 host checks (439 protocol, 51 screen,
316 TCP/stream/session and 24 blocking-stream checks). Update 10 passes
1049 checks (439 protocol, 51 screen, 321 TCP/stream/session, 24 blocking
stream and 214 USB settings/selection checks). The latter exercise pure
Java configuration and session behavior, not Android USB hardware. Update 11
passes 1205 host checks (439 protocol, 95 screen, 433 TCP/stream/session,
24 blocking stream and 214 USB configuration checks), including switch/check,
edit and slider validation, GET/SET, stale instance and routine log redaction.
The Update 11 host tests ran with Java 21 compiler source/target 17; the pinned
JDK 17/Android SDK build and native View hardware testing remain to be verified. These tests do not
require an Android device and do not exercise actual
Android View layout. The APK built and ran on the physical phone during
operator testing; the full native widget and transport regression matrix
remains open.

Enable Developer Options and USB debugging on the phone and authorize the
development computer. With one authorized device connected:

```bash
cd ~/Documents/WebSites/gethub/JAC/consoles/Android &&
adb devices -l &&
adb install -r app/build/outputs/apk/debug/app-debug.apk &&
adb shell am start -n org.jac.console/.MainActivity
```

The APK is signed with the local development debug key, not a production
signing key. The application ID is `org.jac.console`. Do not commit local
build outputs, APK signing keys, credentials or local SDK configuration.

## Identifying a console build

Open Connection / Device and read the version at the right of the Appearance
heading. The development version is shared with Linux; it began at 0.0.0.42.
The APK versionName is derived from `ConsoleVersion.java`; versionCode must
increase monotonically for updates (currently 43).
The default title and GETCONSOLE use the same version.

## Application appearance (Phase 7)

Select Application theme on the Connection / Device page. Normal, Dark,
and High Contrast match Linux's operator options. The selection is
local and persists across launches; there is no reconnection or required
firmware change. See [GUI theme details](GUI.md#operator-application-themes-phase-7).

Phase 7 host regression: 95 screen/allocation, theme preference/color
checks, 445 protocol, 473 TCP/stream/session, 24 blocking-stream, and
214 USB settings checks passed using Java 21 source/target 17. This is
not a native Android SDK build or physical rendering test.

## Connect to an existing Linux client

On a Linux host with the current JAC development library installed:

```bash
cd ~/Documents/WebSites/gethub/JAC/libraries/Linux/examples/jcalc-linux &&
make &&
./jcalc-linux --tcp 50000
```

Use a trusted local network; JAC TCP/IP is not encrypted or authenticated.
In the Android Connection / Device page enter the Linux host's reachable
IP address, port 50000 and Compact JSON (or Verbose if the client was built
in that mode). Tap Connect. The console synchronizes via CONNECT/DATETIME
and opens the client-defined application screen. Test the calculator,
Info and Easy as π, and use Diagnostics to inspect the log and counters.
Update 07 adds Log communications, Ignore errors, Clear, Save and Share;
the operator verified Save and Share on the OnePlus 11. Update 08 removes
the duplicate message/error-counter row and the two informational lines
under Connect. See [Diagnostics](DIAGNOSTICS.md) for the operator behavior.
All timing displayed by the calculator is Linux client timing, not Android
execution time.

Automatic connection and reconnection preferences, host, port, and JSON
mode are saved locally. A live session survives Activity recreation on
rotation, but there is no foreground service; do not assume that Android
will keep a background process or transport alive indefinitely.

## Bluetooth Classic SPP

Select Bluetooth in Connection / Device, pair with the running SPP client
in Android Bluetooth settings, then Select paired device and Connect.
Device selection and the last transport are saved independently of TCP
host/port. See [Bluetooth setup and physical acceptance](BLUETOOTH.md)
for the four physical demonstrations, controller recovery observations,
and HC-06 configuration.
Diagnostics also has a Connect/Disconnect button, using the same session
and connection settings without expanding the navigation toolbar.

## USB serial

Select USB serial under Connection / Device, attach a supported USB serial
adapter using a USB-C host/OTG connection, select its port, set the serial
parameters, and tap Connect. Android asks for device permission when needed.
The pinned MIT-licensed usb-serial-for-android 3.12.0 dependency is fetched
from JitPack on the first build. See [USB serial](USB.md) for setup, driver
support, reconnect behavior and the physical test plan.

## Operator presentation

The client title and the three connection/activity LEDs remain visible in
both presentation modes. The larger connection LED is red when disconnected,
green when synchronized, and amber in transitional states; TX is amber and
RX blue when actual transport bytes move (gray when idle).

The navigation order matches the Linux console: Application, Application Log, Diagnostics,
Connection / Device. Tap the rightmost chevron to collapse or expand the
navigation icons and bottom connection/error status line together.
The chosen mode is remembered. The console retains its selected page,
client screen and connection across this local presentation change.

## Implementation notes

- [Protocol engine](PROTOCOL.md): Java parser, framing and generated dictionary.
- [TCP/IP and session](TCP.md): transport interface, handshake, bounded output
  queue and diagnostics.
- [Bluetooth Classic SPP](BLUETOOTH.md): paired devices, native RFCOMM, permissions and tests.
- [USB serial](USB.md): USB host, chipset drivers, permission and acceptance tests.
- [Native GUI and presentation](GUI.md): implemented request subset, layout,
  events, controls and test plan.
- [Diagnostics](DIAGNOSTICS.md): complete message logging, filters, error
  counter, retention, save and share.
- [Phase 6 checkpoint](../../docs/Phase-6.md): next steps and release work.

The Android launcher uses the original JAC icon with an adaptive navy
background and centered artwork, derived from the existing PNG in
`assets/icons/`. See the [branding notes](../../docs/branding/README.md).

The Java application source uses the MIT license. The three GNOME Adwaita
navigation icons are separately licensed under CC BY-SA 3.0 US; source
artwork and attribution are included in `artwork/adwaita/` and
`app/src/main/assets/licenses/`.
