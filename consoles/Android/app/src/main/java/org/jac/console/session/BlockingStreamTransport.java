/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-19 */
package org.jac.console.session;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.util.Arrays;
import java.util.Objects;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.function.BooleanSupplier;

/**
 * Adapts a cancellable blocking byte stream (e.g. Android RFCOMM) to the
 * single-owner Session contract. Endpoint.close must abort blocking I/O.
 * Bounded receive queue + one outstanding write; no polling available().
 * Positive write progress means the underlying write/flush completed.
 */
public final class BlockingStreamTransport implements StreamTransport {
    public interface Endpoint extends AutoCloseable {
        void connect() throws IOException;
        InputStream input() throws IOException;
        OutputStream output() throws IOException;
        @Override void close() throws IOException;
    }
    private static final int CHUNK = 4096;
    private final Endpoint endpoint;
    private final long timeoutMillis;
    private final ArrayBlockingQueue<byte[]> incoming = new ArrayBlockingQueue<>(16);
    private final Object txLock = new Object();
    private Thread reader, writer;
    private volatile boolean closed, opened;
    private volatile IOException readFailure, writeFailure;
    private OutputStream output;
    private ByteBuffer head;
    private byte[] pending;
    private boolean written;

    public BlockingStreamTransport(Endpoint endpoint, long timeoutMillis) {
        this.endpoint = Objects.requireNonNull(endpoint);
        if (timeoutMillis <= 0) throw new IllegalArgumentException("Invalid connection timeout");
        this.timeoutMillis = timeoutMillis;
    }

    @Override public void open(BooleanSupplier cancelled) throws IOException {
        if (reader != null || closed) throw new IOException("Transport already used");
        reader = launch("JAC-stream-reader", this::receive);
        long started = System.nanoTime();
        while (!opened) {
            if (cancelled.getAsBoolean()) throw new IOException("Connection cancelled");
            if (readFailure != null) throw readFailure;
            if ((System.nanoTime() - started) / 1_000_000L >= timeoutMillis)
                throw new IOException("Connection timeout");
            try { Thread.sleep(10); }
            catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                throw new IOException("Connection interrupted", e);
            }
        }
        if (cancelled.getAsBoolean()) throw new IOException("Connection cancelled");
        writer = launch("JAC-stream-writer", this::send);
    }

    private static Thread launch(String name, Runnable action) {
        Thread thread = new Thread(action, name);
        thread.setDaemon(true);
        thread.start();
        return thread;
    }

    private void receive() {
        try {
            if (closed) return;
            endpoint.connect();
            InputStream input = endpoint.input();
            output = endpoint.output();
            opened = true;
            byte[] buffer = new byte[CHUNK];
            while (!closed) {
                int n = input.read(buffer);
                if (n < 0) throw new IOException("Peer closed");
                if (n > 0) incoming.put(Arrays.copyOf(buffer, n));
                else Thread.sleep(10);
            }
        } catch (IOException | RuntimeException e) {
            if (!closed) readFailure = io("Receive/connect failed", e);
        } catch (InterruptedException e) {
            if (!closed) readFailure = new IOException("Receive interrupted", e);
            Thread.currentThread().interrupt();
        }
    }

    private void send() {
        try {
            while (!closed) {
                byte[] chunk;
                synchronized (txLock) {
                    while (!closed && (pending == null || written)) txLock.wait();
                    if (closed) return;
                    chunk = pending;
                }
                output.write(chunk);
                output.flush();
                synchronized (txLock) { written = true; txLock.notifyAll(); }
            }
        } catch (IOException | RuntimeException e) {
            if (!closed) writeFailure = io("Send failed", e);
        } catch (InterruptedException e) {
            if (!closed) writeFailure = new IOException("Send interrupted", e);
            Thread.currentThread().interrupt();
        }
    }

    private static IOException io(String context, Exception e) {
        return e instanceof IOException ? (IOException)e : new IOException(context + ": " + e.getMessage(), e);
    }

    @Override public int read(ByteBuffer target) throws IOException {
        if (head == null) {
            byte[] chunk = incoming.poll();
            if (chunk == null && readFailure != null) {
                // The last chunk may have arrived immediately before EOF.
                chunk = incoming.poll();
                if (chunk == null) throw readFailure;
            }
            if (chunk == null) return 0;
            head = ByteBuffer.wrap(chunk);
        }
        int n = Math.min(target.remaining(), head.remaining());
        target.put(head.array(), head.position(), n);
        head.position(head.position() + n);
        if (!head.hasRemaining()) head = null;
        return n;
    }

    @Override public int write(ByteBuffer source) throws IOException {
        synchronized (txLock) {
            if (writeFailure != null) throw writeFailure;
            if (closed) throw new IOException("Transport closed");
            if (pending != null) {
                if (!written) return 0;
                int n = pending.length;
                source.position(source.position() + n);
                pending = null;
                written = false;
                txLock.notifyAll();
                return n;
            }
            int n = Math.min(CHUNK, source.remaining());
            if (n == 0) return 0;
            pending = new byte[n];
            source.duplicate().get(pending);
            txLock.notifyAll();
            return 0;
        }
    }

    @Override public void close() throws IOException {
        if (closed) return;
        closed = true;
        if (reader != null) reader.interrupt();
        if (writer != null) writer.interrupt();
        try { endpoint.close(); }
        finally {
            join(reader);
            join(writer);
        }
    }

    private static void join(Thread thread) {
        if (thread == null) return;
        try { thread.join(500); }
        catch (InterruptedException e) { Thread.currentThread().interrupt(); }
    }
}
