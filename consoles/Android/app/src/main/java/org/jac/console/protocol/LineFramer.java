/*
 * JAC - JSON Automation Console
 * File: LineFramer.java
 * Description: Bounded LF/CRLF UTF-8 framing for all transports.
 * Author: Paul Duke | Created: 2026-12-17
 * SPDX-License-Identifier: MIT
 */
package org.jac.console.protocol;

import java.nio.ByteBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.CodingErrorAction;
import java.nio.charset.StandardCharsets;
import java.util.Objects;

public final class LineFramer {
    public interface Listener {
        void onLine(String line);
        void onError(String error, String request);
    }
    private final byte[] buffer = new byte[Protocol.MAX_MESSAGE + 1];
    private final Listener listener;
    private int used;
    private boolean discard, nul;

    public LineFramer(Listener listener) {
        this.listener = Objects.requireNonNull(listener);
    }

    // Call from a single ordered receiver; callbacks must not re-enter this framer.
    public void feed(byte[] bytes, int offset, int length) {
        if (offset < 0 || length < 0 || offset > bytes.length - length)
            throw new IndexOutOfBoundsException();
        for (int i = offset; i < offset + length; ++i) accept(bytes[i]);
    }
    public void feed(byte[] bytes) { feed(bytes, 0, bytes.length); }
    public void reset() { used = 0; discard = false; nul = false; }

    private void accept(byte b) {
        if (b == '\n') {
            if (discard) { reset(); return; }
            int size = used;
            if (size != 0 && buffer[size - 1] == '\r') --size;
            boolean containsNul = nul;
            reset();
            if (size == 0) return;
            if (size > Protocol.MAX_MESSAGE) {
                listener.onError("INVALIDJSON: message exceeds 64 KiB", diagnosticBytes(buffer, size));
                return;
            }
            if (containsNul) {
                listener.onError("INVALIDJSON: embedded NUL byte", diagnosticBytes(buffer, size));
                return;
            }
            String line;
            try {
                line = StandardCharsets.UTF_8.newDecoder()
                        .onMalformedInput(CodingErrorAction.REPORT)
                        .onUnmappableCharacter(CodingErrorAction.REPORT)
                        .decode(ByteBuffer.wrap(buffer, 0, size)).toString();
            } catch (CharacterCodingException error) {
                listener.onError("INVALIDJSON: invalid UTF-8", diagnosticBytes(buffer, size));
                return;
            }
            listener.onLine(line);
            return;
        }
        if (discard) return;
        if (used == buffer.length) {
            // Unlimited input cannot fit in a bounded receiver. Retain the
            // captured prefix and explicitly identify discarded overflow.
            discard = true;
            listener.onError("INVALIDJSON: message exceeds 64 KiB",
                    diagnosticBytes(buffer, used) + " [over-limit remainder discarded]");
            return;
        }
        if (b == 0) nul = true;
        buffer[used++] = b;
    }

    // Preserve valid Unicode and represent individual malformed bytes and NUL
    // as hexadecimal escapes. Never decode with silent replacement characters.
    private static String diagnosticBytes(byte[] bytes, int length) {
        StringBuilder out = new StringBuilder(length);
        final String hex = "0123456789ABCDEF";
        for (int i = 0; i < length;) {
            int a = bytes[i] & 255;
            if (a > 0 && a < 128) { out.append((char)a); ++i; continue; }
            int count = a >= 0xC2 && a <= 0xDF ? 2 :
                    a >= 0xE0 && a <= 0xEF ? 3 : a >= 0xF0 && a <= 0xF4 ? 4 : 0;
            int cp = count == 2 ? a & 31 : count == 3 ? a & 15 : a & 7;
            boolean valid = count != 0 && count <= length - i;
            for (int j = 1; valid && j < count; ++j) {
                int next = bytes[i+j] & 255;
                if ((next & 192) != 128) valid = false;
                else cp = (cp << 6) | (next & 63);
            }
            if (valid && (count == 2 && cp < 0x80 || count == 3 && cp < 0x800 ||
                    count == 4 && cp < 0x10000 || cp > 0x10FFFF || cp >= 0xD800 && cp <= 0xDFFF))
                valid = false;
            if (valid) { out.appendCodePoint(cp); i += count; }
            else { out.append("\\x").append(hex.charAt(a >> 4)).append(hex.charAt(a & 15)); ++i; }
        }
        return out.toString();
    }
}
