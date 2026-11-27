package org.pokeplatinum.port;

import android.graphics.Bitmap;
import android.util.Log;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * What the pickers show about a game ("cart") in an engine's data folder: its name, the version it is (from the ROM
 * header's game code) and its DS icon (from the ROM's banner). Read-only, from the files libntr's "Add a game"
 * extracted: header.bin, banner.bin, cart.name. libntr's sim_carts.cpp owns the carts and their order
 * (SIM_Carts_List); {@link #list} follows it so that a picker's cards can be matched to their folders.
 */
final class GameCart {
    private static final String TAG = "GameCart";

    /** The DS icon's size, in pixels. */
    static final int ICON_SIZE = 32;
    private static final int BANNER_ICON = 0x20;
    private static final int BANNER_PALETTE = 0x220;
    private static final int BANNER_BYTES = 0x240;
    private static final int HEADER_GAME_CODE = 0x0C;

    final File folder;
    /** The name the picker shows (cart.name), or "". */
    final String name;
    /** The ROM header's four-letter game code, or "". */
    final String gameCode;

    private GameCart(File folder) {
        this.folder = folder;
        this.name = firstLine(new File(folder, "cart.name"));
        byte[] header = readHeader(new File(folder, "header.bin"));
        this.gameCode = gameCode(header);
    }

    /** The game in this folder, or null when no ROM was extracted there. */
    static GameCart in(File folder) {
        return folder != null && new File(folder, "header.bin").isFile() ? new GameCart(folder) : null;
    }

    /** An engine's games, in the picker's order: the data folder's own, then carts/cart2, cart3... */
    static List<GameCart> list(File dataFolder) {
        List<GameCart> carts = new ArrayList<>();
        GameCart base = in(dataFolder);
        if (base != null) {
            carts.add(base);
        }
        File[] folders = new File(dataFolder, "carts").listFiles(File::isDirectory);
        if (folders != null) {
            // Shorter names first, as sim_carts.cpp sorts them (cart9 before cart10)
            Arrays.sort(folders, (a, b) -> a.getName().length() != b.getName().length()
                ? a.getName().length() - b.getName().length() : a.getName().compareTo(b.getName()));
            for (File folder : folders) {
                GameCart cart = in(folder);
                if (cart != null) {
                    carts.add(cart);
                }
            }
        }
        return carts;
    }

    /**
     * The cart behind a picker's card: the one of that name (the nth of them for the nth card of that name), else
     * the one at the card's place in the list.
     */
    static GameCart forCard(List<GameCart> carts, String cardTitle, int cardIndex, int sameTitleBefore) {
        int seen = 0;
        for (GameCart cart : carts) {
            if (cart.name.equals(cardTitle) && seen++ == sameTitleBefore) {
                return cart;
            }
        }
        return cardIndex >= 0 && cardIndex < carts.size() ? carts.get(cardIndex) : null;
    }

    /** The official version this ROM is (or is a hack of), by its game code: "HeartGold"; "" when unknown. */
    String baseVersion() {
        if (gameCode.length() != 4) {
            return "";
        }
        // The first three letters are the game, the fourth its region
        switch (gameCode.substring(0, 3)) {
            case "CPU": return "Platinum";
            case "IPK": return "HeartGold";
            case "IPG": return "SoulSilver";
            default: return "";
        }
    }

    /**
     * Whether this is the official game rather than a hack of it. The engines name their games in cart.name
     * (SIM_Prj_CartName): an official one is "Pokemon [version]", or just "Pokemon" from a build that could not tell.
     */
    boolean isOfficial() {
        String base = baseVersion();
        return name.isEmpty() || name.equals("Pokemon") || (!base.isEmpty()
            && (name.equals(base) || name.equals("Pokemon " + base) || name.equals("Pokémon " + base)));
    }

    /** The picker's bottom-right label, large line: the version for an official game, a hack's own name. */
    String versionTitle() {
        if (isOfficial()) {
            String base = baseVersion();
            return base.isEmpty() ? name : base;
        }
        return name;
    }

    /** Its small line: "Version" under an official game, the version a hack is built on. */
    String versionNote() {
        String base = baseVersion();
        if (base.isEmpty()) {
            return "";
        }
        return isOfficial() ? "Version" : base + " Version hack";
    }

    /**
     * The ROM's 32x32 DS icon (banner.bin: sixteen 8x8 tiles of 4-bit pixels at 0x20, then sixteen 15-bit colours,
     * the first of them clear), or null without a readable banner.
     */
    Bitmap icon() {
        File file = new File(folder, "banner.bin");
        byte[] banner = new byte[BANNER_BYTES];
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            if (in.length() < BANNER_BYTES) {
                return null;
            }
            in.readFully(banner);
        } catch (IOException e) {
            Log.w(TAG, "No icon in " + file + ": " + e);
            return null;
        }
        int[] palette = new int[16];
        for (int i = 1; i < 16; i++) {
            int color = (banner[BANNER_PALETTE + i * 2] & 0xFF) | (banner[BANNER_PALETTE + i * 2 + 1] & 0xFF) << 8;
            int red = color & 31;
            int green = color >> 5 & 31;
            int blue = color >> 10 & 31;
            palette[i] = 0xFF000000 | (red << 3 | red >> 2) << 16 | (green << 3 | green >> 2) << 8
                | (blue << 3 | blue >> 2);
        }
        int[] pixels = new int[ICON_SIZE * ICON_SIZE];
        for (int y = 0; y < ICON_SIZE; y++) {
            for (int x = 0; x < ICON_SIZE; x++) {
                int tile = (y / 8) * 4 + x / 8;
                int value = banner[BANNER_ICON + tile * 32 + (y % 8) * 4 + (x % 8) / 2] & 0xFF;
                pixels[y * ICON_SIZE + x] = palette[(x & 1) == 0 ? value & 15 : value >> 4];
            }
        }
        return Bitmap.createBitmap(pixels, ICON_SIZE, ICON_SIZE, Bitmap.Config.ARGB_8888);
    }

    /**
     * Whether the game's cartridge is the kind with an infrared port (HeartGold and SoulSilver's, for the
     * Pokewalker): Nintendo gave those games codes that start with I.
     */
    private boolean infraredCartridge() {
        return gameCode.startsWith("I");
    }

    /** The part number moulded into the back of the game's cartridge: the plain DS card's, or the infrared one's. */
    String partNumber() {
        return infraredCartridge() ? "NTR-031. PAT. PEND." : "NTR-005 PAT. PEND.";
    }

    /**
     * The code printed on the back of the game's cartridge, as photographed on real ones: "CPUEN0J12" on a Platinum,
     * "IPKEN0J41" on a HeartGold, "IPGEN0J08" on a SoulSilver. What follows the game code is the factory's mark, which
     * is in no ROM and differs between copies: each game here carries the one from the owner's photo of it (a hack
     * its base game's). A game without a photo shows its game code alone.
     */
    String backStamp() {
        if (gameCode.length() != 4) {
            return "";
        }
        switch (gameCode.substring(0, 3)) {
            case "CPU": return gameCode + "N0J12";
            case "IPK": return gameCode + "N0J41";
            case "IPG": return gameCode + "N0J08";
            default: return gameCode;
        }
    }

    /** The start of the ROM header (the game code at 0x0C), or no bytes when unreadable. */
    private static byte[] readHeader(File file) {
        byte[] header = new byte[HEADER_GAME_CODE + 4];
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            if (in.length() < header.length) {
                return new byte[0];
            }
            in.readFully(header);
        } catch (IOException e) {
            return new byte[0];
        }
        return header;
    }

    private static String gameCode(byte[] header) {
        if (header.length < HEADER_GAME_CODE + 4) {
            return "";
        }
        for (int i = 0; i < 4; i++) {
            byte letter = header[HEADER_GAME_CODE + i];
            if (!(letter >= 'A' && letter <= 'Z') && !(letter >= '0' && letter <= '9')) {
                return "";
            }
        }
        return new String(header, HEADER_GAME_CODE, 4, StandardCharsets.US_ASCII);
    }

    private static String firstLine(File file) {
        byte[] bytes = new byte[256];
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            int read = in.read(bytes);
            if (read <= 0) {
                return "";
            }
            String text = new String(bytes, 0, read, StandardCharsets.UTF_8);
            int end = text.indexOf('\n');
            return (end >= 0 ? text.substring(0, end) : text).trim();
        } catch (IOException e) {
            return "";
        }
    }
}
