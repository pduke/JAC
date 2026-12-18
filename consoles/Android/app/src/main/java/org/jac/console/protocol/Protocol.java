/*
 * JAC - JSON Automation Console
 * File: Protocol.java
 * Description: Strict flat JSON and compact translation, independent of Android.
 * Author: Paul Duke | Created: 2026-12-17
 * SPDX-License-Identifier: MIT
 */
package org.jac.console.protocol;

import java.nio.charset.StandardCharsets;
import java.util.LinkedHashMap;
import java.util.Map;

public final class Protocol {
    public static final int MAX_MESSAGE = 65536;

    public enum Mode { VERBOSE, COMPACT }
    public static final Mode DEFAULT_MODE = Mode.COMPACT;

    public static final class ProtocolException extends Exception {
        public ProtocolException(String message) { super(message); }
    }

    private static ProtocolException invalid() {
        return new ProtocolException("INVALIDJSON: expected a flat JSON object containing string values");
    }
    private static ProtocolException param(String message) {
        return new ProtocolException("INVALIDPARAM: " + message);
    }

    private Protocol() {}

    // Validate Unicode before conversion; Java otherwise replaces invalid surrogates.
    private static void validUnicode(String s) throws ProtocolException {
        for (int i = 0; i < s.length(); ++i) {
            char ch = s.charAt(i);
            if (ch == 0) throw invalid();
            if (Character.isHighSurrogate(ch)) {
                if (++i >= s.length() || !Character.isLowSurrogate(s.charAt(i))) throw invalid();
            } else if (Character.isLowSurrogate(ch)) {
                throw invalid();
            }
        }
    }

    private static void limit(String s) throws ProtocolException {
        if (s == null) throw invalid();
        if (s.length() > MAX_MESSAGE) throw new ProtocolException("INVALIDJSON: message too long");
        validUnicode(s);
        if (s.getBytes(StandardCharsets.UTF_8).length > MAX_MESSAGE)
            throw new ProtocolException("INVALIDJSON: message too long");
    }

    private static void validKey(String key) throws ProtocolException {
        if (key == null || key.isEmpty()) throw param("empty field name");
        for (int i = 0; i < key.length(); ++i) {
            char ch = key.charAt(i);
            if (ch < 'A' || ch > 'Z') throw param("field names must be uppercase");
        }
    }

    public static Map<String, String> parseFlat(String line) throws ProtocolException {
        limit(line);
        return new Parser(line).parse();
    }

    public static Map<String, String> parseRequest(String line) throws ProtocolException {
        Map<String, String> fields = parseFlat(line);
        if (!fields.containsKey("REQ") || fields.containsKey("REP"))
            throw param("expected REQ and no REP");
        return fields;
    }

    public static Map<String, String> decodeRequest(String wire, Mode mode) throws ProtocolException {
        if (mode == null) throw param("missing JSON mode");
        return parseRequest(mode == Mode.COMPACT ? translate(wire, false) : wire);
    }

    public static String encodeReply(Map<String, String> fields, Mode mode) throws ProtocolException {
        if (mode == null || fields == null || !fields.containsKey("REP") || fields.containsKey("REQ"))
            throw param("expected REP and no REQ");
        String verbose = serialize(fields);
        return mode == Mode.COMPACT ? translate(verbose, true) : verbose;
    }

    public static String translate(String line, boolean encode) throws ProtocolException {
        Map<String, String> input = parseFlat(line);
        Map<String, String> output = new LinkedHashMap<>();
        Map<String, String> dictionary = encode ? Keywords.ENCODE : Keywords.DECODE;
        for (Map.Entry<String, String> entry : input.entrySet()) {
            String key = encode ? entry.getKey() : dictionary.get(entry.getKey());
            if (key == null) throw param("invalid compact protocol keyword or value");
            String outKey = encode ? dictionary.get(key) : key;
            if (outKey == null) throw param("invalid compact protocol keyword or value");
            String value = entry.getValue();
            switch (key) {
                case "REQ": case "REP": case "SIZE": case "GRAVITY": case "VALIGN":
                case "STATE": case "TYPE": case "LOG": case "LIVE": case "SHAPE":
                case "ORIENTATION":
                    value = dictionary.get(value);
                    if (value == null) throw param("invalid compact protocol keyword or value");
                    break;
                case "HEIGHT":
                    String height = encode ? value : dictionary.get(value);
                    if ("SMALL".equals(height) || "MEDIUM".equals(height) || "LARGE".equals(height))
                        value = dictionary.get(value);
                    break;
                case "FGCOLOR": case "BGCOLOR": case "BORDERCOLOR":
                    if ((encode ? "DEFAULT" : Keywords.ENCODE.get("DEFAULT")).equals(value))
                        value = dictionary.get(value);
                    break;
                case "PLATFORM":
                    String platform = encode ? value : dictionary.get(value);
                    if ("LINUX".equals(platform) || "ANDROID".equals(platform)
                            || "WINDOWS".equals(platform) || "MACOS".equals(platform))
                        value = dictionary.get(value);
                    break;
                default:
                    break; // user text, IDs, numbers and other literals are unchanged.
            }
            if (output.put(outKey, value) != null) throw param("duplicate field");
        }
        return serialize(output);
    }

