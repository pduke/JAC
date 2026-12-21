/*
 * JAC - JSON Automation Console
 * File: Session.java | Author: Paul Duke | Created: 2026-12-17
 * Transport-independent console session; no Android dependencies.
 * SPDX-License-Identifier: MIT
 */
package org.jac.console.session;

import org.jac.console.protocol.LineFramer;
import org.jac.console.application.ScreenModel;
import java.util.concurrent.ArrayBlockingQueue;
import org.jac.console.protocol.Protocol;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.time.Clock;
import java.time.ZoneId;
import java.time.ZonedDateTime;
import java.time.DateTimeException;
import java.util.ArrayDeque;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;
import java.util.Objects;
import java.util.function.Supplier;

public final class Session {
    public enum State { DISCONNECTED, CONNECTING, WAITING, READY, RETRY_WAIT, STOPPING }
    public static final int TX_LIMIT = 1024 * 1024;
    private final Supplier<StreamTransport> factory;
    private final Protocol.Mode mode;
    private final boolean reconnect;
    private final Clock clock;
    private final Object lock = new Object();
    private final DiagnosticLog diagnostics;
    private final ApplicationLog applicationLog;
    public ApplicationLog applicationLog() { return applicationLog; }
    private final DiagnosticLog.ScreenPolicy logPolicy = new DiagnosticLog.ScreenPolicy();
    private final ArrayDeque<ByteBuffer> transmit = new ArrayDeque<>();
    private final ScreenModel screen = new ScreenModel();
    private final TrafficActivity traffic = new TrafficActivity();
    private final ArrayBlockingQueue<Press> presses = new ArrayBlockingQueue<>(256);
    private static final class Press {
        final String id; final long token; final ScreenModel.OperatorAction change;
        Press(String id,long token) { this.id=id; this.token=token; change=null; }
        Press(ScreenModel.OperatorAction action) { id=action.id; token=action.token; change=action; }
    }
    public ScreenModel screen() { return screen; }
    public boolean press(String id,long token) {
        if (state!=State.READY || stop || !screen.activeButton(id,token)) return false;
        boolean ok=presses.offer(new Press(id,token));
        if (!ok) report("ERROR","Operator action queue full");
        return ok;
    }
    public boolean change(String id,long token,long epoch,String value,boolean commit) {
        if (state!=State.READY || stop || !screen.activeWidget(id,token,epoch)) return false;
        ScreenModel.OperatorAction action=screen.change(id,token,epoch,value,commit);
        if (action==null) return true;
        boolean ok=presses.offer(new Press(action));
        if (!ok) report("ERROR","Operator action queue full");
        return ok;
    }
    private volatile boolean stop;
    private volatile State state = State.DISCONNECTED;
    private Thread worker;
    private int pending;
    private long rx, tx;
    private boolean overflow;

    public static final class Snapshot {
        public final State state;
        public final long errors;
        public final long rx, tx;
        public final boolean txActive, rxActive;
        Snapshot(State state, long errors, long rx, long tx,
                 boolean txActive, boolean rxActive) {
            this.state = state; this.errors = errors; this.rx = rx; this.tx = tx;
            this.txActive = txActive; this.rxActive = rxActive;
        }
    }

