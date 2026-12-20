# JAC Android — Phase 6C TCP/IP

Initial native TCP/IP transport and session management; not a release.
This describes the TCP/session subsystem introduced in update 03 and
retained by subsequent updates.
The common C client libraries, wire protocol and Linux console are unchanged.
The complete Android source checkout includes updates 01–10. See the
[Android README](README.md) for the current build and acceptance status.

The session engine uses a transport interface and an independent worker.
TCP uses a nonblocking SocketChannel with TCP_NODELAY, a five-second
connection timeout after hostname resolution, and a bounded 1 MiB pending-
bytes transmit queue. Incoming bytes go through the previous LF/CRLF framer.
CONNECT repeats at one-second intervals while waiting for a valid DATETIME
request, without accumulating retries behind blocked writes. The valid reply
is queued before the session becomes READY. Requests before DATETIME are
not dispatched. Unexpected loss can retry after five seconds; manual
disconnect cancels retries and attempts a 250 ms best-effort drain of the
final DISCONNECT message. As on Linux, a successful enqueue is not proof
of peer receipt.

The UI has Application, Diagnostics and Connection / Device pages. Host, port, selected transport, Bluetooth device, USB serial port and parameters, mode,
automatic connection and reconnection choices are stored in Android
SharedPreferences. Compact is the default, auto-connect initially off,
auto-reconnect initially on. Settings cannot be edited during an active
session. Rotation retains the session in memory; no background service is
installed, so Android process death or force-stop ends it without a
guaranteed DISCONNECT. Android 17 local-network permission is requested
on connect; Android 16 and earlier use normal INTERNET permission.
Both Device and Diagnostics Connect buttons use the same session.
See [Bluetooth](BLUETOOTH.md) and [USB serial](USB.md) for the other
transports. USB uses the same session and blocking-stream adapter as
Bluetooth. Operator-action configuration failures stop retrying; temporary
transport loss follows normal reconnect policy.
Only connect to trusted endpoints; TCP is plaintext and unauthenticated.

Update 07 replaces the initial command-name summary with optional full
RX/TX JSON, INFO and ERROR entries, including original offending requests.
Both diagnostic preferences persist, and the operator can clear, save or
share the bounded log. See [Diagnostics](DIAGNOSTICS.md). From update 04 onward,
the Application page renders the supported text, button and layout
requests and handles button ACTION events, GETCONSOLE and SETTITLE.
See [GUI.md](GUI.md) for the implemented subset and presentation controls. DATETIME accepts Java
ZoneId identifiers, which may differ from the full set accepted by GLib.
The phone's current zone is captured at session start.

## Host tests
From the JAC repository root:
```bash
cd ~/Documents/WebSites/gethub/JAC/consoles/Android &&
sh tests/test-protocol.sh &&
sh tests/test-screen.sh &&
sh tests/test-session.sh &&
./gradlew assembleDebug
```
The session suite uses real loopback TCP sockets in Compact and Verbose
modes, a fixed test clock, handshake retry, invalid timezone, stale input,
post-handshake DATETIME, disconnect, five-second reconnect, and an
artificial blocked transport to verify bounded pending bytes. Device
testing is separate and is required.

## Physical acceptance
Build the existing Linux example if it isn't already built. From the
repository root, in a separate terminal on the client machine:
```bash
cd ~/Documents/WebSites/gethub/JAC/libraries/Linux/examples/jcalc-linux &&
make &&
./jcalc-linux --tcp 50000
```
Do not run a second listener on the same port. Select Compact unless the
client library was built in Verbose mode.

Install the Android debug APK and run it. Set the client host address
(not localhost), port 50000, and matching JSON mode in Connection / Device; connect.
The console should switch to Application after synchronization and render
the calculator from the client description. Buttons send ACTION replies
to the Linux application; Diagnostics shows CONNECT, DATETIME and screen
construction request names. Test rotation while
connected, manual disconnect, automatic reconnect after the listener
returns, and persisted connection settings. Physical TCP/IP connection
and calculator operation passed on Android 16 on December 17, 2026;
Android 17 permission behavior and wider physical regression remain open.
