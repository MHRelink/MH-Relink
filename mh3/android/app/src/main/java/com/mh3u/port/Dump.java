package com.mh3u.port;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;

/**
 * The player's dump, read in place: a decrypted .3ds/.cci (NCSD), .cxi (NCCH) or .cia. The same rules as the
 * runtime's dump_source.cpp (mh4n native/src/services/fs), which serves the RomFS straight from these files: here
 * the small files the loader reads are written (exheader.bin, the decompressed code.bin, icon.bin) with source.txt.
 * Errors are messages a player can act on, in Spanish or English.
 */
final class Dump {
    static final long USA = 0x00126300L, EUR = 0x00126100L;
    static final long MH3G_JPN = 0x00048100L;
    // Monster Hunter 4G (Japan, mh4n config/versions.json's jpn_mh4g): recognized, to say why it can't be used yet (its
    // code has no address map: the tools can't make its library)
    static final long MH4G = 0x0011D700L;

    static final class Ncch {
        long base, programId, exefsOffset, exefsSize, romfsOffset, romfsSize, ciaTitleId;
        int exheaderSize, ciaVersion;
        boolean noCrypto, cia;
    }

    static final class Problem extends Exception {
        Problem(String m) { super(m); }
    }

    private final boolean es, zh;

    Dump(boolean es, boolean zh) { this.es = es; this.zh = zh; }

    private String t(String spanish, String english) {
        if (zh) {
            switch (english) {
                case "The file ends too early (a copy cut short?).": return "文件提前结束，可能是副本不完整。";
                case "The file could not be read.": return "无法读取文件。";
                case "This is not a 3DS game.": return "这不是有效的 3DS 游戏文件。";
                case "The game's partition is empty.": return "游戏分区为空。";
                case "This .cia is not one the app knows.": return "此 .cia 文件格式无法识别。";
                case "The .cia is encrypted: it has to be a decrypted copy of your own.": return ".cia 文件已加密，请使用你自己的解密副本。";
                case "The .cia has no game content.": return ".cia 文件中没有游戏内容。";
                case "This is not a 3DS game (.3ds, .cci, .cxi or .cia).": return "文件不是 3DS 游戏（应为 .3ds、.cci、.cxi 或 .cia）。";
                case "The game has no ExeFS.": return "游戏文件缺少 ExeFS。";
                case "The ExeFS is damaged.": return "ExeFS 文件已损坏。";
                case "The game is encrypted: it has to be a decrypted copy of your own.": return "游戏文件已加密，请使用你自己的解密副本。";
                case "The game has no exheader.": return "游戏文件缺少 exheader。";
                case "The game has no code.": return "游戏文件缺少代码。";
                case "The game's code is damaged.": return "游戏代码已损坏。";
                case "The game's files could not be read: ": return "无法读取游戏文件：";
                case "The game or its update is encrypted: they have to be decrypted copies of your own.": return "游戏或更新文件已加密，请使用你自己的解密副本。";
                case "The game is not Monster Hunter 3 Ultimate.": return "此文件不是受支持的 MH3U 美版。";
                case "The second file is not an update: it has to be the 1.3.0 update's .cia.": return "第二个文件不是更新文件；应为 1.3.0 更新版 .cia。";
                case "The update is not this game's: they have to be of the same region.": return "更新文件与此游戏不属于同一区域。";
                case "The update has no exheader.": return "更新文件缺少 exheader。";
                case "The update has no code.": return "更新文件缺少代码。";
                case "The update's code is damaged.": return "更新文件中的代码已损坏。";
                default: return "游戏文件无法读取或与当前支持的版本不匹配，请检查文件是否完整且已解密。";
            }
        }
        return es ? spanish : english;
    }

    private static long le32(byte[] b, int o) {
        return (b[o] & 0xFFL) | (b[o + 1] & 0xFFL) << 8 | (b[o + 2] & 0xFFL) << 16 | (b[o + 3] & 0xFFL) << 24;
    }
    private static long le64(byte[] b, int o) { return le32(b, o) | le32(b, o + 4) << 32; }
    private static long be32(byte[] b, int o) {
        return (b[o] & 0xFFL) << 24 | (b[o + 1] & 0xFFL) << 16 | (b[o + 2] & 0xFFL) << 8 | (b[o + 3] & 0xFFL);
    }
    private static int be16(byte[] b, int o) { return (b[o] & 0xFF) << 8 | (b[o + 1] & 0xFF); }
    private static long be64(byte[] b, int o) { return be32(b, o) << 32 | be32(b, o + 4); }
    private static long align(long x, long a) { return (x + a - 1) / a * a; }
    private static boolean magic(byte[] b, int o, String m) {
        for (int i = 0; i < 4; i++) if (b[o + i] != m.charAt(i)) return false;
        return true;
    }

