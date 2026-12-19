/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-19 */
package org.jac.console.session;

import java.io.*;
import java.nio.ByteBuffer;
import java.util.Arrays;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;

public final class BlockingStreamTest {
    private static int checks;
    private static void check(boolean ok, String message) {
        ++checks;
        if (!ok) throw new AssertionError(message);
    }

    private static class Endpoint implements BlockingStreamTransport.Endpoint {
        final CountDownLatch closed = new CountDownLatch(1);
        final CountDownLatch connecting = new CountDownLatch(1);
        final CountDownLatch writing = new CountDownLatch(1);
        final CountDownLatch allowWrite = new CountDownLatch(1);
        final ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        final boolean stallConnect, failWrite;
        final InputStream in;
        Endpoint(boolean stallConnect, boolean failWrite, InputStream in) {
            this.stallConnect = stallConnect;
            this.failWrite = failWrite;
            this.in = in;
        }
        static void await(CountDownLatch latch) throws IOException {
            try {
                if (!latch.await(5, TimeUnit.SECONDS)) throw new IOException("Test latch timeout");
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                throw new IOException("Interrupted", e);
            }
        }
        @Override public void connect() throws IOException {
            connecting.countDown();
            if (stallConnect) { await(closed); throw new IOException("Closed during connect"); }
        }
        @Override public InputStream input() {
            return in != null ? in : new InputStream() {
                @Override public int read() throws IOException { await(closed); return -1; }
            };
        }
        @Override public OutputStream output() {
            return new OutputStream() {
                @Override public void write(int b) { throw new AssertionError("Expected chunk"); }
                @Override public void write(byte[] b, int off, int len) throws IOException {
                    writing.countDown();
                    await(allowWrite);
                    if (failWrite) throw new IOException("Test output failure");
                    bytes.write(b, off, len);
                }
            };
        }
        @Override public void close() { closed.countDown(); allowWrite.countDown(); }
    }

    private static void writeTest(boolean fails) throws Exception {
        Endpoint endpoint = new Endpoint(false, fails, null);
        try (BlockingStreamTransport transport = new BlockingStreamTransport(endpoint, 1000)) {
            transport.open(() -> false);
            byte[] payload = new byte[8300];
            for (int i = 0; i < payload.length; i++) payload[i] = (byte)i;
            ByteBuffer source = ByteBuffer.wrap(payload);
            check(transport.write(source) == 0, "Premature write acknowledgement");
            check(endpoint.writing.await(1, TimeUnit.SECONDS), "No writer");
            check(transport.write(source) == 0 && source.position() == 0, "Blocked write advanced");
            endpoint.allowWrite.countDown();
            long deadline = System.nanoTime() + 2_000_000_000L;
            int total = 0;
            boolean failure = false;
            while (source.hasRemaining() && System.nanoTime() < deadline) {
                try {
                    int n = transport.write(source);
                    if (n > 0) {
                        check(n <= 4096, "Unbounded chunk");
                        total += n;
                    } else Thread.sleep(5);
                } catch (IOException e) {
                    check(fails && e.getMessage().contains("Test output failure"), "Wrong write error");
                    failure = true;
                    break;
                }
            }
            if (fails) check(failure && source.position() == 0, "Failed write acknowledged");
            else {
                check(total == payload.length, "Incomplete acknowledgement");
                check(Arrays.equals(payload, endpoint.bytes.toByteArray()), "Duplicate/corrupt output");
            }
        }
        check(endpoint.closed.getCount() == 0, "Endpoint not closed");
    }

    private static void readTest() throws Exception {
        byte[] payload = new byte[90000]; // exceeds receive queue capacity
        for (int i = 0; i < payload.length; i++) payload[i] = (byte)(i * 7);
        Endpoint endpoint = new Endpoint(false, false, new ByteArrayInputStream(payload));
        ByteArrayOutputStream received = new ByteArrayOutputStream();
        try (BlockingStreamTransport transport = new BlockingStreamTransport(endpoint, 1000)) {
            transport.open(() -> false);
            Thread.sleep(30);
            boolean eof = false;
            long deadline = System.nanoTime() + 2_000_000_000L;
            while (System.nanoTime() < deadline) {
                ByteBuffer buffer = ByteBuffer.allocate(301);
                try {
                    int n = transport.read(buffer);
                    if (n > 0) received.write(buffer.array(), 0, n);
                    else Thread.sleep(2);
                } catch (IOException e) {
                    check(e.getMessage().contains("Peer closed"), "Wrong EOF report");
                    eof = true;
                    break;
                }
            }
            check(eof, "EOF not observed");
            check(Arrays.equals(payload, received.toByteArray()), "Receive lost/reordered bytes");
        }
    }

    private static void cancelTest(boolean cancelled) throws Exception {
        Endpoint endpoint = new Endpoint(true, false, null);
        AtomicBoolean cancel = new AtomicBoolean();
        Thread stopper = new Thread(() -> {
            try {
                if (endpoint.connecting.await(1, TimeUnit.SECONDS)) cancel.set(true);
            } catch (InterruptedException e) { Thread.currentThread().interrupt(); }
        });
        long start = System.nanoTime();
        if (cancelled) stopper.start();
        try (BlockingStreamTransport transport = new BlockingStreamTransport(endpoint, cancelled ? 2000 : 80)) {
            try {
                transport.open(cancel::get);
                throw new AssertionError("Blocked open succeeded");
            } catch (IOException e) {
                check(e.getMessage().contains(cancelled ? "cancelled" : "timeout"), "Wrong open failure");
            }
        }
        if (cancelled) stopper.join(1000);
        check(endpoint.closed.getCount() == 0, "Cancelled endpoint not closed");
        check(System.nanoTime() - start < 1_500_000_000L, "Open not promptly abandoned");
    }

    public static void main(String[] args) throws Exception {
        writeTest(false);
        writeTest(true);
        readTest();
        cancelTest(true);
        cancelTest(false);
        System.out.println("Android blocking stream transport: " + checks + " checks passed.");
    }
}
