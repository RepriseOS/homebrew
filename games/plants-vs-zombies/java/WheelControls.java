final class WheelControls {
    private static final int COLUMNS = 9;
    private static final int WHEEL_BACK = 16384, WHEEL_FORWARD = 32768;
    private static final int PREVIOUS = 4096, NEXT = 8192;
    private static final int PLAY = 1; // E71 numeric 0

    private static int lawnTile;

    static boolean cancelSelection(int key) {
        if (key != -7 || bb.a || aa.c != -1 || o.a != 0) return false;
        if (be.b != 1 && be.b != 3 && cg.c < 0) return false;
        int tile = be.b == 1 ? lawnTile : be.a;
        tile = Math.max(ck.b() * COLUMNS, Math.min(tile, (ck.c() + 1) * COLUMNS - 1));
        cg.c = -1;
        be.a(0, tile, false);
        return true;
    }

    static int lawnInput(int[] directions, int held) {
        if (be.b == 0) lawnTile = be.a;
        if ((held & PLAY) != 0) collectPickups();
        if (held == 0) return 0;

        int wheel = direction(held, WHEEL_BACK, WHEEL_FORWARD);
        int rowStep = direction(held, PREVIOUS, NEXT);
        if (wheel == 0 && rowStep == 0) return held;

        if (be.b == 1) { // Seed bank
            int step = wheel != 0 ? wheel : rowStep;
            int next = be.a + step;
            if (next >= 0 && next < cg.a) be.a(1, next, false);
            return 0;
        }
        if (be.b != 0 && be.b != 3) return held;
        int tile = be.a;
        int row = tile / COLUMNS;
        int column = tile % COLUMNS;
        int next = rowStep != 0 ? tile + rowStep * COLUMNS : tile + wheel;
        if (next < ck.b() * COLUMNS || next >= (ck.c() + 1) * COLUMNS) return 0;
        if (rowStep != 0) return directions[rowStep < 0 ? 0 : 1];

        // At a row boundary, let the game's normal movement finish the step
        // so camera tracking, pickups and tutorial events run as usual.
        if (column == 0 && wheel < 0) {
            be.a = row * COLUMNS - 2;
            return directions[3];
        }
        if (column == COLUMNS - 1 && wheel > 0) {
            be.a = (row + 1) * COLUMNS + 1;
            return directions[2];
        }
        return directions[wheel < 0 ? 2 : 3];
    }

    private static int direction(int held, int back, int forward) {
        if ((held & back) != 0) return -1;
        if ((held & forward) != 0) return 1;
        return 0;
    }

    private static void collectPickups() {
        for (int offset = 0; offset < bn.a.length; offset += bn.g) {
            int type = bn.a[offset];
            int state = bn.a[offset + bn.e];
            if (type >= 0 && type <= 3 && (state == 0 || state == 2)) {
                bn.a(offset / bn.g);
            }
        }
    }
}
