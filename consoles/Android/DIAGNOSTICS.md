# JAC Android — Diagnostics (updates 07–08)

Both native consoles now share an operator presentation. Android supports
application protocol requests as they are implemented, but does not reproduce
manual JSON staging, injection, simulated errors or test-suite painting.
Those controls are retained only in the optional Linux developer build.

## Operator controls

- **Log communications**: default off. When enabled, log accepted incoming
  REQ messages and successfully queued outgoing REP messages. Both Compact
  and Verbose wire messages are displayed as readable Verbose JSON with all
  parameters, subject to the edit-field redaction rule. TX entries describe
  queue acceptance, not confirmed physical peer receipt; the activity LEDs
  continue to indicate actual byte transfer.
- **Ignore errors**: default off. Suppress new ERROR entries and their
  original request text, not error counting or recovery. INFO entries
  (including connection state transitions) are always recorded.
- **Clear**: clear the current log, without changing the running error count.
- **Save**: open Android's document picker to save a timestamp-named UTF-8
  text file at an operator-selected location.
- **Share**: open Android's native share chooser with a UTF-8 text file
  attachment. Use an available email, messaging or file-sharing application.
  No broad storage permission or additional library is required.
- **Connect / Disconnect**: same selected transport, endpoint and session as
  Connection / Device. Reconnect directly without expanding navigation;
  successful synchronization opens the application page. Connecting and
  retrying can also be cancelled.
- **Error counter**: green at zero, red otherwise; double-tap the counter
  on the bottom status line to reset independently of the log.
  Expand the title-bar controls if the status line is hidden.

Update 09 records the selected endpoint at connection start and includes
the actual transport exception message when supplied by the system.
Both checkboxes are saved immediately in local preferences and restored
before automatic connection. Diagnostics remain available disconnected;
a new session or automatic reconnection does not clear the log or running
error count. Clearing or disconnecting does not alter preferences.
The duplicate RX/TX/error row was removed in update 08. Internal message
counts retain their prior per-session semantics. The log and error counter
persist through Activity recreation (including rotation),
not application process death. Save or share to retain a copy after exit.

## Retention and display

Entries have local-time timestamps with milliseconds, RX/TX/INFO/ERROR
labels, and full values. Errors are red in the native scrolling list.
The console only refreshes the list while Diagnostics is visible and caps
frequent refreshes to approximately five per second; entry capture remains
independent of display rate. The list follows the newest entries when
the operator is at the end.

Retain up to 1000 entries and 1,048,576 UTF-16 code units of entry text;
evict whole oldest entries when either limit is reached. These limits
are local Android resource safeguards, not protocol limits. The save/share
operation takes an immutable snapshot at the tap, so a clear or incoming
traffic while exporting does not modify that snapshot. Sharing creates a
private cache file exposed by a non-exported, read-only content provider
with a temporary read grant to the receiving application. Keep at most
five recent share files under the app's cache directory; on subsequent
shares, discard previous files over 24 hours old. Android may reclaim
cache files sooner. Saved files are independent of that cache.

## Protocol error and privacy policy

Follow [protocol section 8.2](../../protocol/JAC-Protocol.md#82-communications-log).
Routine diagnostic copies redact TEXT of accepted edit controls whose
effective LOG policy is NO (including passwords by default), while keeping
the underlying wire values intact. Update 11 integrates native edit widgets
with this tested policy; routine ADDEDIT, SETEDIT, GETEDIT replies and user
ACTION messages are covered by host session tests. Physical masking and log
export acceptance remain to be verified. Successful BLANK and session reset clear control policies.
Ignored pre-handshake application messages are not logged as accepted
requests.

Errors associated with a request preserve the original received line
(including Compact keywords, unrecognized fields, trailing characters,
or protected data) rather than its translated form. Invalid UTF-8 bytes
and literal NUL bytes appear as hexadecimal escapes. Malformed frames
within the receiver limit are captured through the terminator; an oversized
frame cannot be retained in full without unbounded buffering, so its
captured prefix is retained and discarded overflow is explicitly marked.
Incomplete nonterminated frames are discarded on connection reset.
The underlying receiver limit remains 64 KiB of UTF-8 per message.

The protocol deliberately retains unredacted rejected requests unless
Ignore errors was enabled when the error occurred; enabling it later does
not remove recorded entries. Saved and shared files contain the retained
displayed entries, including errors. No warning dialog is added on export.

## Verification

Run the existing protocol, screen and session test scripts before building
the debug APK. All 688 host checks passed on December 18 (439 protocol, 51 screen,
198 TCP/session/diagnostics). These exercise full Verbose/Compact diagnostic
representations, timestamping, suppression and counting, redaction,
clear/reset independence, snapshot stability, entry/character limits,
session reuse, and malformed frame capture.

Physical acceptance on the OnePlus:

1. Connect with Log communications off. Verify INFO entries and continued
   calculator operation. Enable Log communications and press calculator
   keys; check complete RX/TX JSON and timestamps.
2. Toggle logging off; existing entries remain, new RX/TX entries stop.
   Turn it on again and disconnect/reconnect; the log is not reset.
3. Clear the log and confirm the error count is unaffected. Double-tap
   the error counter and confirm the log is unaffected.
4. Save the log and open the resulting text file. Share a log using the
   Android share sheet and verify the received attachment matches the
   captured log. Cancel a save/share and confirm normal operation.
5. Rotate, restart, and confirm preference persistence. Exercise the
   calculator while the Diagnostics page is hidden and after switching
   between pages.

On December 18, the operator confirmed the file picker, Save and Share
work on the OnePlus 11. Screen-off sleep was observed to disconnect TCP;
automatic recovery resynchronized and the Linux client rebuilt its
previous hardware information page. The log recorded 108 ms from
CONNECTING to the last screen-construction command in one recovery,
not a display-paint measurement. With auto-reconnect disabled, the
connection remained lost on wake. The behavior was accepted as normal;
no sleep-specific or navigation-policy changes were made.
Update 09 adds the connection shortcut and transport exception details.
Update 10 uses the same controls for USB serial. Missing devices and link
loss are transport failures; denied permission, unsupported settings and
ambiguous port identity stop automatic retries and require operator action.
The initial physical USB calculator demonstration was successful; broader
USB acceptance remains pending.

## Separate application text log

LOGWRITE text belongs to Application Log, not Communications Log.
Accepted LOGWRITE payloads are redacted in routine communications copies;
errors retain the original rejected frame per existing policy. Operator
Clear, Copy, Save and Share on Application Log do not affect Diagnostics.
