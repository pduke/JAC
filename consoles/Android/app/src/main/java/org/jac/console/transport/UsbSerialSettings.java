/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-19 */
package org.jac.console.transport;

import java.io.IOException;
import java.util.List;
import java.util.Locale;
import java.util.Objects;
import java.util.function.Function;
import org.jac.console.session.StreamTransport;

/** Logical identity and serial settings, independent of Android/USB drivers. */
public final class UsbSerialSettings {
    public enum Parity { NONE, ODD, EVEN, MARK, SPACE }
    public enum StopBits { ONE, ONE_AND_HALF, TWO }
    public enum Flow { NONE, RTS_CTS, DTR_DSR, XON_XOFF }

    public static final class PortKey {
        private final int vendor, product, port;
        public PortKey(int vendor, int product, int port) {
            if (vendor < 0 || vendor > 65535 || product < 0 || product > 65535 || port < 0)
                throw new IllegalArgumentException("Invalid USB port identity");
            this.vendor = vendor; this.product = product; this.port = port;
        }
        public int vendor() { return vendor; }
        public int product() { return product; }
        public int port() { return port; }
        @Override public boolean equals(Object other) {
            if (!(other instanceof PortKey)) return false;
            PortKey k = (PortKey) other;
            return vendor == k.vendor && product == k.product && port == k.port;
        }
        @Override public int hashCode() { return Objects.hash(vendor, product, port); }
        public String label() {
            return String.format(Locale.ROOT, "%04X:%04X port %d", vendor, product, port + 1);
        }
        public <T> T unique(List<T> candidates, Function<T, PortKey> key) throws IOException {
            T found = null;
            for (T item : candidates) if (equals(key.apply(item))) {
                if (found != null) throw new StreamTransport.ConfigurationException(
                        "Multiple identical USB adapters; disconnect the other adapter");
                found = item;
            }
            if (found == null) throw new IOException("Selected USB serial port is not attached");
            return found;
        }
    }

    public final PortKey key;
    public final int baud, dataBits;
    public final Parity parity;
    public final StopBits stopBits;
    public final Flow flow;

    public UsbSerialSettings(PortKey key, int baud, int dataBits, Parity parity, StopBits stopBits, Flow flow) {
        this.key = Objects.requireNonNull(key);
        if (baud < 300 || baud > 4_000_000) throw new IllegalArgumentException("Enter baud from 300 to 4000000");
        if (dataBits < 5 || dataBits > 8) throw new IllegalArgumentException("Invalid data bits");
        this.baud = baud;
        this.dataBits = dataBits;
        this.parity = Objects.requireNonNull(parity);
        this.stopBits = Objects.requireNonNull(stopBits);
        this.flow = Objects.requireNonNull(flow);
    }

    // Allow time for a slow UART to accept a bounded stream write. The
    // session's separate best-effort disconnect drain stays bounded.
    public int writeTimeout(int bytes) {
        return (int)(1500L + (12000L * bytes + baud - 1L) / baud);
    }
}
