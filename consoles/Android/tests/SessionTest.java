/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17 */
package org.jac.console.session;

import org.jac.console.protocol.Protocol;
import org.jac.console.application.ScreenModel;
import java.io.*;
import java.net.*;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.time.Clock;
import java.time.Instant;
import java.time.ZoneId;
import java.util.Map;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.function.BooleanSupplier;

public final class SessionTest {
    private static int checks;
    private static final Clock CLOCK = Clock.fixed(Instant.parse("2026-12-17T19:00:00Z"), ZoneId.of("UTC"));
    private static void check(boolean ok, String message) {
        ++checks;
        if (!ok) throw new AssertionError(message);
    }
    private static void eq(Object expected, Object actual) {
        check(expected.equals(actual), "Expected " + expected + ", got " + actual);
    }
    private static void await(BooleanSupplier condition, int ms) throws Exception {
        long end = System.nanoTime() + ms * 1000000L;
        while (!condition.getAsBoolean() && System.nanoTime() < end) Thread.sleep(10);
        check(condition.getAsBoolean(), "Timed out");
    }
    private static String wire(String verbose, Protocol.Mode mode) throws Exception {
        return mode == Protocol.Mode.COMPACT ? Protocol.translate(verbose, true) : verbose;
    }
    private static Map<String, String> read(BufferedReader in, Protocol.Mode mode) throws Exception {
        String line = in.readLine();
        check(line != null, "Unexpected EOF");
        return Protocol.parseFlat(mode == Protocol.Mode.COMPACT ? Protocol.translate(line, false) : line);
    }
    private static void send(Socket socket, String line, Protocol.Mode mode) throws Exception {
        byte[] bytes = (wire(line, mode) + "\n").getBytes(StandardCharsets.UTF_8);
        socket.getOutputStream().write(bytes);
        socket.getOutputStream().flush();
    }
    private static void handshake(Socket socket, Session session, DiagnosticLog log, Protocol.Mode mode, boolean retry) throws Exception {
        socket.setSoTimeout(4000);
        BufferedReader in = new BufferedReader(new InputStreamReader(socket.getInputStream(), StandardCharsets.UTF_8));
        eq("CONNECT", read(in, mode).get("REP"));
        if (retry) {
            send(socket, "{\"REQ\":\"ADDTEXT\",\"TEXT\":\"stale secret\"}", mode);
            send(socket, "{\"REQ\":\"DATETIME\",\"TIMEZONE\":\"Not/AZone\"}", mode);
            eq("CONNECT", read(in, mode).get("REP"));
            eq(Session.State.WAITING, session.snapshot().state);
        }
        send(socket, "{\"REQ\":\"DATETIME\",\"TIMEZONE\":\"America/Chicago\"}", mode);
        Map<String, String> result = read(in, mode);
        eq("DATETIME", result.get("REP"));
        eq("2026", result.get("YEAR"));
        eq("12", result.get("MONTH"));
        eq("17", result.get("DAY"));
        eq("13", result.get("HOUR"));
        eq("4", result.get("WEEKDAY"));
        await(() -> session.snapshot().state == Session.State.READY, 1000);
        String rejected = "{\"REQ\":\"ADDEDIT\",\"TEXT\":\"private password\"}";
        send(socket, rejected, mode);
        send(socket, "{\"REQ\":\"DATETIME\"}", mode);
        eq("19", read(in, mode).get("HOUR"));
        String text = log.snapshot().text();
        check(text.contains(" | Request: " + wire(rejected, mode)), "Rejected request missing");
        check(!text.contains("stale secret"), "Ignored stale input leaked");
        check(text.contains("RX: {\"REQ\":\"DATETIME\""), "No verbose RX JSON");
        check(text.contains("TX: {\"REP\":\"DATETIME\",\"YEAR\":\"2026\""), "No verbose TX JSON");
        log.configure(false, true);
        long before = log.errors();
        send(socket, rejected.replace("private password", "hidden value"), mode);
        send(socket, "{\"REQ\":\"DATETIME\"}", mode);
        eq("19", read(in, mode).get("HOUR"));
        check(log.errors() == before + 1, "Suppressed error not counted");
        check(!log.snapshot().text().contains("hidden value"), "Ignored error logged");
        log.configure(false, false);
        String malformed = "not a valid JSON request trailing";
        socket.getOutputStream().write((malformed+"\n").getBytes(StandardCharsets.UTF_8));
        socket.getOutputStream().flush();
        send(socket, "{\"REQ\":\"DATETIME\"}", mode);
        eq("19", read(in, mode).get("HOUR"));
        check(log.snapshot().text().contains(" | Request: " + malformed), "Error suppressed with RX/TX off");
        eq(before + 2, log.errors());
        log.configure(true, false);
    }
    private static void widgetTest(Socket socket,Session session,DiagnosticLog log,Protocol.Mode mode) throws Exception {
        BufferedReader in=new BufferedReader(new InputStreamReader(socket.getInputStream(),StandardCharsets.UTF_8));
        session.screen().dimensions(360,640);
        send(socket,"{\"REQ\":\"BLANK\"}",mode);
        send(socket,"{\"REQ\":\"ADDBUTTON\",\"ID\":\"101\",\"TEXT\":\"7\"}",mode);
        send(socket,"{\"REQ\":\"GETBUTTON\",\"ID\":\"101\"}",mode);
        Map<String,String> get=read(in,mode);
        eq("ACTION",get.get("REP")); eq("7",get.get("TEXT"));
        ScreenModel.Item button=session.screen().snapshotAfter(-1).rows.get(0).items.get(0);
        check(session.press(button.id,button.token),"Active button rejected");
        Map<String,String> action=read(in,mode);
        eq("ACTION",action.get("REP")); eq("101",action.get("ID"));
        check(!action.containsKey("TEXT"),"Press must not have TEXT");
        send(socket,"{\"REQ\":\"BLANK\"}",mode);
        send(socket,"{\"REQ\":\"ADDBUTTON\",\"ID\":\"101\",\"TEXT\":\"new\"}",mode);
        send(socket,"{\"REQ\":\"GETCONSOLE\"}",mode);
        Map<String,String> console=read(in,mode);
        eq("ANDROID",console.get("PLATFORM")); eq("360",console.get("WIDTH"));
        check(!session.press(button.id,button.token),"Stale button accepted");
        send(socket,"{\"REQ\":\"ADDSWITCH\",\"ID\":\"10\",\"STATE\":\"ON\"}",mode);
        send(socket,"{\"REQ\":\"ADDSEEK\",\"ID\":\"7\",\"LEVEL\":\"100\",\"LIVE\":\"OFF\"}",mode);
        send(socket,"{\"REQ\":\"ADDEDIT\",\"ID\":\"12\",\"TEXT\":\"07:00\",\"LENGTH\":\"5\"}",mode);
        send(socket,"{\"REQ\":\"ADDEDIT\",\"ID\":\"13\",\"TEXT\":\"22:00\",\"LENGTH\":\"5\"}",mode);
        send(socket,"{\"REQ\":\"GETEDIT\",\"ID\":\"12\"}",mode);
        send(socket,"{\"REQ\":\"GETEDIT\",\"ID\":\"13\"}",mode);
        Map<String,String> day=read(in,mode), night=read(in,mode);
        eq("12",day.get("ID")); eq("07:00",day.get("TEXT")); eq("13",night.get("ID")); eq("22:00",night.get("TEXT"));
        java.util.List<ScreenModel.Item> items=session.screen().snapshotAfter(-1).rows.get(0).items;
        ScreenModel.Item sw=items.get(1),slider=items.get(2),edit=items.get(3);
        check(session.change(sw.id,sw.token,sw.widget.epoch,"OFF",true),"Switch rejected");
        eq("OFF",read(in,mode).get("STATE"));
        check(session.change(slider.id,slider.token,slider.widget.epoch,"60",false),"Slider preview rejected");
        send(socket,"{\"REQ\":\"GETSEEK\",\"ID\":\"7\"}",mode);
        eq("60",read(in,mode).get("LEVEL"));
        check(session.change(slider.id,slider.token,slider.widget.epoch,"60",true),"Slider release rejected");
        eq("60",read(in,mode).get("LEVEL"));
        check(session.change(edit.id,edit.token,edit.widget.epoch,"08:45",false),"Edit draft rejected");
        send(socket,"{\"REQ\":\"GETEDIT\",\"ID\":\"12\"}",mode);
        eq("08:45",read(in,mode).get("TEXT"));
        check(session.change(edit.id,edit.token,edit.widget.epoch,"08:45",true),"Edit commit rejected");
        eq("08:45",read(in,mode).get("TEXT"));
        send(socket,"{\"REQ\":\"ADDEDIT\",\"ID\":\"21\",\"TYPE\":\"PASSWORD\",\"TEXT\":\"initial-secret-123\"}",mode);
        send(socket,"{\"REQ\":\"SETEDIT\",\"ID\":\"21\",\"TEXT\":\"changed-secret-456\"}",mode);
        send(socket,"{\"REQ\":\"GETEDIT\",\"ID\":\"21\"}",mode);
        eq("changed-secret-456",read(in,mode).get("TEXT"));
        ScreenModel.Item secret=session.screen().snapshotAfter(-1).rows.get(0).items.get(5);
        check(session.change(secret.id,secret.token,secret.widget.epoch,"operator-secret-789",true),"Password rejected");
        eq("operator-secret-789",read(in,mode).get("TEXT"));
        String logs=log.snapshot().text();
        check(!logs.contains("initial-secret-123") && !logs.contains("changed-secret-456") && !logs.contains("operator-secret-789"),"Protected text in routine diagnostics");
        check(logs.contains("[REDACTED]"),"Missing routine redaction");

    }
    private static void applicationLogTest(Socket socket,Session session,DiagnosticLog log,Protocol.Mode mode) throws Exception {
        BufferedReader in=new BufferedReader(new InputStreamReader(socket.getInputStream(), StandardCharsets.UTF_8));
        send(socket,"{\"REQ\":\"LOGWRITE\",\"TEXT\":\"private activity\\n\"}",mode);
        send(socket,"{\"REQ\":\"LOGWRITE\",\"TEXT\":\"é 123\"}",mode);
        send(socket,"{\"REQ\":\"BLANK\"}",mode);
        send(socket,"{\"REQ\":\"DATETIME\"}",mode);
        eq("DATETIME",read(in,mode).get("REP"));
        eq("private activity\né 123",session.applicationLog().snapshot().text);
        check(!log.snapshot().text().contains("private activity"),"Application data leaked into routine diagnostics");
        long before=log.errors();
        send(socket,"{\"REQ\":\"LOGWRITE\",\"TEXT\":\"bad\",\"ID\":\"1\"}",mode);
        send(socket,"{\"REQ\":\"LOGWRITE\"}",mode);
        send(socket,"{\"REQ\":\"DATETIME\"}",mode);
        eq("DATETIME",read(in,mode).get("REP"));
        eq(before+2,log.errors());
        eq("private activity\né 123",session.applicationLog().snapshot().text);
    }
    private static void applicationLogCapacity() throws Exception {
        ApplicationLog log=new ApplicationLog();
        String chunk="é".repeat(ApplicationLog.MAX_BYTES/2-1);
        log.append(Map.of("REQ","LOGWRITE","TEXT",chunk));
        try {
            log.append(Map.of("REQ","LOGWRITE","TEXT","abc"));
            check(false,"Overflow accepted");
        } catch (Protocol.ProtocolException expected) { check(log.snapshot().full,"Full flag missing"); }
        eq(chunk,log.snapshot().text);
        try {
            log.append(Map.of("REQ","LOGWRITE","TEXT","a"));
            check(false,"Append after overflow accepted");
        } catch (Protocol.ProtocolException expected) { check(true,"Sticky full"); }
        log.clear();
        check(!log.snapshot().full,"Clear did not reset full");
        eq("",log.snapshot().text);
        log.append(Map.of("REQ","LOGWRITE","TEXT","abc"));
        eq("abc",log.snapshot().text);
    }
    private static void socketTest(Protocol.Mode mode, boolean reconnect, boolean blocking) throws Exception {
        try (ServerSocket server = new ServerSocket(0, 2, InetAddress.getLoopbackAddress())) {
            server.setSoTimeout(8000);
            DiagnosticLog log = new DiagnosticLog(CLOCK);
            log.configure(true, false);
            Session session = new Session(() -> blocking ? blockingSocket(server.getLocalPort())
                    : new TcpTransport("127.0.0.1", server.getLocalPort()), mode, reconnect, CLOCK, log);
            session.start();
            try {
                try (Socket first = server.accept()) {
                    handshake(first, session, log, mode, true);
                    widgetTest(first,session,log,mode);
                    applicationLogTest(first,session,log,mode);
                    check(session.snapshot().errors >= 1, "Invalid TIMEZONE not counted");
                    if (!reconnect) {
                        session.stop();
                        BufferedReader in = new BufferedReader(new InputStreamReader(first.getInputStream(), StandardCharsets.UTF_8));
                        eq("DISCONNECT", read(in, mode).get("REP"));
                    }
                }
                if (reconnect) {
                    await(() -> session.snapshot().state == Session.State.RETRY_WAIT, 2000);
                    try (Socket second = server.accept()) {
                        handshake(second, session, log, mode, false);
                        eq("private activity\né 123",session.applicationLog().snapshot().text);
                        session.stop();
                        BufferedReader in = new BufferedReader(new InputStreamReader(second.getInputStream(), StandardCharsets.UTF_8));
                        eq("DISCONNECT", read(in, mode).get("REP"));
                    }
                }
                await(() -> session.snapshot().state == Session.State.DISCONNECTED, 2000);
                check(session.snapshot().tx >= 3, "No send accounting");
                check(log.snapshot().text().contains("INFO: DISCONNECTED"), "Disconnect event missing");
                check(log.snapshot().text().contains("TX: {\"REP\":\"DISCONNECT\"}"), "Disconnect reply missing");
            } finally { session.stop(); }
        }
    }
    // The stream adapter uses real blocking loopback sockets here, not Android APIs.
    private static StreamTransport blockingSocket(int port) {
        Socket socket = new Socket();
        return new BlockingStreamTransport(new BlockingStreamTransport.Endpoint() {
            @Override public void connect() throws IOException {
                socket.connect(new InetSocketAddress("127.0.0.1", port));
            }
            @Override public InputStream input() throws IOException { return socket.getInputStream(); }
            @Override public OutputStream output() throws IOException { return socket.getOutputStream(); }
            @Override public void close() throws IOException { socket.close(); }
        }, 1000);
    }
    // Deterministic write backpressure, without depending on OS socket buffer tuning.
    private static void overflowTest() throws Exception {
        byte[] request = "{\"REQ\":\"DATETIME\"}\n".getBytes(StandardCharsets.UTF_8);
        StreamTransport blocked = new StreamTransport() {
            int position;
            public void open(BooleanSupplier cancelled) {}
            public int read(ByteBuffer target) {
                int n = target.remaining();
                for (int i = 0; i < n; i++) {
                    target.put(request[position]);
                    position = (position + 1) % request.length;
                }
                return n;
            }
            public int write(ByteBuffer source) { return 0; }
            public void close() {}
        };
        DiagnosticLog log = new DiagnosticLog(CLOCK);
        Session session = new Session(() -> blocked, Protocol.Mode.VERBOSE, false, CLOCK, log);
        session.start();
        try {
            await(() -> session.snapshot().state == Session.State.DISCONNECTED, 15000);
            Session.Snapshot snapshot = session.snapshot();
            check(snapshot.errors > 0, "Backpressure overflow not detected");
            check(log.snapshot().entries.size() <= DiagnosticLog.MAX_ENTRIES, "Log not bounded");
            check(log.snapshot().text().contains("Transmit queue exceeded"), "Missing overflow diagnostic");
        } finally { session.stop(); }
    }
    private static void lamps(TrafficActivity activity, long time, boolean tx, boolean rx) {
        TrafficActivity.Pulse pulse = activity.snapshot(time);
        eq(tx, pulse.tx); eq(rx, pulse.rx);
    }