    private byte[] read(RandomAccessFile f, long at, int size) throws Problem {
        try {
            if (at < 0 || at + size > f.length()) throw new Problem(t("El archivo termina antes de tiempo (¿una copia cortada?).",
                                                                      "The file ends too early (a copy cut short?)."));
            byte[] b = new byte[size];
            f.seek(at);
            f.readFully(b);
            return b;
        } catch (IOException e) {
            throw new Problem(t("No se pudo leer el archivo.", "The file could not be read."));
        }
    }

    private Ncch ncchAt(RandomAccessFile f, long base) throws Problem {
        byte[] h = read(f, base, 0x200);
        if (!magic(h, 0x100, "NCCH")) throw new Problem(t("No es un juego de 3DS.", "This is not a 3DS game."));
        Ncch n = new Ncch();
        n.base = base;
        n.programId = le64(h, 0x118);
        n.exheaderSize = (int) le32(h, 0x180);
        long unit = 0x200L << (h[0x188 + 6] & 0xFF);
        n.exefsOffset = le32(h, 0x1A0) * unit;
        n.exefsSize = le32(h, 0x1A4) * unit;
        n.romfsOffset = le32(h, 0x1B0) * unit;
        n.romfsSize = le32(h, 0x1B4) * unit;
        n.noCrypto = (h[0x188 + 7] & 0x04) != 0;
        return n;
    }

    /** The game's NCCH: an NCSD's partition 0, a CIA's content 0, or an NCCH at 0. */
    Ncch find(RandomAccessFile f) throws Problem {
        byte[] head = read(f, 0, 0x200);
        if (magic(head, 0x100, "NCSD")) {
            if (le32(head, 0x124) == 0) throw new Problem(t("La partición del juego está vacía.", "The game's partition is empty."));
            return ncchAt(f, le32(head, 0x120) * 0x200L);
        }
        if (magic(head, 0x100, "NCCH")) return ncchAt(f, 0);
        if (le32(head, 0) == 0x2020) {
            long certOff = align(le32(head, 0), 64), tikOff = align(certOff + le32(head, 8), 64);
            long tmdOff = align(tikOff + le32(head, 12), 64);
            int tmdSize = (int) le32(head, 16);
            long contentOff = align(tmdOff + tmdSize, 64);
            byte[] tmd = read(f, tmdOff, tmdSize);
            int sig = (int) be32(tmd, 0), sigLen;
            switch (sig) {
                case 0x10000: case 0x10003: sigLen = 0x200 + 0x3C; break;
                case 0x10001: case 0x10004: sigLen = 0x100 + 0x3C; break;
                case 0x10002: case 0x10005: sigLen = 0x3C + 0x40; break;
                default: throw new Problem(t("Este .cia no es uno que la app conozca.", "This .cia is not one the app knows."));
            }
            int th = 4 + sigLen, chunks = th + 0xC4 + 0x24 * 64;
            long titleId = be64(tmd, th + 0x4C);
            int version = be16(tmd, th + 0x9C), count = be16(tmd, th + 0x9E);
            long pos = contentOff;
            for (int i = 0; i < count && chunks + i * 0x30 + 0x10 <= tmd.length; i++) {
                int c = chunks + i * 0x30;
                int index = be16(tmd, c + 4), type = be16(tmd, c + 6);
                long size = be64(tmd, c + 8);
                if (index == 0) {
                    if ((type & 1) != 0)
                        throw new Problem(t("El .cia está cifrado: tiene que ser una copia descifrada, la tuya.",
                                            "The .cia is encrypted: it has to be a decrypted copy of your own."));
                    Ncch n = ncchAt(f, pos);
                    n.cia = true;
                    n.ciaTitleId = titleId;
                    n.ciaVersion = version;
                    return n;
                }
                pos += size;
            }
            throw new Problem(t("El .cia no tiene contenido del juego.", "The .cia has no game content."));
        }
        throw new Problem(t("No es un juego de 3DS (.3ds, .cci, .cxi o .cia).", "This is not a 3DS game (.3ds, .cci, .cxi or .cia)."));
    }

    byte[] exefsFile(RandomAccessFile f, Ncch n, String name) throws Problem {
        if (n.exefsSize < 0x200) throw new Problem(t("El juego no tiene ExeFS.", "The game has no ExeFS."));
        byte[] h = read(f, n.base + n.exefsOffset, 0x200);
        for (int i = 0; i < 10; i++) {
            int o = i * 16;
            int len = 0;
            while (len < 8 && h[o + len] != 0) len++;
            String entry = new String(h, o, len, StandardCharsets.US_ASCII);
            long off = le32(h, o + 8), size = le32(h, o + 12);
            if (size != 0 && entry.equals(name)) {
                if (0x200 + off + size > n.exefsSize) throw new Problem(t("El ExeFS está dañado.", "The ExeFS is damaged."));
                return read(f, n.base + n.exefsOffset + 0x200 + off, (int) size);
            }
        }
        return null;
    }

