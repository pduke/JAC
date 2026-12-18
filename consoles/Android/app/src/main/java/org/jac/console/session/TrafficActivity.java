/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17 */
package org.jac.console.session;

/**
 * Activity lamps report actual transport progress (positive byte counts),
 * independently of application-level message accounting.
 */
final class TrafficActivity {
    static final long HOLD_NANOS = 150_000_000L;
    private long lastTx, lastRx;
    private boolean seenTx, seenRx;

    synchronized void transmitted(int bytes, long now) {
        if (bytes > 0) { lastTx = now; seenTx = true; }
    }
    synchronized void received(int bytes, long now) {
        if (bytes > 0) { lastRx = now; seenRx = true; }
    }
    synchronized void reset() { seenTx = false; seenRx = false; }
    synchronized Pulse snapshot(long now) {
        return new Pulse(active(seenTx, lastTx, now), active(seenRx, lastRx, now));
    }
    private static boolean active(boolean seen, long last, long now) {
        long elapsed = now - last;
        return seen && elapsed >= 0 && elapsed < HOLD_NANOS;
    }
    static final class Pulse {
        final boolean tx, rx;
        Pulse(boolean tx, boolean rx) { this.tx = tx; this.rx = rx; }
    }
}
