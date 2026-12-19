/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-19 */
package org.jac.console.transport;

import android.annotation.SuppressLint;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothSocket;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.util.UUID;
import java.util.function.BooleanSupplier;
import org.jac.console.session.BlockingStreamTransport;
import org.jac.console.session.StreamTransport;

/** Native secure Classic RFCOMM, resolved by standard SPP UUID/SDP. */
@SuppressLint("MissingPermission") // Activity requests CONNECT and SCAN before use.
public final class BluetoothTransport implements StreamTransport {
    public static final UUID SPP = UUID.fromString("00001101-0000-1000-8000-00805F9B34FB");
    private final BluetoothAdapter adapter;
    private final String address;
    private BlockingStreamTransport bridge;

    public BluetoothTransport(BluetoothAdapter adapter, String address) {
        this.adapter = adapter;
        this.address = address;
    }

    @Override public void open(BooleanSupplier cancelled) throws IOException {
        if (adapter == null) throw new IOException("Bluetooth unavailable");
        if (!adapter.isEnabled()) throw new IOException("Bluetooth is off");
        BluetoothDevice device = adapter.getRemoteDevice(address);
        if (device.getBondState() != BluetoothDevice.BOND_BONDED)
            throw new IOException("Device is not paired; pair in Android Bluetooth settings");
        adapter.cancelDiscovery();
        if (cancelled.getAsBoolean()) throw new IOException("Connection cancelled");
        BluetoothSocket socket = device.createRfcommSocketToServiceRecord(SPP);
        bridge = new BlockingStreamTransport(new BlockingStreamTransport.Endpoint() {
            @Override public void connect() throws IOException { socket.connect(); }
            @Override public InputStream input() throws IOException { return socket.getInputStream(); }
            @Override public OutputStream output() throws IOException { return socket.getOutputStream(); }
            @Override public void close() throws IOException { socket.close(); }
        }, 20000);
        bridge.open(cancelled);
    }

    @Override public int read(ByteBuffer target) throws IOException { return bridge.read(target); }
    @Override public int write(ByteBuffer source) throws IOException { return bridge.write(source); }
    @Override public void close() throws IOException { if (bridge != null) bridge.close(); }
}