    /** Backward LZ77, as the 3DS compresses its ExeFS .code (tools/blz.py). */
    static byte[] blz(byte[] data) throws IOException {
        int size = data.length;
        if (size < 8) throw new IOException("blz");
        long topBottom = le32(data, size - 8), originalBottom = le32(data, size - 4);
        int top = (int) (topBottom & 0xFFFFFF), bottom = (int) (topBottom >>> 24);
        if (bottom < 8 || bottom > 11 || top < bottom || top > size) throw new IOException("blz footer");
        int outSize = (int) (size + originalBottom);
        byte[] out = new byte[outSize];
        System.arraycopy(data, 0, out, 0, size);
        int src = size - bottom, dst = outSize, end = size - top;
        while (src > end) {
            int flags = data[--src] & 0xFF;
            for (int i = 0; i < 8; i++) {
                if ((flags & 0x80) == 0) {
                    if (src - end < 1 || dst - end < 1) throw new IOException("blz literal");
                    out[--dst] = data[--src];
                } else {
                    if (src - end < 2) throw new IOException("blz reference");
                    src -= 2;
                    int hi = data[src + 1] & 0xFF, lo = data[src] & 0xFF;
                    int length = (hi >> 4) + 3, disp = (((hi & 0x0F) << 8) | lo) + 3;
                    if (dst - end < length || dst + disp > outSize) throw new IOException("blz reference");
                    for (int k = 0; k < length; k++) {
                        --dst;
                        out[dst] = out[dst + disp];
                    }
                }
                flags = (flags << 1) & 0xFF;
                if (src <= end) break;
            }
        }
        return out;
    }

    /** What a file is, for the folder's list: the game, its update, or nothing of ours (null). */
    String describe(File file) {
        try (RandomAccessFile f = new RandomAccessFile(file, "r")) {
            Ncch n = find(f);
            long id = n.programId;
            long unique = id & 0xFFFFFFFFL;
            boolean ours = Game.ours(id);
            if ((id >>> 32) == 0x00040000L && (id & 0xFFFFFFFFL) == MH3G_JPN) return "jpn";
            if ((id >>> 32) == 0x00040000L && ours) return "game";
            if ((id >>> 32) == 0x0004000EL && ours)
                return (id & 0xFFFFFFFFL) == MH3G_JPN ? "jpn_update" : "update";
        } catch (Exception ignored) {
        }
        return null;
    }

    /** Writes the game folder from the game and its update; a Problem says what to fix. */
    /**
     * The game folder from a game without an update (Game.NEEDS_UPDATE false, MH3U): the base game's exheader, code and
     * icon, and its RomFS read in place (source.txt).
     */
    void prepareBase(File base, File folder) throws Problem {
        try (RandomAccessFile g = new RandomAccessFile(base, "r")) {
            Ncch game = find(g);
            if (!game.noCrypto)
                throw new Problem(t("El juego está cifrado: tiene que ser una copia descifrada, la tuya.",
                                    "The game is encrypted: it has to be a decrypted copy of your own."));
            long gid = game.programId;
            if ((gid >>> 32) != 0x00040000L || !Game.ours(gid))
                throw new Problem(t("El juego no es " + Game.NAME + ".", "The game is not " + Game.NAME + "."));
            if (game.exheaderSize == 0) throw new Problem(t("El juego no tiene exheader.", "The game has no exheader."));
            byte[] exheader = read(g, game.base + 0x200, 0x800);
            byte[] code = exefsFile(g, game, ".code");
            if (code == null) throw new Problem(t("El juego no tiene código.", "The game has no code."));
            if ((exheader[0x0D] & 1) != 0) {
                try {
                    code = blz(code);
                } catch (IOException e) {
                    throw new Problem(t("El código del juego está dañado.", "The game's code is damaged."));
                }
            }
            byte[] icon = exefsFile(g, game, "icon");
            folder.mkdirs();
            write(new File(folder, "exheader.bin"), exheader);
            write(new File(folder, "code.bin"), code);
            if (icon != null) write(new File(folder, "icon.bin"), icon);
            else new File(folder, "icon.bin").delete();
            new File(folder, "romfs.bin").delete();
            new File(folder, "update_romfs.bin").delete();
            write(new File(folder, "source.txt"), ("base=" + base.getAbsolutePath() + "\n").getBytes(StandardCharsets.UTF_8));
            write(new File(folder, "info.txt"), String.format("base game     : program %016X\ninput base  : %s, %d bytes\n", gid,
                    base.getAbsolutePath(), base.length()).getBytes(StandardCharsets.UTF_8));
        } catch (IOException e) {
            throw new Problem(t("No se pudieron leer los archivos del juego: ", "The game's files could not be read: ") + e.getMessage());
        }
    }

