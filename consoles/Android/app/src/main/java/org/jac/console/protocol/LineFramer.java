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
        void onError(String error);
    }
    private final byte[] buffer = new byte[Protocol.MAX_MESSAGE + 1];
    private final Listener listener;
    private int used;
    private boolean discard;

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

    public void reset() { used = 0; discard = false; }

    private void accept(byte b) {
        if (b == '\n') {
            if (discard) { reset(); return; }
            int size = used;
            if (size != 0 && buffer[size - 1] == '\r') --size;
            reset();
            if (size == 0) return;
            if (size > Protocol.MAX_MESSAGE) {
                listener.onError("INVALIDJSON: message exceeds 64 KiB");
                return;
            }
            String line;
            try {
                line = StandardCharsets.UTF_8.newDecoder()
                        .onMalformedInput(CodingErrorAction.REPORT)
                        .onUnmappableCharacter(CodingErrorAction.REPORT)
                        .decode(ByteBuffer.wrap(buffer, 0, size)).toString();
            } catch (CharacterCodingException error) {
                listener.onError("INVALIDJSON: invalid UTF-8");
                return;
            }
            listener.onLine(line);
            return;
        }
        if (discard) return;
        if (b == 0 || used == buffer.length) {
            discard = true;
            used = 0;
            listener.onError(b == 0 ? "INVALIDJSON: embedded NUL byte"
                    : "INVALIDJSON: message exceeds 64 KiB");
            return;
        }
        buffer[used++] = b;
    }
}
