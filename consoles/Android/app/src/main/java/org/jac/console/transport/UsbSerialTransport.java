/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-19 */
package org.jac.console.transport;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageManager;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbDeviceConnection;
import android.hardware.usb.UsbManager;
import android.os.Build;
import com.hoho.android.usbserial.driver.UsbSerialDriver;
import com.hoho.android.usbserial.driver.UsbSerialPort;
import com.hoho.android.usbserial.driver.UsbSerialProber;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.UUID;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.function.BooleanSupplier;
import org.jac.console.session.BlockingStreamTransport;
import org.jac.console.session.StreamTransport;

/** USB host transport using native Android permissions and chipset drivers. */
public final class UsbSerialTransport implements StreamTransport {
    public static final class Choice {
        public final UsbSerialSettings.PortKey key;
        public final String label;
        private final UsbDevice device;
        private final UsbSerialPort port;
        private Choice(UsbDevice device, UsbSerialPort port, int index, String driverName) {
            this.device = device;
            this.port = port;
            key = new UsbSerialSettings.PortKey(device.getVendorId(), device.getProductId(), index);
            String name = device.getProductName();
            if (name == null || name.isEmpty()) name = driverName;
            label = name + " (" + key.label() + ")";
        }
    }

    private final Context context;
    private final UsbSerialSettings settings;
    private UsbManager manager;
    private UsbDevice device;
    private UsbSerialPort port;
    private UsbDeviceConnection connection;
    private BlockingStreamTransport bridge;
    private long lastPresenceCheck;

    public UsbSerialTransport(Context context, UsbSerialSettings settings) {
        this.context = context.getApplicationContext();
        this.settings = settings;
    }

    private static UsbManager usbManager(Context context) throws ConfigurationException {
        if (!context.getPackageManager().hasSystemFeature(PackageManager.FEATURE_USB_HOST))
            throw new ConfigurationException("Android USB host mode is unavailable");
        UsbManager result = context.getSystemService(UsbManager.class);
        if (result == null) throw new ConfigurationException("USB manager unavailable");
        return result;
    }

    public static List<Choice> list(Context context) throws IOException {
        return list(usbManager(context));
    }

    private static List<Choice> list(UsbManager manager) {
        List<Choice> choices = new ArrayList<>();
        for (UsbSerialDriver driver : UsbSerialProber.getDefaultProber().findAllDrivers(manager)) {
            List<UsbSerialPort> ports = driver.getPorts();
            for (int i = 0; i < ports.size(); ++i)
                choices.add(new Choice(driver.getDevice(), ports.get(i), i, driver.getClass().getSimpleName()));
        }
        choices.sort(Comparator.comparing(c -> c.label));
        return choices;
    }

    private boolean attached() {
        return manager.getDeviceList().containsKey(device.getDeviceName());
    }

    // Each request has its own app-private receiver and immutable one-shot
    // PendingIntent. The actual permission is checked on UsbManager, rather
    // than trusting intent extras. Cancellation never starts a later session.
    private void permission(BooleanSupplier cancelled) throws IOException {
        if (manager.hasPermission(device)) return;
        String action = context.getPackageName() + ".USB_PERMISSION." + UUID.randomUUID();
        AtomicBoolean answered = new AtomicBoolean();
        BroadcastReceiver receiver = new BroadcastReceiver() {
            @Override public void onReceive(Context c, Intent intent) {
                if (action.equals(intent.getAction())) answered.set(true);
            }
        };
        IntentFilter filter = new IntentFilter(action);
        if (Build.VERSION.SDK_INT >= 33)
            context.registerReceiver(receiver, filter, Context.RECEIVER_NOT_EXPORTED);
        else context.registerReceiver(receiver, filter);
        PendingIntent reply = null;
        try {
            reply = PendingIntent.getBroadcast(context, 0, new Intent(action).setPackage(context.getPackageName()),
                    PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_ONE_SHOT);
            manager.requestPermission(device, reply);
            long start = System.nanoTime();
            while (!manager.hasPermission(device)) {
                if (cancelled.getAsBoolean()) throw new IOException("USB permission request cancelled");
                if (!attached()) throw new IOException("USB device removed");
                if (answered.get() && !manager.hasPermission(device))
                    throw new ConfigurationException("USB permission denied; tap Connect to retry");
                if (System.nanoTime() - start >= 60_000_000_000L)
                    throw new ConfigurationException("USB permission request timed out; tap Connect to retry");
                try { Thread.sleep(50); }
                catch (InterruptedException e) {
                    Thread.currentThread().interrupt();
                    throw new IOException("USB permission interrupted", e);
                }
            }
        } finally {
            if (reply != null) reply.cancel();
            context.unregisterReceiver(receiver);
        }
    }

