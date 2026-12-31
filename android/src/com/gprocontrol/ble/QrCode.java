package com.gprocontrol.ble;

import java.nio.charset.StandardCharsets;

/**
 * Self-contained pure-Java ISO/IEC 18004 QR Code encoder (Byte mode, ECC Level L, Versions 1..6).
 * Supports up to 134 UTF-8 bytes with zero external dependencies.
 */
final class QrCode {
    private static final int[] EXP = new int[512];
    private static final int[] LOG = new int[256];

    // Index = version (1..6)
    private static final int[] MAX_BYTES = { 0, 17, 32, 53, 78, 106, 134 };
    private static final int[] DATA_CODEWORDS = { 0, 19, 34, 55, 80, 108, 136 };
    private static final int[] ECC_PER_BLOCK = { 0, 7, 10, 15, 20, 26, 18 };
    private static final int[] NUM_BLOCKS = { 0, 1, 1, 1, 1, 1, 2 };
    private static final int[][] ALIGN_POS = {
            {},
            {},
            { 6, 18 },
            { 6, 22 },
            { 6, 26 },
            { 6, 30 },
            { 6, 34 },
    };

    static {
        int x = 1;
        for (int i = 0; i < 255; i++) {
            EXP[i] = x;
            LOG[x] = i;
            x <<= 1;
            if ((x & 0x100) != 0) {
                x ^= 0x11D;
            }
        }
        for (int i = 255; i < 512; i++) {
            EXP[i] = EXP[i - 255];
        }
    }

    private QrCode() {}

    static boolean[][] encode(String text) {
        if (text == null) {
            throw new IllegalArgumentException("QR text must not be null");
        }
        byte[] payload = text.getBytes(StandardCharsets.UTF_8);
        int version = chooseVersion(payload.length);
        int size = 17 + version * 4;

        byte[] codewords = buildCodewords(payload, version);
        byte[] fullBits = interleaveWithEcc(codewords, version);

        boolean[][] best = null;
        int bestPenalty = Integer.MAX_VALUE;
        for (int mask = 0; mask < 8; mask++) {
            boolean[][] isFunc = new boolean[size][size];
            boolean[][] matrix = new boolean[size][size];
            drawFunctionPatterns(matrix, isFunc, version, size);
            placeDataBits(matrix, isFunc, fullBits, size);
            applyMask(matrix, isFunc, mask, size);
            drawFormatBits(matrix, mask, size);
            int penalty = computePenalty(matrix, size);
            if (penalty < bestPenalty) {
                bestPenalty = penalty;
                best = matrix;
            }
        }
        return best;
    }

    private static int chooseVersion(int byteLen) {
        for (int v = 1; v <= 6; v++) {
            if (byteLen <= MAX_BYTES[v]) return v;
        }
        throw new IllegalArgumentException("QR payload too long: " + byteLen + " bytes (max 134)");
    }

    private static byte[] buildCodewords(byte[] payload, int version) {
        int totalBytes = DATA_CODEWORDS[version];
        BitBuffer bits = new BitBuffer(totalBytes * 8);
        // Byte mode indicator: 0100
        bits.appendBits(0b0100, 4);
        // Character count indicator: 8 bits for versions 1..9
        bits.appendBits(payload.length, 8);
        for (byte b : payload) {
            bits.appendBits(b & 0xFF, 8);
        }
        // Terminator (up to 4 zero bits)
        int maxBits = totalBytes * 8;
        int terminatorLen = Math.min(4, maxBits - bits.length);
        bits.appendBits(0, terminatorLen);
        // Pad to byte boundary
        int rem = bits.length % 8;
        if (rem != 0) {
            bits.appendBits(0, 8 - rem);
        }
        // Pad codewords alternating 0xEC, 0x11
        boolean padToggle = false;
        while (bits.length < maxBits) {
            bits.appendBits(padToggle ? 0x11 : 0xEC, 8);
            padToggle = !padToggle;
        }
        return bits.toBytes();
    }

