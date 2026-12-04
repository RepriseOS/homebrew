package nanojava;

/** The eApp can resume a timed wait on the next host frame. Keep the
 * scheduled deadline so that a late wake does not delay every later tick. */
public final class RaceClock {
    private static long deadline;

    public static long now() {
        long now = System.currentTimeMillis();
        if (deadline == 0 || now - deadline >= 30) deadline = now;
        else deadline += 30;
        return now;
    }

    public static long afterWait() {
        return deadline;
    }
}
