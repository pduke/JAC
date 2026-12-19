/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-19 */
package org.jac.console.transport;

import java.io.IOException;
import java.util.List;
import java.util.Objects;
import org.jac.console.session.StreamTransport;
import org.jac.console.transport.UsbSerialSettings.*;

public final class UsbSerialSettingsTest {
    private static int checks;
    private static void eq(Object expected, Object actual) {
        if (!Objects.equals(expected, actual)) throw new AssertionError(expected + " != " + actual);
        ++checks;
    }
    private interface Checked { void run() throws Exception; }
    private static void fails(Class<? extends Throwable> type, Checked task) throws Exception {
        try { task.run(); }
        catch (Exception e) {
            if (e.getClass() != type) throw e;
            ++checks;
            return;
        }
        throw new AssertionError("Expected " + type);
    }
    private static UsbSerialSettings config(PortKey key, int baud, int bits) {
        return new UsbSerialSettings(key, baud, bits, Parity.NONE, StopBits.ONE, Flow.NONE);
    }
    public static void main(String[] args) throws Exception {
        PortKey key = new PortKey(0x1a86, 0x7523, 0);
        PortKey equivalent = new PortKey(0x1a86, 0x7523, 0);
        PortKey otherPort = new PortKey(0x1a86, 0x7523, 1);
        PortKey otherAdapter = new PortKey(0x0403, 0x6001, 0);
        eq("1A86:7523 port 1", key.label());
        eq("1A86:7523 port 2", otherPort.label());
        eq(0x1a86, key.vendor()); eq(0x7523, key.product()); eq(0, key.port());
        eq(key, equivalent); eq(key.hashCode(), equivalent.hashCode());
        eq(false, key.equals(otherPort)); eq(false, key.equals(otherAdapter));
        eq(false, key.equals(null)); eq(false, key.equals("USB"));
        eq(equivalent, key.unique(List.of(otherPort, equivalent, otherAdapter), x -> x));
        eq(otherPort, otherPort.unique(List.of(key, otherPort), x -> x));
        fails(IOException.class, () -> key.unique(List.of(), x -> key));
        fails(IOException.class, () -> key.unique(List.of(otherPort, otherAdapter), x -> x));
        fails(StreamTransport.ConfigurationException.class, () -> key.unique(List.of(key, equivalent), x -> x));
        fails(IllegalArgumentException.class, () -> new PortKey(-1, 1, 0));
        fails(IllegalArgumentException.class, () -> new PortKey(65536, 1, 0));
        fails(IllegalArgumentException.class, () -> new PortKey(1, -1, 0));
        fails(IllegalArgumentException.class, () -> new PortKey(1, 65536, 0));
        fails(IllegalArgumentException.class, () -> new PortKey(1, 1, -1));
        UsbSerialSettings settings = config(key, 115200, 8);
        eq(key, settings.key); eq(115200, settings.baud); eq(8, settings.dataBits);
        eq(Parity.NONE, settings.parity); eq(StopBits.ONE, settings.stopBits); eq(Flow.NONE, settings.flow);
        eq(1927, settings.writeTimeout(4096));
        eq(165340, config(key, 300, 5).writeTimeout(4096));
        eq(1513, config(key, 4000000, 8).writeTimeout(4096));
        fails(IllegalArgumentException.class, () -> config(key, 299, 8));
        fails(IllegalArgumentException.class, () -> config(key, 4000001, 8));
        fails(IllegalArgumentException.class, () -> config(key, 9600, 4));
        fails(IllegalArgumentException.class, () -> config(key, 9600, 9));
        for (Parity p : Parity.values()) for (StopBits s : StopBits.values()) for (Flow f : Flow.values()) {
            UsbSerialSettings v = new UsbSerialSettings(key, 9600, 7, p, s, f);
            eq(p, v.parity); eq(s, v.stopBits); eq(f, v.flow);
        }
        System.out.println("Android USB settings/selection: " + checks + " checks passed.");
    }
}
