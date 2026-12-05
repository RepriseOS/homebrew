package reprise;

public final class FrameClock {
    private FrameClock() {}

    // Keep a late wakeup from shifting every subsequent frame deadline.
    // Recover at most one missed tick. A long pause starts a new schedule.
    public static long next(long previous, int period) {
        long now = System.currentTimeMillis();
        long elapsed = now - previous;
        if (elapsed < 0 || elapsed >= 4L * period) return now;
        if (elapsed >= 2L * period) return now - period;
        return Math.min(now, previous + period);
    }
}