    void prepare(File base, File update, File folder) throws Problem {
        if (update == null && !Game.NEEDS_UPDATE) {
            prepareBase(base, folder);
            return;
        }
        try (RandomAccessFile g = new RandomAccessFile(base, "r"); RandomAccessFile u = new RandomAccessFile(update, "r")) {
            Ncch game = find(g), patch = find(u);
            if (!game.noCrypto || !patch.noCrypto)
                throw new Problem(t("El juego o su actualización están cifrados: tienen que ser copias descifradas, las tuyas.",
                                    "The game or its update is encrypted: they have to be decrypted copies of your own."));
            long gid = game.programId, uid = patch.programId;
            if ((gid & 0xFFFFFFFFL) == MH4G || (uid & 0xFFFFFFFFL) == MH4G)
                throw new Problem(t("Esto es Monster Hunter 4G (Japón). El port todavía no lo corre: su código es distinto del de "
                                    + "MH3U y las herramientas aún no tienen sus direcciones, así que no pueden hacer su librería. "
                                    + "Usa MH3U (América o Europa) con su actualización.",
                                    "This is Monster Hunter 4G (Japan). The port doesn't run it yet: its code differs from MH3U's "
                                    + "and the tools don't have its addresses yet, so they can't make its library. Use MH3U "
                                    + "(America or Europe) with its update."));
            if ((gid >>> 32) != 0x00040000L || ((gid & 0xFFFFFFFFL) != USA && (gid & 0xFFFFFFFFL) != EUR))
                throw new Problem(t("El juego no es Monster Hunter 3 Ultimate.", "The game is not Monster Hunter 3 Ultimate."));
            if ((uid >>> 32) != 0x0004000EL)
                throw new Problem(t("El segundo archivo no es una actualización: tiene que ser el .cia de la actualización 1.3.0.",
                                    "The second file is not an update: it has to be the 1.3.0 update's .cia."));
            if ((uid & 0xFFFFFFFFL) != (gid & 0xFFFFFFFFL))
                throw new Problem(t("La actualización no es de este juego: tienen que ser de la misma región.",
                                    "The update is not this game's: they have to be of the same region."));
            if (patch.exheaderSize == 0) throw new Problem(t("La actualización no tiene exheader.", "The update has no exheader."));
            byte[] exheader = read(u, patch.base + 0x200, 0x800);
            byte[] code = exefsFile(u, patch, ".code");
            if (code == null) throw new Problem(t("La actualización no tiene código.", "The update has no code."));
            if ((exheader[0x0D] & 1) != 0) {
                try {
                    code = blz(code);
                } catch (IOException e) {
                    throw new Problem(t("El código de la actualización está dañado.", "The update's code is damaged."));
                }
            }
            byte[] icon = exefsFile(u, patch, "icon");
            folder.mkdirs();
            write(new File(folder, "exheader.bin"), exheader);
            write(new File(folder, "code.bin"), code);
            if (icon != null) write(new File(folder, "icon.bin"), icon);
            else new File(folder, "icon.bin").delete();
            new File(folder, "romfs.bin").delete();
            new File(folder, "update_romfs.bin").delete();
            write(new File(folder, "source.txt"),
                  ("base=" + base.getAbsolutePath() + "\nupdate=" + update.getAbsolutePath() + "\n").getBytes(StandardCharsets.UTF_8));
            write(new File(folder, "info.txt"), String.format("base game     : program %016X\nupdate        : title %016X, version %d\n"
                    + "input base  : %s, %d bytes\ninput update: %s, %d bytes\n", gid, uid, patch.ciaVersion,
                    base.getAbsolutePath(), base.length(), update.getAbsolutePath(), update.length()).getBytes(StandardCharsets.UTF_8));
        } catch (IOException e) {
            throw new Problem(t("No se pudieron leer los archivos del juego: ", "The game's files could not be read: ") + e.getMessage());
        }
    }

    private static void write(File to, byte[] bytes) throws IOException {
        File tmp = new File(to.getParentFile(), to.getName() + ".tmp");
        try (FileOutputStream out = new FileOutputStream(tmp)) {
            out.write(bytes);
        }
        to.delete();
        if (!tmp.renameTo(to)) throw new IOException(to.getName());
    }
}
