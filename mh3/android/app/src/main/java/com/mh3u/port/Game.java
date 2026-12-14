package com.mh3u.port;

/**
 * Keeps the supported USA MH3U and Japanese MH3G identities together so save and library paths stay isolated.
 */
final class Game {
    private Game() {}

    static final long USA_ID = 0x000AE400L, JPN_ID = 0x00048100L;
    static final long[] UNIQUE_IDS = {USA_ID, JPN_ID};
    static final boolean NEEDS_UPDATE = false;
    static final String TITLE = "00040000000AE400", TITLE_LOW = "000ae400", EXT_ID = "00000AE4";
    static final String JPN_TITLE = "0004000000048100", JPN_TITLE_LOW = "00048100", JPN_EXT_ID = "00000481";
    static final String NAME = "Monster Hunter 3 Ultimate", SHORT = "MH3U";
    static final String USA_LIBRARY = "libmh4u_code_native.so", JPN_LIBRARY = "libmh3g_jpn_code_native.so";

    static String titleLow(long programId) {
        long id = programId & 0xFFFFFFFFL;
        return id == JPN_ID ? JPN_TITLE_LOW : id == USA_ID ? TITLE_LOW : "";
    }

    static String title(boolean japanese) { return japanese ? JPN_TITLE : TITLE; }

    static String title(long programId) {
        String low = titleLow(programId);
        return low.isEmpty() ? "" : "00040000" + low;
    }

    static String extId(String titleLow) {
        try { return String.format(java.util.Locale.ROOT, "%08X", Long.parseLong(titleLow, 16) >>> 8); }
        catch (NumberFormatException e) { return ""; }
    }

    static boolean japanese(long programId) { return titleLow(programId).equals(JPN_TITLE_LOW); }

    /** The extracted exheader selects both the runtime data directory and the region-specific save paths. */
    static long programId(android.content.Context c) {
        try (java.io.RandomAccessFile f = new java.io.RandomAccessFile(new java.io.File(AppHome.privateRoot(c), "game/exheader.bin"), "r")) {
            f.seek(0x200);
            long id = 0;
            for (int i = 0; i < 8; i++) id |= (f.readUnsignedByte() & 0xffL) << (i * 8);
            if (!titleLow(id).isEmpty()) return id;
        } catch (java.io.IOException ignored) {
        }
        return 0x00040000000AE400L;
    }

    static String titleLow(android.content.Context c) { return titleLow(programId(c)); }
    static String title(android.content.Context c) { return title(programId(c)); }
    static String extId(android.content.Context c) { return extId(titleLow(c)); }
    static boolean japanese(android.content.Context c) { return japanese(programId(c)); }
    static java.io.File userDir(android.content.Context c) {
        return new java.io.File(AppHome.home(c), japanese(c) ? "user-jpn" : "user");
    }

    static String library(boolean japanese) { return japanese ? JPN_LIBRARY : USA_LIBRARY; }
    /** The save's files: system and a file a hunter (user2 and user3 only once those slots are used). */
    static final String[] SAVE_FILES = {"system", "user1", "user2", "user3"};
    /** Their sizes as the game writes them: system's exactly; a hunter's file at least this (a shorter one is cut). */
    static final int SYSTEM_SIZE = 12288, USER_SIZE = 35328;
    /** The save archive's format record (FormatSaveData's values for MH3U: 32 folders, 32 files, duplicate data). */
    static final byte[] SAVE_METADATA = {0, 0, 4, 0, 32, 0, 0, 0, 32, 0, 0, 0, 1, 0, 0, 0};
    /** Region labels in Checkpoint/JKSM backup folder names, lower case. */
    static String backupTitle(String lower) {
        if (lower.startsWith("0x00ae4") || lower.contains("monster hunter 3 ultimate") || lower.contains("mh3u"))
            return TITLE_LOW;
        if (lower.startsWith("0x00481") || lower.contains("monster hunter 3g") || lower.contains("mh3g"))
            return JPN_TITLE_LOW;
        return "";
    }

    static boolean backupFolder(String lower) {
        return !backupTitle(lower).isEmpty() || lower.contains("monster hunter 3");
    }

    static boolean ours(long programId) {
        long unique = programId & 0xFFFFFFFFL;
        for (long id : UNIQUE_IDS) if (unique == id) return true;
        return false;
    }
}
