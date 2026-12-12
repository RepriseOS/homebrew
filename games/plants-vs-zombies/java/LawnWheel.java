final class LawnWheel {
    private static int captured;

    private static boolean onLawn() {
        return !bb.a && aa.c == -1 && o.a == 0 && (be.b == 0 || be.b == 1 || be.b == 3);
    }

    private static boolean isTurn(int key) {
        return key >= -1054 && key <= -946;
    }

    private static boolean horizontalPrompt() {
        return !bb.a && aa.c >= 0 && l.b(aa.c) == 1;
    }

    static boolean press(int key) {
        if (isTurn(key)) {
            int steps = key + 1000;
            if (horizontalPrompt()) {
                // Both choices share a row. Match a Previous/Next press at the ends.
                aa.a(aa.c, aa.b[aa.c], steps, false);
            } else if (onLawn()) {
                int direction = steps < 0 ? 16384 : 32768;
                int[] directions = o.a();
                for (int i = Math.abs(steps); i > 0 && onLawn(); --i)
                    be.a(directions, direction);
            }
            return true;
        }
        if (key != -1 && key != -2) return false;
        if (!onLawn() && !horizontalPrompt()) return false;
        captured |= key == -1 ? 1 : 2;
        return true;
    }

    static boolean release(int key) {
        if (isTurn(key)) return true;
        if (key != -1 && key != -2) return false;
        int bit = key == -1 ? 1 : 2;
        boolean handled = (captured & bit) != 0;
        captured &= ~bit;
        return handled;
    }
}
