/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17 */
package org.jac.console.session;

import java.io.IOException;
import java.net.InetSocketAddress;
import java.net.StandardSocketOptions;
import java.nio.ByteBuffer;
import java.nio.channels.SocketChannel;
import java.util.function.BooleanSupplier;

public final class TcpTransport implements StreamTransport {
    private final String host;
    private final int port;
    private SocketChannel socket;

    public TcpTransport(String host, int port) {
        this.host = host;
        this.port = port;
    }

    @Override public void open(BooleanSupplier cancelled) throws IOException {
        socket = SocketChannel.open();
        socket.configureBlocking(false);
        socket.setOption(StandardSocketOptions.TCP_NODELAY, true);
        InetSocketAddress address = new InetSocketAddress(host, port);
        if (address.isUnresolved()) throw new IOException("Host lookup failed");
        if (cancelled.getAsBoolean()) throw new IOException("Cancelled");
        long deadline = System.nanoTime() + 5_000_000_000L;
        if (!socket.connect(address)) {
            while (!socket.finishConnect()) {
                if (cancelled.getAsBoolean()) throw new IOException("Cancelled");
                if (System.nanoTime() >= deadline) throw new IOException("Connect timeout");
                try { Thread.sleep(10); }
                catch (InterruptedException e) {
                    Thread.currentThread().interrupt();
                    throw new IOException("Interrupted", e);
                }
            }
        }
    }
    @Override public int read(ByteBuffer target) throws IOException { return socket.read(target); }
    @Override public int write(ByteBuffer source) throws IOException { return socket.write(source); }
    @Override public void close() throws IOException {
        if (socket != null) { socket.close(); socket = null; }
    }
}
