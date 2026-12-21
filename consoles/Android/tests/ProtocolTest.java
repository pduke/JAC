/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17 */
package org.jac.console.protocol;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

public final class ProtocolTest {
    private static int checks;

    private interface Attempt { void run() throws Protocol.ProtocolException; }
    private static void check(boolean condition, String context) {
        ++checks;
        if (!condition) throw new AssertionError(context);
    }
    private static void eq(Object expected, Object actual) {
        check(expected.equals(actual), "Expected " + expected + " but received " + actual);
    }
    private static void rejects(Attempt attempt) {
        try { attempt.run(); } catch (Protocol.ProtocolException expected) {
            ++checks; return;
        }
        throw new AssertionError("Expected protocol rejection");
    }
    private static void roundtrip(String verbose, String compact) throws Protocol.ProtocolException {
        eq(compact, Protocol.translate(verbose, true));
        eq(verbose, Protocol.translate(compact, false));
        if (verbose.contains("\"REQ\":")) eq(
                Protocol.parseRequest(verbose), Protocol.decodeRequest(compact, Protocol.Mode.COMPACT));
    }
    private static void bad(String input, boolean encode) {
        rejects(() -> Protocol.translate(input, encode));
    }

    public static void main(String[] args) throws Exception {
        eq(Protocol.Mode.COMPACT, Protocol.DEFAULT_MODE);
        eq(Keywords.ENCODE.size(), Keywords.DECODE.size());
        for (Map.Entry<String, String> entry : Keywords.ENCODE.entrySet()) {
            check(entry.getValue().matches("[A-Z]{2}"), "Bad code");
            check(!Arrays.asList("AN", "AY", "BZ", "MO").contains(entry.getValue()), "Reserved code");
            eq(entry.getKey(), Keywords.DECODE.get(entry.getValue()));
        }
        roundtrip("{\"REQ\":\"LOGWRITE\",\"TEXT\":\"LW TX π\\n\"}","{\"RQ\":\"LW\",\"TX\":\"LW TX π\\n\"}");
        // The original Linux compact test vectors follow verbatim.
        roundtrip("{\"REP\":\"CONNECT\"}","{\"RP\":\"CN\"}");
        roundtrip("{\"REP\":\"DISCONNECT\"}","{\"RP\":\"DC\"}");
        roundtrip("{\"REQ\":\"DATETIME\",\"TIMEZONE\":\"America/Chicago\"}","{\"RQ\":\"DT\",\"CW\":\"America/Chicago\"}");
        roundtrip("{\"REP\":\"DATETIME\",\"YEAR\":\"2026\",\"MONTH\":\"12\",\"DAY\":\"15\",\"HOUR\":\"10\",\"MINUTE\":\"11\",\"SECOND\":\"5\",\"WEEKDAY\":\"2\"}","{\"RP\":\"DT\",\"DH\":\"2026\",\"CA\":\"12\",\"AW\":\"15\",\"BN\":\"10\",\"BY\":\"11\",\"CG\":\"5\",\"DD\":\"2\"}");
        roundtrip("{\"REQ\":\"ADDBUTTON\",\"ID\":\"12\",\"TEXT\":\"RQ FL π\",\"SIZE\":\"LARGE\",\"VALIGN\":\"FILL\",\"FGCOLOR\":\"FFFFFF\",\"BGCOLOR\":\"101B13\"}","{\"RQ\":\"AB\",\"ID\":\"12\",\"TX\":\"RQ FL π\",\"SZ\":\"LG\",\"VA\":\"FL\",\"FG\":\"FFFFFF\",\"BG\":\"101B13\"}");
        roundtrip("{\"REQ\":\"SETSTYLE\",\"ID\":\"12\",\"BORDERCOLOR\":\"DEFAULT\"}","{\"RQ\":\"SS\",\"ID\":\"12\",\"BC\":\"DF\"}");
        roundtrip("{\"REQ\":\"SETTITLE\",\"TITLE\":\"MO\"}","{\"RQ\":\"TT\",\"TI\":\"MO\"}");
        roundtrip("{\"REQ\":\"SETTITLE\",\"TITLE\":\"BM168\"}","{\"RQ\":\"TT\",\"TI\":\"BM168\"}");
        roundtrip("{\"REQ\":\"ADDSPACE\",\"HEIGHT\":\"SMALL\"}","{\"RQ\":\"AS\",\"HT\":\"SM\"}");
        roundtrip("{\"REQ\":\"ADDSPACE\",\"HEIGHT\":\"2\"}","{\"RQ\":\"AS\",\"HT\":\"2\"}");
        roundtrip("{\"REP\":\"ACTION\",\"ID\":\"42\",\"STATE\":\"OFF\"}","{\"RP\":\"AC\",\"ID\":\"42\",\"SA\":\"OF\"}");
        roundtrip("{\"REP\":\"ACTION\",\"ID\":\"42\",\"TEXT\":\"OF\"}","{\"RP\":\"AC\",\"ID\":\"42\",\"TX\":\"OF\"}");
        roundtrip("{\"REQ\":\"ADDEDIT\",\"ID\":\"7\",\"TYPE\":\"PASSWORD\",\"LOG\":\"NO\",\"TEXT\":\"PW\\\"\\\\RQ\"}","{\"RQ\":\"AF\",\"ID\":\"7\",\"CZ\":\"PW\",\"LO\":\"NO\",\"TX\":\"PW\\\"\\\\RQ\"}");
        roundtrip("{\"REP\":\"GETCONSOLE\",\"PLATFORM\":\"LINUX\",\"VERSION\":\"1.0\",\"WIDTH\":\"640\",\"HEIGHT\":\"480\"}","{\"RP\":\"BE\",\"CC\":\"LX\",\"DA\":\"1.0\",\"DE\":\"640\",\"HT\":\"480\"}");
        bad("{\"RQ\":\"MO\",\"TI\":\"Old\"}",false);
        bad("{\"RQ\":\"TT\",\"BZ\":\"AN\",\"TI\":\"Old\"}",false);
        bad("{\"REQ\":\"SETMODE\",\"TITLE\":\"Old\"}",true);
        bad("{\"REQ\":\"SETTITLE\",\"MODE\":\"APPLICATION\",\"TITLE\":\"Old\"}",true);
        bad("{\"RQ\":\"ZZ\"}",false);
        bad("{\"REQ\":\"BLANK\"}",false);
        bad("{\"RQ\":\"AO\",\"ZZ\":\"x\"}",false);
        bad("{\"RQ\":\"AO\",\"RQ\":\"DT\"}",false);
        bad("{\"RQ\":\"AO\",\"ID\":1}",false);
        bad("{\"RQ\":\"AO\",\"TX\":\"\\u0000\"}",false);
        bad("{\"RQ\":\"AO\"}garbage",false);
        bad("{\"REQ\":\"NONEXISTENT\"}",true);
        roundtrip("{\"REP\":\"GETCONSOLE\",\"PLATFORM\":\"ANDROID\"}",
                "{\"RP\":\"BE\",\"CC\":\"AM\"}");
        roundtrip("{\"REP\":\"GETCONSOLE\",\"PLATFORM\":\"FUTURE\"}",
                "{\"RP\":\"BE\",\"CC\":\"FUTURE\"}");
        roundtrip("{\"REQ\":\"SETSTYLE\",\"FGCOLOR\":\"DEFAULT\",\"BGCOLOR\":\"DEFAULT\"}",
                "{\"RQ\":\"SS\",\"FG\":\"DF\",\"BG\":\"DF\"}");
        eq("BLANK", Protocol.parseRequest(" \r\t{\"REQ\":\"BLANK\"} ").get("REQ"));
        rejects(() -> Protocol.parseRequest("{\"REP\":\"CONNECT\"}"));
        rejects(() -> Protocol.parseRequest("{\"REQ\":\"BLANK\",\"REP\":\"CONNECT\"}"));
        rejects(() -> Protocol.parseRequest("{}"));
        rejects(() -> Protocol.parseFlat("{\"req\":\"BLANK\"}"));
        rejects(() -> Protocol.parseFlat("{\"\":\"x\"}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":null}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":[]}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":{}}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":true}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":\"A\",}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":\"A\"}\n"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":\"A\",\"R" + "\\" + "u0045Q\":\"B\"}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":\"" + "\\" + "uD800\"}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":\"" + "\\" + "uDC00\"}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":\"" + "\\" + "u123z\"}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":\"" + "\\" + "uＦＦＦＦ\"}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":\"x\u0001\"}"));
        rejects(() -> Protocol.parseFlat("{\"REQ\":\"x\\q\"}"));
        eq("😀", Protocol.parseFlat("{\"TEXT\":\"" + "\\" + "uD83D" + "\\" + "uDE00\"}").get("TEXT"));
        eq("a\n\t\b\r\f\"\\/π", Protocol.parseFlat("{\"TEXT\":\"a\\n\\t\\b\\r\\f\\\"\\\\\\/π\"}").get("TEXT"));
        Map<String, String> reply = new LinkedHashMap<>();
        reply.put("REP", "ACTION"); reply.put("TEXT", "RQ \" π");
        eq("{\"RP\":\"AC\",\"TX\":\"RQ \\\" π\"}", Protocol.encodeReply(reply, Protocol.Mode.COMPACT));
        eq("{\"REP\":\"ACTION\",\"TEXT\":\"RQ \\\" π\"}", Protocol.encodeReply(reply, Protocol.Mode.VERBOSE));
        rejects(() -> Protocol.encodeReply(Map.of("REQ", "BLANK"), Protocol.Mode.COMPACT));
        eq("{\"TEXT\":\"\\u0001\"}", Protocol.serialize(Map.of("TEXT", "\u0001")));
        rejects(() -> Protocol.serialize(Map.of("TEXT", String.valueOf((char)0))));
        rejects(() -> Protocol.serialize(Map.of("TEXT", String.valueOf((char)0xd800))));
        String full = "{\"TEXT\":\"" + "x".repeat(65525) + "\"}";
        eq(65536, full.getBytes(StandardCharsets.UTF_8).length);
        eq(65525, Protocol.parseFlat(full).get("TEXT").length());
        rejects(() -> Protocol.parseFlat(full + " "));
        rejects(() -> Protocol.parseFlat("{\"TEXT\":\"" + "π".repeat(32763) + "\"}"));
        String compactLimit = "{\"RQ\":\"AT\",\"TX\":\"" + "x".repeat(65516) + "\"}";
        eq(65535, compactLimit.getBytes(StandardCharsets.UTF_8).length);
        rejects(() -> Protocol.translate(compactLimit, false));

        List<String> events = new ArrayList<>();
        List<String> offending = new ArrayList<>();
        LineFramer framer = new LineFramer(new LineFramer.Listener() {
            public void onLine(String line) { events.add("L:" + line); }
            public void onError(String error, String request) { events.add("E:" + error); offending.add(request); }
        });
        byte[] split = "π😀\r\n\nABC\n".getBytes(StandardCharsets.UTF_8);
        for (byte b : split) framer.feed(new byte[]{b});
        eq(List.of("L:π😀", "L:ABC"), events);
        events.clear();
        framer.feed(new byte[]{'x', 0, 'y', '\n', 'z', '\n'});
        eq(List.of("E:INVALIDJSON: embedded NUL byte", "L:z"), events);
        eq(List.of("x\\x00y"), offending);
        events.clear();
        offending.clear();
        framer.feed(new byte[]{(byte)0xc0, (byte)0xaf, '\n', 'z', '\n'});
        eq(List.of("E:INVALIDJSON: invalid UTF-8", "L:z"), events);
        eq(List.of("\\xC0\\xAF"), offending);
        events.clear();
        offending.clear();
        byte[] unicode = "π😀".getBytes(StandardCharsets.UTF_8);
        byte[] invalid = new byte[unicode.length+4];
        System.arraycopy(unicode, 0, invalid, 0, unicode.length);
        invalid[unicode.length] = (byte)0xff;
        invalid[unicode.length+1] = 0;
        invalid[unicode.length+2] = 'x';
        invalid[unicode.length+3] = '\n';
        framer.feed(invalid);
        eq(List.of("E:INVALIDJSON: embedded NUL byte"), events);
        eq(List.of("π😀\\xFF\\x00x"), offending);
        events.clear();
        offending.clear();
        byte[] exact = ("x".repeat(65536) + "\r\n").getBytes(StandardCharsets.UTF_8);
        framer.feed(exact);
        eq(List.of("L:" + "x".repeat(65536)), events);
        events.clear();
        framer.feed(("x".repeat(65537) + "\nz\n").getBytes(StandardCharsets.UTF_8));
        eq(List.of("E:INVALIDJSON: message exceeds 64 KiB", "L:z"), events);
        eq(List.of("x".repeat(65537)), offending);
        events.clear();
        offending.clear();
        framer.feed(("x".repeat(65540) + "\nz\n").getBytes(StandardCharsets.UTF_8));
        eq(List.of("E:INVALIDJSON: message exceeds 64 KiB", "L:z"), events);
        eq(List.of("x".repeat(65537) + " [over-limit remainder discarded]"), offending);
        events.clear();
        offending.clear();
        framer.feed("incomplete".getBytes(StandardCharsets.UTF_8));
        framer.reset();
        framer.feed("new\n".getBytes(StandardCharsets.UTF_8));
        eq(List.of("L:new"), events);
        System.out.println("Android protocol: " + checks + " checks passed; "
                + Keywords.ENCODE.size() + " permanent codes.");
    }
}
