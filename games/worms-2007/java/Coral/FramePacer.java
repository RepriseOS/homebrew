package Coral;

final class FramePacer {
    private static long deadline;

    static void waitForFrame(long start, long updateInterval) throws InterruptedException {
        long period = updateInterval + 10;
        if (deadline > start || start - deadline >= period) deadline = start;
        deadline += period;
        long remaining = deadline - System.currentTimeMillis();
        if (remaining > 0) Thread.sleep(remaining);
        else Thread.yield();
    }
}