    private static void activityTest() {
        TrafficActivity activity = new TrafficActivity();
        long t = -1_000_000_000L;
        long hold = TrafficActivity.HOLD_NANOS;
        lamps(activity, t, false, false);
        activity.transmitted(0, t);
        activity.received(-1, t);
        lamps(activity, t, false, false);
        activity.transmitted(1, t);
        lamps(activity, t, true, false);
        activity.received(1, t + hold/2);
        lamps(activity, t + hold/2, true, true);
        lamps(activity, t + hold, false, true);
        lamps(activity, t + hold + hold/2, false, false);
        activity.transmitted(1, t + hold*2);
        activity.transmitted(1, t + hold*2 + hold/2);
        lamps(activity, t + hold*3, true, false);
        activity.reset();
        lamps(activity, t + hold*3, false, false);
        long nearWrap = Long.MAX_VALUE - hold/2;
        activity.received(1, nearWrap);
        lamps(activity, nearWrap + hold - 1, false, true);
        lamps(activity, nearWrap + hold, false, false);
    }

    private static void partialTrafficTest() throws Exception {
        AtomicBoolean allowWrite = new AtomicBoolean(), allowRead = new AtomicBoolean();
        StreamTransport link = new StreamTransport() {
            public void open(BooleanSupplier cancelled) {}
            public int read(ByteBuffer target) {
                if (!allowRead.getAndSet(false)) return 0;
                target.put((byte) '{');
                return 1;
            }
            public int write(ByteBuffer source) {
                if (!allowWrite.getAndSet(false)) return 0;
                source.get();
                return 1;
            }
            public void close() {}
        };
        Session session = new Session(() -> link, Protocol.Mode.VERBOSE, false, CLOCK);
        session.start();
        try {
            await(() -> session.snapshot().tx > 0, 2000);
            eq(false, session.snapshot().txActive);
            eq(false, session.snapshot().rxActive);
            // One byte of the queued CONNECT, not an entire message.
            allowWrite.set(true);
            await(() -> session.snapshot().txActive, 2000);
            eq(false, session.snapshot().rxActive);
            await(() -> !session.snapshot().txActive, 2000);
            // A partial, unframed JSON request is still genuine RX traffic.
            allowRead.set(true);
            await(() -> session.snapshot().rxActive, 2000);
            eq(0L, session.snapshot().rx);
            eq(false, session.snapshot().txActive);
            session.stop();
            await(() -> session.snapshot().state == Session.State.DISCONNECTED, 2000);
            eq(false, session.snapshot().txActive);
            eq(false, session.snapshot().rxActive);
        } finally { session.stop(); }
    }