    @Override public void open(BooleanSupplier cancelled) throws IOException {
        manager = usbManager(context);
        Choice choice = settings.key.unique(list(manager), c -> c.key);
        device = choice.device;
        port = choice.port;
        permission(cancelled);
        if (cancelled.getAsBoolean()) throw new IOException("Connection cancelled");
        connection = manager.openDevice(device);
        if (connection == null) throw new IOException("Could not open USB serial device");
        port.open(connection);
        try {
            configure();
        } catch (IOException | IllegalArgumentException | UnsupportedOperationException e) {
            if (!attached()) throw new IOException("USB device removed", e);
            if (e instanceof ConfigurationException) throw (ConfigurationException)e;
            throw new ConfigurationException("USB serial settings rejected: " + e.getMessage(), e);
        }
        if (cancelled.getAsBoolean()) throw new IOException("Connection cancelled");
        bridge = new BlockingStreamTransport(new BlockingStreamTransport.Endpoint() {
            @Override public void connect() {} // already opened/configured by the session worker
            @Override public InputStream input() {
                return new InputStream() {
                    @Override public int read(byte[] bytes) throws IOException {
                        // Infinite USB request avoids short-timeout data-loss behavior.
                        return port.read(bytes, 0);
                    }
                    @Override public int read() throws IOException {
                        byte[] single = new byte[1];
                        int n;
                        do { n = read(single); } while (n == 0);
                        return n < 0 ? -1 : single[0] & 0xff;
                    }
                };
            }
            @Override public OutputStream output() {
                return new OutputStream() {
                    @Override public void write(byte[] bytes) throws IOException {
                        port.write(bytes, settings.writeTimeout(bytes.length));
                    }
                    @Override public void write(int b) throws IOException { write(new byte[]{(byte)b}); }
                };
            }
            @Override public void close() throws IOException { closePort(); }
        }, 5000);
        bridge.open(cancelled);
    }

    private void configure() throws IOException {
        int parity = switch (settings.parity) {
            case NONE -> UsbSerialPort.PARITY_NONE;
            case ODD -> UsbSerialPort.PARITY_ODD;
            case EVEN -> UsbSerialPort.PARITY_EVEN;
            case MARK -> UsbSerialPort.PARITY_MARK;
            case SPACE -> UsbSerialPort.PARITY_SPACE;
        };
        int stop = switch (settings.stopBits) {
            case ONE -> UsbSerialPort.STOPBITS_1;
            case ONE_AND_HALF -> UsbSerialPort.STOPBITS_1_5;
            case TWO -> UsbSerialPort.STOPBITS_2;
        };
        UsbSerialPort.FlowControl flow = switch (settings.flow) {
            case NONE -> UsbSerialPort.FlowControl.NONE;
            case RTS_CTS -> UsbSerialPort.FlowControl.RTS_CTS;
            case DTR_DSR -> UsbSerialPort.FlowControl.DTR_DSR;
            case XON_XOFF -> UsbSerialPort.FlowControl.XON_XOFF_INLINE;
        };
        if (!port.getSupportedFlowControl().contains(flow))
            throw new ConfigurationException("Selected USB driver does not support " + settings.flow);
        port.setParameters(settings.baud, settings.dataBits, stop, parity);
        // CDC devices commonly wait for DTR; assert supported control lines
        // except those owned by the chosen hardware flow-control mode.
        var lines = port.getSupportedControlLines();
        if (lines.contains(UsbSerialPort.ControlLine.DTR) && flow != UsbSerialPort.FlowControl.DTR_DSR)
            port.setDTR(true);
        if (lines.contains(UsbSerialPort.ControlLine.RTS) && flow != UsbSerialPort.FlowControl.RTS_CTS)
            port.setRTS(true);
        port.setFlowControl(flow);
    }

    @Override public int read(ByteBuffer target) throws IOException {
        long now = System.nanoTime();
        // Catch an unplug even if a driver/OS has not yet woken a blocked read.
        if (now - lastPresenceCheck >= 500_000_000L || lastPresenceCheck == 0) {
            lastPresenceCheck = now;
            if (!attached()) throw new IOException("USB device removed");
        }
        return bridge.read(target);
    }
    @Override public int write(ByteBuffer source) throws IOException { return bridge.write(source); }
    private void closePort() throws IOException {
        try { if (port != null && port.isOpen()) port.close(); }
        finally { if (connection != null) { connection.close(); connection = null; } }
    }
    @Override public void close() throws IOException {
        if (bridge != null) bridge.close();
        else closePort();
    }
}
