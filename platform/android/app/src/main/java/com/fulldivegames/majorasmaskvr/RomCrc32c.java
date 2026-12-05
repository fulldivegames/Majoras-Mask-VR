package com.fulldivegames.majorasmaskvr;

/** Castagnoli CRC for Android versions that predate java.util.zip.CRC32C (API 34). */
final class RomCrc32c {
    private static final int[] TABLE = table();
    private int value = -1;
    private static int[] table() {
        int[] values = new int[256];
        for (int i = 0; i < values.length; ++i) {
            int crc = i;
            for (int bit = 0; bit < 8; ++bit) crc = (crc >>> 1) ^ ((crc & 1) != 0 ? 0x82f63b78 : 0);
            values[i] = crc;
        }
        return values;
    }
    void update(byte[] bytes, int offset, int length) {
        if (offset < 0 || length < 0 || offset > bytes.length - length) throw new IndexOutOfBoundsException();
        int crc = value;
        for (int i = offset, end = offset + length; i < end; ++i) crc = TABLE[(crc ^ bytes[i]) & 255] ^ (crc >>> 8);
        value = crc;
    }
    long getValue() { return (~value) & 0xffffffffL; }
}