    private static byte[] interleaveWithEcc(byte[] data, int version) {
        int blocks = NUM_BLOCKS[version];
        int eccLen = ECC_PER_BLOCK[version];
        int blockDataLen = data.length / blocks;
        int[] generator = rsGenerator(eccLen);

        byte[][] dataBlocks = new byte[blocks][blockDataLen];
        byte[][] eccBlocks = new byte[blocks][eccLen];
        for (int b = 0; b < blocks; b++) {
            System.arraycopy(data, b * blockDataLen, dataBlocks[b], 0, blockDataLen);
            eccBlocks[b] = rsRemainder(dataBlocks[b], generator);
        }

        byte[] out = new byte[data.length + blocks * eccLen];
        int idx = 0;
        for (int i = 0; i < blockDataLen; i++) {
            for (int b = 0; b < blocks; b++) {
                out[idx++] = dataBlocks[b][i];
            }
        }
        for (int i = 0; i < eccLen; i++) {
            for (int b = 0; b < blocks; b++) {
                out[idx++] = eccBlocks[b][i];
            }
        }
        return out;
    }

    private static int gfMul(int a, int b) {
        if (a == 0 || b == 0) return 0;
        return EXP[LOG[a] + LOG[b]];
    }

    private static int[] rsGenerator(int degree) {
        int[] poly = new int[degree + 1];
        poly[0] = 1;
        int len = 1;
        for (int i = 0; i < degree; i++) {
            int root = EXP[i];
            for (int j = len; j >= 1; j--) {
                poly[j] = poly[j] ^ gfMul(poly[j - 1], root);
            }
            len++;
        }
        return poly;
    }

    private static byte[] rsRemainder(byte[] data, int[] generator) {
        int eccLen = generator.length - 1;
        int[] rem = new int[eccLen];
        for (byte b : data) {
            int factor = (b & 0xFF) ^ rem[0];
            System.arraycopy(rem, 1, rem, 0, eccLen - 1);
            rem[eccLen - 1] = 0;
            for (int i = 0; i < eccLen; i++) {
                rem[i] ^= gfMul(generator[i + 1], factor);
            }
        }
        byte[] out = new byte[eccLen];
        for (int i = 0; i < eccLen; i++) {
            out[i] = (byte) rem[i];
        }
        return out;
    }

    private static void setFunc(boolean[][] m, boolean[][] isFunc, int r, int c, boolean dark) {
        m[r][c] = dark;
        isFunc[r][c] = true;
    }

    private static void drawFinder(boolean[][] m, boolean[][] isFunc, int top, int left, int size) {
        for (int dr = -1; dr <= 7; dr++) {
            for (int dc = -1; dc <= 7; dc++) {
                int r = top + dr;
                int c = left + dc;
                if (r < 0 || r >= size || c < 0 || c >= size) continue;
                boolean dark = false;
                if (dr >= 0 && dr <= 6 && dc >= 0 && dc <= 6) {
                    int dist = Math.max(Math.abs(dr - 3), Math.abs(dc - 3));
                    dark = (dist != 2);
                }
                setFunc(m, isFunc, r, c, dark);
            }
        }
    }

    private static void drawAlignment(boolean[][] m, boolean[][] isFunc, int cr, int cc) {
        for (int dr = -2; dr <= 2; dr++) {
            for (int dc = -2; dc <= 2; dc++) {
                int dist = Math.max(Math.abs(dr), Math.abs(dc));
                setFunc(m, isFunc, cr + dr, cc + dc, dist != 1);
            }
        }
    }

