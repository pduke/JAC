/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17 */
package org.jac.console.session;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.util.function.BooleanSupplier;

/** One worker owns a transport; read/write are nonblocking after open. */
public interface StreamTransport extends AutoCloseable {
    void open(BooleanSupplier cancelled) throws IOException;
    int read(ByteBuffer target) throws IOException;
    int write(ByteBuffer source) throws IOException;
    @Override void close() throws IOException;
}
