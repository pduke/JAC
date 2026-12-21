# JAC Android — Phase 6B protocol engine

This describes the Android-independent Java implementation introduced in
update 02, retained by the current console. It implements
the flat, string-valued JSON boundary, using the Linux console parser and
protocol draft 0.21 as the reference. It did not change the existing
Linux console, common client library or wire protocol.

The package org.jac.console.protocol contains:

- Protocol: flat JSON parsing, request and reply direction validation,
  serialization, explicit Compact/Verbose selection (Compact default),
  and dictionary-driven keyword conversion. Command-specific fields and
  value semantics are handled by application dispatchers,
  not by this boundary parser.
- Keywords: generated from libraries/common/jac-client-keywords.h, preserving
  all assigned and retired codes.
- LineFramer: bounded, byte-oriented LF/CRLF framing with strict UTF-8,
  empty-line suppression, one error per discarded NUL/oversize frame,
  and reset of partial input on disconnection. Update 07 captures malformed
  framed requests for the diagnostic log, including byte escapes and
  bounded over-limit prefixes. Call from one ordered
  receiver, without reentrant listener callbacks.

The maximum incoming and translated message length is 65,536 UTF-8 bytes
(excluding LF or terminal CRLF). JSON field names must be uppercase ASCII,
unique and nonempty. NUL and invalid Unicode are rejected. Unknown verbose
request fields are accepted by the boundary parser, to be checked later at
command dispatch. Compact conversion rejects unknown keywords, substitutes
only protocol fields and the selected enum values, and preserves literal
text, numeric strings, colors and other data as in the Linux implementation.

## Test on Debian

From the repository root:

```bash
cd ~/Documents/WebSites/gethub/JAC/consoles/Android && sh tests/test-protocol.sh
```

The script requires Python 3 and a full JDK 17 (or a later JDK with Java 17
cross-compilation support). It does not require Android SDK, Gradle, a phone
or emulator. It checks the generated dictionary against the authoritative
header and runs all Linux compact vectors plus Android identification,
Unicode, malformed messages, duplicate keys, UTF-8 byte-limit and framing
recovery tests. The tests use a temporary output directory.

When changing the permanent C keyword dictionary, regenerate the Java
dictionary from the Android project directory:

```bash
cd ~/Documents/WebSites/gethub/JAC/consoles/Android &&
python3 tools/generate-keywords.py && sh tests/test-protocol.sh
```

Keep the generated Java file committed. Do not edit its mappings by hand.
Run the verification script before builds until it becomes part of the
Android build's normal verification tasks.

## Scope

This protocol package does not implement device APIs, transport lifecycle,
widget rendering or diagnostic policy. Subsequent Android updates added
the [TCP session](TCP.md) and [initial widget renderer](GUI.md).
Update 07 adds the [operator diagnostics log](DIAGNOSTICS.md). Update 11
adds native switch, checkbox, edit and slider dispatch/interaction and
integrates the existing edit-log policy. Remaining widgets and services are
still in development.

Draft 0.22 adds LOGWRITE (LW), with a required TEXT field and no reply.
The session handles it independently of ScreenModel after DATETIME readiness.
The shared compact dictionary now has 113 permanent codes.