    private static void drawFunctionPatterns(boolean[][] m, boolean[][] isFunc, int version, int size) {
        // Timing patterns
        for (int i = 0; i < size; i++) {
            setFunc(m, isFunc, 6, i, (i & 1) == 0);
            setFunc(m, isFunc, i, 6, (i & 1) == 0);
        }
        // Finder patterns + separators
        drawFinder(m, isFunc, 0, 0, size);
        drawFinder(m, isFunc, 0, size - 7, size);
        drawFinder(m, isFunc, size - 7, 0, size);

        // Alignment patterns (skip corners overlapping finder patterns)
        int[] pos = ALIGN_POS[version];
        int last = pos.length - 1;
        for (int i = 0; i < pos.length; i++) {
            for (int j = 0; j < pos.length; j++) {
                if ((i == 0 && j == 0) || (i == 0 && j == last) || (i == last && j == 0)) {
                    continue;
                }
                drawAlignment(m, isFunc, pos[i], pos[j]);
            }
        }

        // Reserve format info areas (filled later per mask)
        for (int i = 0; i <= 8; i++) {
            if (i != 6) {
                setFunc(m, isFunc, 8, i, false);
                setFunc(m, isFunc, i, 8, false);
            }
        }
        for (int i = 0; i < 8; i++) {
            setFunc(m, isFunc, 8, size - 1 - i, false);
        }
        for (int i = 0; i < 7; i++) {
            setFunc(m, isFunc, size - 1 - i, 8, false);
        }
        // Fixed dark module
        setFunc(m, isFunc, size - 8, 8, true);
    }

    static int formatBitsForMask(int mask) {
        // ECC Level L = 0b01
        int data = (0b01 << 3) | (mask & 0x07);
        int rem = data;
        for (int i = 0; i < 10; i++) {
            rem = (rem << 1) ^ (((rem >>> 9) & 1) * 0x537);
        }
        return ((data << 10) | (rem & 0x3FF)) ^ 0x5412;
    }

    private static void drawFormatBits(boolean[][] m, int mask, int size) {
        int bits = formatBitsForMask(mask);
        // Copy 1 around top-left finder: bit 14 at (8,0) .. bit 0 at (0,8)
        int[] r1 = { 8, 8, 8, 8, 8, 8, 8, 8, 7, 5, 4, 3, 2, 1, 0 };
        int[] c1 = { 0, 1, 2, 3, 4, 5, 7, 8, 8, 8, 8, 8, 8, 8, 8 };
        for (int i = 0; i < 15; i++) {
            boolean dark = ((bits >>> (14 - i)) & 1) != 0;
            m[r1[i]][c1[i]] = dark;
        }
        // Copy 2 split between bottom-left (col 8) and top-right (row 8)
        for (int i = 0; i < 7; i++) {
            boolean dark = ((bits >>> (14 - i)) & 1) != 0;
            m[size - 1 - i][8] = dark;
        }
        for (int i = 0; i < 8; i++) {
            boolean dark = ((bits >>> (7 - i)) & 1) != 0;
            m[8][size - 8 + i] = dark;
        }
    }

    private static void placeDataBits(boolean[][] m, boolean[][] isFunc, byte[] data, int size) {
        int bitIdx = 0;
        int totalBits = data.length * 8;
        boolean upward = true;
        for (int right = size - 1; right >= 1; right -= 2) {
            if (right == 6) right = 5; // skip vertical timing pattern
            for (int step = 0; step < size; step++) {
                int r = upward ? (size - 1 - step) : step;
                for (int offset = 0; offset < 2; offset++) {
                    int c = right - offset;
                    if (!isFunc[r][c]) {
                        boolean dark = false;
                        if (bitIdx < totalBits) {
                            dark = ((data[bitIdx >>> 3] >>> (7 - (bitIdx & 7))) & 1) != 0;
                            bitIdx++;
                        }
                        m[r][c] = dark;
                    }
                }
            }
            upward = !upward;
        }
    }

    private static void applyMask(boolean[][] m, boolean[][] isFunc, int mask, int size) {
        for (int r = 0; r < size; r++) {
            for (int c = 0; c < size; c++) {
                if (isFunc[r][c]) continue;
                boolean invert;
                switch (mask) {
                    case 0: invert = (r + c) % 2 == 0; break;
                    case 1: invert = r % 2 == 0; break;
                    case 2: invert = c % 3 == 0; break;
                    case 3: invert = (r + c) % 3 == 0; break;
                    case 4: invert = (r / 2 + c / 3) % 2 == 0; break;
                    case 5: invert = ((r * c) % 2 + (r * c) % 3) == 0; break;
                    case 6: invert = (((r * c) % 2 + (r * c) % 3) % 2) == 0; break;
                    default: invert = (((r + c) % 2 + (r * c) % 3) % 2) == 0; break;
                }
                if (invert) m[r][c] = !m[r][c];
            }
        }
    }