    public Session(Supplier<StreamTransport> factory, Protocol.Mode mode, boolean reconnect) {
        this(factory, mode, reconnect, Clock.systemDefaultZone());
    }
    public Session(Supplier<StreamTransport> factory, Protocol.Mode mode, boolean reconnect, Clock clock) {
        this(factory, mode, reconnect, clock, new DiagnosticLog(clock));
    }
    public Session(Supplier<StreamTransport> factory, Protocol.Mode mode, boolean reconnect, DiagnosticLog diagnostics) {
        this(factory, mode, reconnect, Clock.systemDefaultZone(), diagnostics);
    }
    public Session(Supplier<StreamTransport> factory, Protocol.Mode mode, boolean reconnect,
                   Clock clock, DiagnosticLog diagnostics) {
        this(factory,mode,reconnect,clock,diagnostics,new ApplicationLog());
    }
    public Session(Supplier<StreamTransport> factory, Protocol.Mode mode, boolean reconnect,
                   DiagnosticLog diagnostics, ApplicationLog applicationLog) {
        this(factory,mode,reconnect,Clock.systemDefaultZone(),diagnostics,applicationLog);
    }
    public Session(Supplier<StreamTransport> factory, Protocol.Mode mode, boolean reconnect,
                   Clock clock, DiagnosticLog diagnostics, ApplicationLog applicationLog) {
        this.factory = Objects.requireNonNull(factory);
        this.mode = Objects.requireNonNull(mode);
        this.reconnect = reconnect;
        this.clock = Objects.requireNonNull(clock);
        this.diagnostics = Objects.requireNonNull(diagnostics);
        this.applicationLog = Objects.requireNonNull(applicationLog);
    }
    public synchronized void start() {
        if (worker != null) throw new IllegalStateException("Session already started");
        stop = false;
        state = State.CONNECTING;
        worker = new Thread(this::run, "JAC-session");
        worker.setDaemon(true);
        worker.start();
    }
    // Nonblocking cancellation; worker performs the bounded orderly drain.
    public void stop() { stop = true; }
    public boolean stopping() { return stop && state != State.DISCONNECTED; }
    public Snapshot snapshot() {
        synchronized (lock) {
            TrafficActivity.Pulse pulse = traffic.snapshot(System.nanoTime());
            return new Snapshot(state, diagnostics.errors(), rx, tx, pulse.tx, pulse.rx);
        }
    }
    private void report(String kind, String message) {
        if ("ERROR".equals(kind)) diagnostics.error(message, null);
        else diagnostics.info(message);
    }
    private void transition(State next) {
        report("INFO", next.name());
        state = next;
    }
    private static long time() { return System.nanoTime() / 1_000_000L; }

    private void run() {
        try {
            do {
                transition(State.CONNECTING);
                try (StreamTransport link = factory.get()) {
                    link.open(() -> stop);
                    if (stop) break;
                    pending = 0;
                    transmit.clear();
                    overflow = false;
                    connected(link);
                } catch (IOException | RuntimeException e) {
                    if (!stop) report("ERROR", "Transport failure (" + e.getClass().getSimpleName() + ")"
                            + (e.getMessage() == null ? "" : ": " + e.getMessage()));
                    if (e instanceof StreamTransport.ConfigurationException) break;
                } finally {
                    traffic.reset();
                    transmit.clear(); pending = 0; overflow = false; presses.clear(); screen.reset(); logPolicy.clear();
                }
                if (stop || !reconnect) break;
                transition(State.RETRY_WAIT);
                long next = time() + 5000;
                while (!stop && time() < next) pause(50);
            } while (!stop);
        } finally { transition(State.DISCONNECTED); }
    }

    private void connected(StreamTransport link) throws IOException {
        LineFramer framer = new LineFramer(new LineFramer.Listener() {
            @Override public void onLine(String line) { incoming(line); }
            @Override public void onError(String error, String request) { diagnostics.error(error, request); }
        });
        ByteBuffer input = ByteBuffer.allocate(4096);
        screen.reset(); logPolicy.clear(); presses.clear(); traffic.reset();
        transition(State.WAITING);
        enqueue(Collections.singletonMap("REP", "CONNECT"));
        long retry = time() + 1000;
        while (!stop) {
            if (overflow) throw new IOException("Transmit queue exceeded");
            for (int i=0;i<32&&!stop;++i) {
                Press p=presses.poll();
                if (p==null) break;
                if (state==State.READY) {
                    if (p.change==null && screen.activeButton(p.id,p.token)) enqueue(ScreenModel.action(p.id));
                    else if (p.change!=null && screen.activeWidget(p.id,p.token,p.change.epoch)) enqueue(p.change.reply);
                }
            }
            int wrote = flush(link);
            input.clear();
            int read = link.read(input);
            if (read < 0) throw new IOException("Peer closed");
            if (read > 0) {
                traffic.received(read, System.nanoTime());
                framer.feed(input.array(), 0, read);
            }
            if (overflow) throw new IOException("Transmit queue exceeded");
            long now = time();
            if (state == State.WAITING && now >= retry) {
                if (transmit.isEmpty()) enqueue(Collections.singletonMap("REP", "CONNECT"));
                retry = now + 1000;
            }
            if (read == 0 && wrote == 0) pause(10);
        }
        transition(State.STOPPING);
        if (!overflow) {
            if (!enqueue(Collections.singletonMap("REP", "DISCONNECT"))) {
                report("ERROR", "Could not queue DISCONNECT");
                return;
            }
            long deadline = time() + 250;
            while (!transmit.isEmpty() && time() < deadline) {
                if (flush(link) == 0) pause(5);
            }
            if (!transmit.isEmpty()) report("ERROR", "Disconnect drain timed out");
        }
    }

