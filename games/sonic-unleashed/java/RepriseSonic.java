final class RepriseSonic {
    static boolean wheelMenu;
    private static int heldWheelArrows;

    static int wheelKey(int key, boolean pressed) {
        if (key >= -1054 && key <= -946) {
            if (pressed && wheelMenu) {
                int steps = key + 1000;
                int direction = steps < 0 ? -1 : 1;
                for (int n = Math.abs(steps); n > 0; --n)
                    i.repriseMenuMove(direction);
            }
            return 0;
        }
        if (key != -221 && key != -222) return key;
        int bit = key == -221 ? 1 : 2;
        if (pressed) {
            if (wheelMenu) return 0;
            heldWheelArrows |= bit;
        } else {
            if ((heldWheelArrows & bit) == 0) return 0;
            heldWheelArrows &= ~bit;
        }
        return key == -221 ? -1 : -2;
    }

    private static byte[] nextInColumn;
    private static int firstColumn, columns, shift, indexedCount;

    // The handset builds at most 100 terrain segments in i.H(), in collision priority order.
    static void indexTerrain(int[][] terrain, int count) {
        indexedCount = 0;
        if (count <= 0 || count > 100) return;
        int left = Integer.MAX_VALUE, right = Integer.MIN_VALUE;
        for (int i = 0; i < count; ++i) {
            int[] row = terrain[i];
            if (row == null || row.length < 6) return;
            left = Math.min(left, Math.min(row[2], row[4]));
            right = Math.max(right, Math.max(row[2], row[4]));
        }
        shift = 14;  // 64 pixels in the game's 24.8 coordinates
        while ((right >> shift) - (left >> shift) >= 32) ++shift;
        firstColumn = left >> shift;
        columns = (right >> shift) - firstColumn + 1;
        int size = columns * count;
        if (nextInColumn == null || nextInColumn.length < size)
            nextInColumn = new byte[size];
        for (int column = 0; column < columns; ++column) {
            int x = firstColumn + column;
            int next = count;
            for (int i = count - 1; i >= 0; --i) {
                int[] row = terrain[i];
                int x1 = row[2] >> shift, x2 = row[4] >> shift;
                if ((x1 <= x && x <= x2) || (x2 <= x && x <= x1)) next = i;
                nextInColumn[column * count + i] = (byte)next;
            }
        }
        indexedCount = count;
    }

    static int nextTerrainCandidate(int[][] terrain, int index, int count, int x, int y) {
        int base = -1;
        if (count > 0 && count == indexedCount) {
            int column = (x >> shift) - firstColumn;
            if (column < 0 || column >= columns) return count;
            base = column * count;
        }
        while (index < count) {
            if (base >= 0) {
                index = nextInColumn[base + index];
                if (index == count) break;
            }
            int[] segment = terrain[index];
            if (segment == null || segment.length < 6) break;
            int x1 = segment[2], x2 = segment[4];
            if (x1 <= x && x <= x2 || x2 <= x && x <= x1) {
                int y1 = segment[3], y2 = segment[5];
                if (y1 <= y && y <= y2 || y2 <= y && y <= y1) break;
            }
            ++index;
        }
        return index;
    }

    static int skipResource(java.io.InputStream stream, int count) {
        if (stream == null) return 0;
        try {
            return (int)stream.skip(count);
        } catch (java.io.IOException ex) {
            return 0;
        }
    }

    static long nextFrame(long previous, int period) {
        long now = System.currentTimeMillis();
        long elapsed = now - previous;
        if (elapsed < 0 || elapsed >= 4L * period) return now;
        if (elapsed >= 2L * period) return now - period;
        return Math.min(now, previous + period);
    }
}