    private static void diagnosticTest() throws Exception {
        DiagnosticLog log = new DiagnosticLog(CLOCK);
        DiagnosticLog.ScreenPolicy policy = new DiagnosticLog.ScreenPolicy();
        Map<String,String> ordinary = Map.of("REQ","ADDTEXT","TEXT","Hello π","ID","10");
        log.traffic(DiagnosticLog.Kind.RX, ordinary);
        eq(0, log.snapshot().entries.size());
        log.info("Connected");
        eq("19:00:00.000 INFO: Connected", log.snapshot().text());
        log.error("Invalid request", "{invalid}");
        eq(1L, log.errors());
        check(log.snapshot().text().endsWith("ERROR: Invalid request | Request: {invalid}"), "Raw error missing");
        log.configure(false, true);
        log.error("Ignored", "hidden");
        eq(2L, log.errors());
        check(!log.snapshot().text().contains("hidden"), "Ignored error logged");
        log.info("Disconnected");
        check(log.snapshot().text().contains("INFO: Disconnected"), "Info suppressed");

        Map<String,String> add = Map.of("REQ","ADDEDIT","ID","7","TYPE","PASSWORD","TEXT","secret");
        policy.accepted(add); // LOG defaults to NO for password, even while logging is disabled.
        log.configure(true, false);
        log.traffic(DiagnosticLog.Kind.RX, policy.safe(add));
        eq("secret", add.get("TEXT"));
        log.traffic(DiagnosticLog.Kind.RX, policy.safe(Map.of("REQ","SETEDIT","ID","7","TEXT","new secret")));
        log.traffic(DiagnosticLog.Kind.TX, policy.safe(Map.of("REP","ACTION","ID","7","TEXT","reply secret")));
        log.traffic(DiagnosticLog.Kind.RX, policy.safe(ordinary));
        String value = log.snapshot().text();
        check(value.contains("[REDACTED]"), "Redaction missing");
        check(!value.contains("secret"), "Routine protected field leaked");
        check(value.contains("Hello π"), "Routine values missing");
        policy.accepted(Map.of("REQ","ADDEDIT","ID","8","TYPE","TEXT_NORMAL","LOG","NO","TEXT","private"));
        check(policy.safe(Map.of("REQ","SETEDIT","ID","8","TEXT","private")).get("TEXT").equals("[REDACTED]"), "LOG:NO ignored");
        policy.accepted(Map.of("REQ","BLANK"));
        eq("public", policy.safe(Map.of("REP","ACTION","ID","8","TEXT","public")).get("TEXT"));
        DiagnosticLog.Snapshot exported = log.snapshot();
        long rev = exported.revision;
        eq(2L, log.errors());
        log.clear();
        eq(2L, log.errors());
        eq(0, log.snapshot().entries.size());
        check(log.snapshotAfter(rev) != null, "Clear revision missing");
        check(exported.text().contains("Hello π"), "Export changed after clear");
        log.info("Preserved by counter reset");
        log.resetErrors();
        eq(0L, log.errors());
        check(log.snapshot().text().contains("Preserved by counter reset"), "Counter reset cleared log");
        log.clear();
        long current = log.snapshot().revision;
        check(log.snapshotAfter(current) == null, "Unchanged snapshot copied");
        for (int i=0; i<DiagnosticLog.MAX_ENTRIES+5; ++i) log.info("Entry " + i);
        eq(DiagnosticLog.MAX_ENTRIES, log.snapshot().entries.size());
        check(log.snapshot().entries.get(0).text.endsWith("Entry 5"), "Oldest entry not evicted");
        log.clear();
        String large = "a".repeat(65536);
        for (int i=0; i<20; ++i) log.error("Large", large);
        DiagnosticLog.Snapshot bounded = log.snapshot();
        check(bounded.text().length() <= DiagnosticLog.MAX_CHARS + DiagnosticLog.MAX_ENTRIES, "Character budget exceeded");
        check(bounded.entries.size() < 20, "Large entries not evicted");
        for (DiagnosticLog.Entry entry : bounded.entries) check(entry.text.endsWith(large), "Complete entry truncated");
        eq(20L, log.errors());
        log.info("Test checkpoint");
        StreamTransport closed = new StreamTransport() {
            public void open(BooleanSupplier cancelled) throws IOException { throw new IOException("test"); }
            public int read(ByteBuffer target) { return -1; }
            public int write(ByteBuffer source) { return -1; }
            public void close() {}
        };
        for (int i=0; i<2; ++i) {
            Session session = new Session(() -> closed, Protocol.Mode.COMPACT, false, CLOCK, log);
            session.start();
            await(() -> session.snapshot().state == Session.State.DISCONNECTED, 2000);
        }
        eq(22L, log.errors());
        check(log.snapshot().text().contains("Transport failure (IOException): test"), "Exception detail missing");
        check(log.snapshot().text().contains("Test checkpoint"), "New sessions cleared prior log");
    }

