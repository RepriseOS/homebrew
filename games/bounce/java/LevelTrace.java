package com.nokia.mid.appl.boun;

public final class LevelTrace {
    // Row-major tile hashes of the eleven maps in the handset release, before save restoration.
    private static final int[] original = {
        0, 0x435f3f5d, 0x8bcd3961, 0x068fccbf, 0x9a62d8ea, 0x6eb5deb1,
        0x2c39c744, 0x787f7bd8, 0xc50744a0, 0xb7513d54, 0x81a1b6dd, 0xf057dad6
    };
    private static byte[][] floor;
    private static String load, fault;
    private static int row, ticks;

    public static void loaded(TileCanvas canvas, int level) {
        short[][] map = canvas.tileMap;
        floor = null;
        row = ticks = 0;
        fault = "";
        load = "level=" + level + " size=" + canvas.mTileMapWidth + "x" + canvas.mTileMapHeight;
        if (map == null || level < 1 || level >= original.length) {
            fault = " invalid level or missing map";
        } else {
            int hash = 1;
            floor = new byte[map.length][];
            for (int y = 0; y < map.length; y++) {
                if (map[y] == null) {
                    fault = " missing row=" + y;
                    floor = null;
                    break;
                }
                floor[y] = new byte[map[y].length];
                for (int x = 0; x < map[y].length; x++) {
                    int tile = map[y][x];
                    hash = hash * 31 + tile;
                    int type = tile & 63;
                    if (type == 1 || type == 2) floor[y][x] = (byte)type;
                }
            }
            load += " loaded=" + Integer.toHexString(hash) + " expected=" + Integer.toHexString(original[level]);
            if (hash != original[level]) fault += " map hash mismatch";
        }
        System.out.println("Bounce " + load + fault);
    }

    public static void sample(BounceCanvas canvas) {
        if (load == null || canvas.mBall == null) return;
        ++ticks;
        boolean changed = false;
        if (floor != null && floor.length != 0 && fault.length() == 0) {
            short[][] map = canvas.tileMap;
            if (map == null || map.length != floor.length || map[row] == null
                    || map[row].length != floor[row].length) {
                fault = " map dimensions changed at row=" + row;
            } else {
                for (int x = 0; x < floor[row].length; x++) {
                    int expected = floor[row][x];
                    int tile = map[row][x];
                    if (expected != 0 && (tile & 63) != expected) {
                        fault = " floor changed at " + x + "," + row + " expected=" + expected + " actual=" + tile;
                        break;
                    }
                }
            }
            changed = fault.length() != 0;
            if (++row == floor.length) row = 0;
        }
        if (changed || (ticks & 31) == 1) {
            Ball ball = canvas.mBall;
            System.out.println("Bounce " + load + fault + " tick=" + ticks + " camera=" + canvas.tileX + ","
                    + canvas.tileY + " ball=" + ball.globalBallX + "," + ball.globalBallY);
        }
    }
}