    public static String serialize(Map<String, String> fields) throws ProtocolException {
        if (fields == null) throw invalid();
        StringBuilder out = new StringBuilder("{");
        boolean first = true;
        for (Map.Entry<String, String> entry : fields.entrySet()) {
            validKey(entry.getKey());
            if (entry.getValue() == null) throw invalid();
            if (!first) out.append(',');
            first = false;
            quote(out, entry.getKey());
            out.append(':');
            quote(out, entry.getValue());
            if (out.length() > MAX_MESSAGE) throw new ProtocolException("INVALIDJSON: message too long");
        }
        out.append('}');
        String result = out.toString();
        limit(result);
        return result;
    }

    private static void quote(StringBuilder out, String value) throws ProtocolException {
        validUnicode(value);
        out.append('"');
        for (int i = 0; i < value.length(); ++i) {
            char ch = value.charAt(i);
            switch (ch) {
                case '"': out.append("\\\""); break;
                case '\\': out.append("\\\\"); break;
                case '\b': out.append("\\b"); break;
                case '\f': out.append("\\f"); break;
                case '\n': out.append("\\n"); break;
                case '\r': out.append("\\r"); break;
                case '\t': out.append("\\t"); break;
                default:
                    if (ch < 32) {
                        final String hex = "0123456789abcdef";
                        out.append("\\u00").append(hex.charAt(ch >> 4)).append(hex.charAt(ch & 15));
                    } else out.append(ch);
            }
            if (out.length() > MAX_MESSAGE) throw new ProtocolException("INVALIDJSON: message too long");
        }
        out.append('"');
    }

    private static final class Parser {
        private final String line;
        private int pos;
        Parser(String line) { this.line = line; }

        private void space() {
            while (pos < line.length()) {
                char ch = line.charAt(pos);
                if (ch != ' ' && ch != '\t' && ch != '\r') break;
                ++pos;
            }
        }
        private boolean take(char ch) {
            if (pos == line.length() || line.charAt(pos) != ch) return false;
            ++pos;
            return true;
        }
        private void expect(char ch) throws ProtocolException {
            if (!take(ch)) throw invalid();
        }
        Map<String, String> parse() throws ProtocolException {
            Map<String, String> fields = new LinkedHashMap<>();
            space();
            expect('{');
            space();
            if (!take('}')) {
                do {
                    space();
                    String key = string();
                    validKey(key);
                    space();
                    expect(':');
                    space();
                    String value = string();
                    if (fields.put(key, value) != null) throw param("duplicate field");
                    space();
                } while (take(','));
                expect('}');
            }
            space();
            if (pos != line.length()) throw invalid();
            return fields;
        }

        private String string() throws ProtocolException {
            expect('"');
            StringBuilder value = new StringBuilder();
            while (pos < line.length()) {
                char ch = line.charAt(pos++);
                if (ch == '"') {
                    String result = value.toString();
                    validUnicode(result);
                    return result;
                }
                if (ch < 32) throw invalid();
                if (ch != '\\') { value.append(ch); continue; }
                if (pos == line.length()) throw invalid();
                switch (line.charAt(pos++)) {
                    case '"': value.append('"'); break;
                    case '\\': value.append('\\'); break;
                    case '/': value.append('/'); break;
                    case 'b': value.append('\b'); break;
                    case 'f': value.append('\f'); break;
                    case 'n': value.append('\n'); break;
                    case 'r': value.append('\r'); break;
                    case 't': value.append('\t'); break;
                    case 'u':
                        int code = hex4();
                        if (Character.isHighSurrogate((char) code)) {
                            expect('\\');
                            expect('u');
                            int low = hex4();
                            if (!Character.isLowSurrogate((char) low)) throw invalid();
                            value.append((char) code).append((char) low);
                        } else if (code == 0 || Character.isLowSurrogate((char) code)) throw invalid();
                        else value.append((char) code);
                        break;
                    default: throw invalid();
                }
            }
            throw invalid();
        }
        private int hex4() throws ProtocolException {
            int code = 0;
            for (int i = 0; i < 4; ++i) {
                if (pos == line.length()) throw invalid();
                char c = line.charAt(pos++);
                int digit = c >= '0' && c <= '9' ? c - '0'
                        : c >= 'a' && c <= 'f' ? c - 'a' + 10
                        : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (digit < 0) throw invalid();
                code = code * 16 + digit;
            }
            return code;
        }
    }
}