    private static void configurationFailureTest() throws Exception {
        java.util.concurrent.atomic.AtomicInteger attempts = new java.util.concurrent.atomic.AtomicInteger();
        DiagnosticLog log = new DiagnosticLog(CLOCK);
        Session session = new Session(() -> {
            attempts.incrementAndGet();
            return new StreamTransport() {
                public void open(BooleanSupplier cancelled) throws IOException {
                    throw new StreamTransport.ConfigurationException("USB permission denied");
                }
                public int read(ByteBuffer target) { return -1; }
                public int write(ByteBuffer source) { return -1; }
                public void close() {}
            };
        }, Protocol.Mode.COMPACT, true, CLOCK, log);
        try {
            session.start();
            await(() -> attempts.get() > 0 && session.snapshot().state == Session.State.DISCONNECTED, 2000);
            eq(1, attempts.get());
            eq(1L, log.errors());
            check(log.snapshot().text().contains("USB permission denied"), "Configuration error detail missing");
            check(!log.snapshot().text().contains("RETRY_WAIT"), "Configuration failure retried");
        } finally { session.stop(); }
    }

    public static void main(String[] args) throws Exception {
        configurationFailureTest();
        diagnosticTest();
        activityTest();
        partialTrafficTest();
        applicationLogCapacity();
        socketTest(Protocol.Mode.COMPACT, true, false);
        socketTest(Protocol.Mode.VERBOSE, false, false);
        socketTest(Protocol.Mode.COMPACT, true, true);
        socketTest(Protocol.Mode.VERBOSE, false, true);
        overflowTest();
        System.out.println("Android TCP/stream/session: " + checks + " checks passed.");
    }
}
