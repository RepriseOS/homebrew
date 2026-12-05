package reprise;

public final class WheelSteps {
    private static int pending;

    public static boolean isWheel(int key) {
        return key == -211 || key == -212;
    }

    public static synchronized boolean press(int key) {
        if (!isWheel(key)) {
            pending = 0;
            return false;
        }
        int direction = key == -211 ? -1 : 1;
        if (pending * direction < 0) pending = 0;
        if (pending * direction < 2) pending += direction;
        return true;
    }

    public static synchronized int take() {
        if (pending == 0) return 0;
        if (pending < 0) {
            pending++;
            return -1;
        }
        pending--;
        return -2;
    }
}