    private static int computePenalty(boolean[][] m, int size) {
        int penalty = 0;
        // Rule 1: runs of 5+ identical modules in rows and columns
        for (int i = 0; i < size; i++) {
            int rowRun = 1;
            int colRun = 1;
            for (int j = 1; j < size; j++) {
                if (m[i][j] == m[i][j - 1]) {
                    rowRun++;
                } else {
                    if (rowRun >= 5) penalty += 3 + (rowRun - 5);
                    rowRun = 1;
                }
                if (m[j][i] == m[j - 1][i]) {
                    colRun++;
                } else {
                    if (colRun >= 5) penalty += 3 + (colRun - 5);
                    colRun = 1;
                }
            }
            if (rowRun >= 5) penalty += 3 + (rowRun - 5);
            if (colRun >= 5) penalty += 3 + (colRun - 5);
        }
        // Rule 2: 2x2 blocks of identical color
        for (int r = 0; r < size - 1; r++) {
            for (int c = 0; c < size - 1; c++) {
                boolean v = m[r][c];
                if (v == m[r][c + 1] && v == m[r + 1][c] && v == m[r + 1][c + 1]) {
                    penalty += 3;
                }
            }
        }
        // Rule 3: finder-like patterns 1:1:3:1:1 with 4 light modules on either side
        for (int r = 0; r < size; r++) {
            for (int c = 0; c <= size - 11; c++) {
                if (matchesFinderPenalty(m, r, c, 0, 1)) penalty += 40;
            }
        }
        for (int c = 0; c < size; c++) {
            for (int r = 0; r <= size - 11; r++) {
                if (matchesFinderPenalty(m, r, c, 1, 0)) penalty += 40;
            }
        }
        // Rule 4: balance of dark vs light modules
        int darkCount = 0;
        int total = size * size;
        for (int r = 0; r < size; r++) {
            for (int c = 0; c < size; c++) {
                if (m[r][c]) darkCount++;
            }
        }
        int k = Math.abs(darkCount * 20 - total * 10) / total;
        penalty += k * 10;
        return penalty;
    }

    private static boolean matchesFinderPenalty(boolean[][] m, int r, int c, int dr, int dc) {
        // 1 0 1 1 1 0 1 followed by 0 0 0 0, OR 0 0 0 0 followed by 1 0 1 1 1 0 1
        boolean p1 = m[r][c] && !m[r + dr][c + dc] && m[r + 2 * dr][c + 2 * dc]
                && m[r + 3 * dr][c + 3 * dc] && m[r + 4 * dr][c + 4 * dc]
                && !m[r + 5 * dr][c + 5 * dc] && m[r + 6 * dr][c + 6 * dc]
                && !m[r + 7 * dr][c + 7 * dc] && !m[r + 8 * dr][c + 8 * dc]
                && !m[r + 9 * dr][c + 9 * dc] && !m[r + 10 * dr][c + 10 * dc];
        boolean p2 = !m[r][c] && !m[r + dr][c + dc] && !m[r + 2 * dr][c + 2 * dc]
                && !m[r + 3 * dr][c + 3 * dc] && m[r + 4 * dr][c + 4 * dc]
                && !m[r + 5 * dr][c + 5 * dc] && m[r + 6 * dr][c + 6 * dc]
                && m[r + 7 * dr][c + 7 * dc] && m[r + 8 * dr][c + 8 * dc]
                && !m[r + 9 * dr][c + 9 * dc] && m[r + 10 * dr][c + 10 * dc];
        return p1 || p2;
    }

    private static final class BitBuffer {
        private final byte[] buf;
        int length;

        BitBuffer(int maxBits) {
            this.buf = new byte[(maxBits + 7) / 8];
        }

        void appendBits(int value, int count) {
            for (int i = count - 1; i >= 0; i--) {
                if (((value >>> i) & 1) != 0) {
                    buf[length >>> 3] |= (byte) (1 << (7 - (length & 7)));
                }
                length++;
            }
        }

        byte[] toBytes() {
            return buf;
        }
    }
}
