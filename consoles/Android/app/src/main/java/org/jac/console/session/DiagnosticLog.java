/*
 * JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-18
 * Console-lifetime communication diagnostics, independent of Android and transport.
 */
package org.jac.console.session;

import java.time.Clock;
import java.time.ZonedDateTime;
import java.time.format.DateTimeFormatter;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Objects;
import java.util.Set;
import org.jac.console.protocol.Protocol;

public final class DiagnosticLog {
    public static final int MAX_ENTRIES = 1000;
    // UTF-16 code-unit budget bounds the retained heap, including escaped invalid bytes.
    public static final int MAX_CHARS = 1024 * 1024;
    private static final DateTimeFormatter STAMP = DateTimeFormatter.ofPattern("HH:mm:ss.SSS");
    public enum Kind { RX, TX, INFO, ERROR }
    public static final class Entry {
        public final Kind kind;
        public final String text;
        private Entry(Kind kind, String text) { this.kind = kind; this.text = text; }
    }
    public static final class Snapshot {
        public final long revision;
        public final List<Entry> entries;
        private Snapshot(long revision, List<Entry> entries) {
            this.revision = revision; this.entries = Collections.unmodifiableList(entries);
        }
        public String text() {
            StringBuilder out = new StringBuilder();
            for (Entry entry : entries) {
                if (out.length() != 0) out.append('\n');
                out.append(entry.text);
            }
            return out.toString();
        }
    }

    private final Clock clock;
    private final ArrayDeque<Entry> entries = new ArrayDeque<>();
    private long errors, revision;
    private int chars;
    private boolean logging, ignoreErrors;

    public DiagnosticLog() { this(Clock.systemDefaultZone()); }
    public DiagnosticLog(Clock clock) { this.clock = Objects.requireNonNull(clock); }
    public synchronized void configure(boolean logging, boolean ignoreErrors) {
        this.logging = logging; this.ignoreErrors = ignoreErrors;
    }
    public synchronized boolean loggingEnabled() { return logging; }
    public synchronized long errors() { return errors; }
    public synchronized void resetErrors() { errors = 0; }
    public synchronized void clear() {
        entries.clear(); chars = 0; ++revision;
    }
    public synchronized Snapshot snapshotAfter(long previous) {
        return previous == revision ? null : new Snapshot(revision, new ArrayList<>(entries));
    }
    public Snapshot snapshot() { return snapshotAfter(-1); }

    public synchronized void info(String message) { append(Kind.INFO, message); }
    public synchronized void error(String message, String request) {
        if (errors != Long.MAX_VALUE) ++errors;
        if (!ignoreErrors) append(Kind.ERROR, message + (request == null ? "" : " | Request: " + request));
    }

    // The session owns this policy because edit IDs have the lifetime of a screen.
    // Observe successful ADDEDIT/BLANK even when logging is currently disabled.
    static final class ScreenPolicy {
        private final Set<String> protectedIds = new HashSet<>();
        void clear() { protectedIds.clear(); }
        void accepted(Map<String, String> request) {
            String command = request.get("REQ");
            if ("BLANK".equals(command)) clear();
            if ("ADDEDIT".equals(command) && request.get("ID") != null) {
                String effective = request.getOrDefault("LOG",
                        "PASSWORD".equals(request.get("TYPE")) ? "NO" : "YES");
                if ("NO".equals(effective)) protectedIds.add(request.get("ID"));
                else protectedIds.remove(request.get("ID"));
            }
        }
        Map<String, String> safe(Map<String, String> message) {
            String request = message.get("REQ"), reply = message.get("REP");
            boolean edit = "ADDEDIT".equals(request) || "SETEDIT".equals(request) || "ACTION".equals(reply);
            if (!edit || !message.containsKey("TEXT") || !protectedIds.contains(message.get("ID")))
                return message;
            Map<String, String> copy = new LinkedHashMap<>(message);
            copy.put("TEXT", "[REDACTED]");
            return copy;
        }
    }

    synchronized void traffic(Kind kind, Map<String, String> safe) {
        if (!logging) return;
        try { append(kind, Protocol.serialize(safe)); }
        catch (Protocol.ProtocolException e) {
            // A diagnostic-only failure must not break communication or expose raw secrets.
            append(kind, "[diagnostic representation unavailable]");
        }
    }

    // Keep full entries, not partial old entries. All request-sized entries
    // (even 4x escaped framing errors) fit within the independent log budget.
    private void append(Kind kind, String message) {
        String text = STAMP.format(ZonedDateTime.now(clock)) + " " + kind + ": " + message;
        if (text.length() > MAX_CHARS) {
            // Defensive guard for future producers, not used for bounded protocol frames.
            text = STAMP.format(ZonedDateTime.now(clock)) + " " + kind + ": [entry exceeds log capacity]";
        }
        while (!entries.isEmpty() && (entries.size() >= MAX_ENTRIES || chars > MAX_CHARS - text.length())) {
            chars -= entries.removeFirst().text.length();
        }
        entries.addLast(new Entry(kind, text)); chars += text.length(); ++revision;
    }
}
