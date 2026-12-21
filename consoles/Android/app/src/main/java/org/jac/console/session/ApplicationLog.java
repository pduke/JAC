/* JAC - Paul Duke - MIT | Operator-owned, append-only application text. */
package org.jac.console.session;

import java.nio.charset.StandardCharsets;
import java.util.Map;
import org.jac.console.protocol.Protocol;

public final class ApplicationLog {
    public static final int MAX_BYTES = 1024 * 1024;
    public static final class Snapshot {
        public final String text;
        public final long revision;
        public final boolean full;
        Snapshot(String text,long revision,boolean full) {
            this.text=text; this.revision=revision; this.full=full;
        }
    }
    private final StringBuilder text = new StringBuilder();
    private int bytes;
    private long revision;
    private boolean full;
    public synchronized void append(Map<String,String> request) throws Protocol.ProtocolException {
        for (String key : request.keySet())
            if (!"REQ".equals(key) && !"TEXT".equals(key))
                throw new Protocol.ProtocolException("INVALIDPARAM: unexpected field");
        String chunk=request.get("TEXT");
        if (chunk==null) throw new Protocol.ProtocolException("MISSINGPARAM: TEXT required");
        int n=chunk.getBytes(StandardCharsets.UTF_8).length;
        if (full || n>MAX_BYTES-bytes) {
            if (!full) { full=true; ++revision; }
            throw new Protocol.ProtocolException("INVALIDPARAM: application log full");
        }
        if (n!=0) { text.append(chunk); bytes+=n; ++revision; }
    }
    public synchronized void clear() { text.setLength(0); bytes=0; full=false; ++revision; }
    public synchronized Snapshot snapshotAfter(long previous) {
        return previous==revision?null:new Snapshot(text.toString(),revision,full);
    }
    public Snapshot snapshot() { return snapshotAfter(-1); }
}