    private int flush(StreamTransport link) throws IOException {
        ByteBuffer first = transmit.peekFirst();
        if (first == null) return 0;
        int n = link.write(first);
        if (n < 0) throw new IOException("Write failed");
        traffic.transmitted(n, System.nanoTime());
        pending -= n;
        if (!first.hasRemaining()) transmit.removeFirst();
        return n;
    }

    private boolean enqueue(Map<String, String> reply) {
        if (overflow) return false;
        try {
            byte[] bytes = (Protocol.encodeReply(reply, mode) + "\n").getBytes(StandardCharsets.UTF_8);
            if (bytes.length > TX_LIMIT - pending) {
                overflow = true;
                report("ERROR", "Transmit queue exceeded 1 MiB");
                return false;
            }
            transmit.addLast(ByteBuffer.wrap(bytes));
            pending += bytes.length;
            synchronized (lock) { ++tx; }
            diagnostics.traffic(DiagnosticLog.Kind.TX, logPolicy.safe(reply));
            return true;
        } catch (Protocol.ProtocolException e) {
            report("ERROR", e.getMessage());
            return false;
        }
    }

    private void incoming(String line) {
        try {
            Map<String, String> request = Protocol.decodeRequest(line, mode);
            String command = request.get("REQ");
            synchronized (lock) { ++rx; }
            if ("DATETIME".equals(command)) {
                Map<String, String> reply = datetime(request, clock);
                diagnostics.traffic(DiagnosticLog.Kind.RX, logPolicy.safe(request));
                if (!enqueue(reply)) return;
                if (state == State.WAITING) {
                    transition(State.READY);
                    report("INFO", "DATETIME handshake complete");
                }
            } else if (state == State.WAITING) {
                // Stale input is not an accepted application request.
                report("INFO", "Ignored request before DATETIME");
            } else {
                if ("LOGWRITE".equals(command)) {
                    applicationLog.append(request);
                    Map<String,String> safe = new LinkedHashMap<>();
                    safe.put("REQ", "LOGWRITE");
                    safe.put("TEXT", "[REDACTED]");
                    diagnostics.traffic(DiagnosticLog.Kind.RX, safe);
                    return;
                }
                Map<String,String> reply = screen.apply(request);
                logPolicy.accepted(request);
                diagnostics.traffic(DiagnosticLog.Kind.RX, logPolicy.safe(request));
                if (reply != null) enqueue(reply);
            }
        } catch (Protocol.ProtocolException e) {
            diagnostics.error(e.getMessage(), line);
        }
    }

    static Map<String, String> datetime(Map<String, String> request, Clock clock)
            throws Protocol.ProtocolException {
        for (String field : request.keySet())
            if (!"REQ".equals(field) && !"TIMEZONE".equals(field))
                throw new Protocol.ProtocolException("INVALIDPARAM: unexpected field");
        ZoneId zone;
        try {
            zone = request.containsKey("TIMEZONE") ? ZoneId.of(request.get("TIMEZONE")) : clock.getZone();
        } catch (DateTimeException e) {
            throw new Protocol.ProtocolException("INVALIDPARAM: invalid TIMEZONE");
        }
        ZonedDateTime date = ZonedDateTime.now(clock.withZone(zone));
        Map<String, String> reply = new LinkedHashMap<>();
        reply.put("REP", "DATETIME");
        reply.put("YEAR", String.format(Locale.ROOT, "%04d", date.getYear()));
        reply.put("MONTH", Integer.toString(date.getMonthValue()));
        reply.put("DAY", Integer.toString(date.getDayOfMonth()));
        reply.put("HOUR", Integer.toString(date.getHour()));
        reply.put("MINUTE", Integer.toString(date.getMinute()));
        reply.put("SECOND", Integer.toString(date.getSecond()));
        reply.put("WEEKDAY", Integer.toString(date.getDayOfWeek().getValue()));
        return reply;
    }

    private static void pause(long ms) {
        try { Thread.sleep(ms); }
        catch (InterruptedException e) { Thread.currentThread().interrupt(); }
    }
}
