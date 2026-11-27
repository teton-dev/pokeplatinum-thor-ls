package org.pokeplatinum.port;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Typeface;
import android.graphics.drawable.BitmapDrawable;
import android.util.Log;
import android.util.TypedValue;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ImageView;
import android.widget.TextView;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;

/**
 * The game's own text font, read from the player's extracted ROM: Platinum's and HeartGold/SoulSilver's system font
 * (the first member of graphic/pl_font.narc, or of a/0/1/6). The font is game data, so the app carries none of it:
 * without an extracted game, or for text the font has no glyphs for, the labels fall back to a system font.
 *
 * <p>The format is the games' own (FontManager in pokeplatinum's src/font_manager.c, FontData in pokeheartgold's): a
 * header (its size, the width table's offset, the glyph count, the largest glyph, the glyph's size in 8x8 tiles), the
 * glyphs as 2-bit tiles (8 rows of two bytes, the second byte holding the row's left half), then a width per glyph.
 * Pixel values: 0 clear, 1 the letter, 2 its shadow, 3 the background. A character's glyph is its code minus one.
 */
final class GameFont {
    private static final String TAG = "GameFont";

    /** Where each engine keeps the font archive, relative to a game's folder. */
    private static final String[] ARCHIVES = {"graphic/pl_font.narc", "a/0/1/6"};
    private static final int MAX_ARCHIVE_BYTES = 4 << 20;
    private static final int HEADER_BYTES = 16;
    private static final int TILE_BYTES = 16;

    private final byte[] glyphs;
    private final byte[] widths;
    private final int glyphCount;
    private final int tilesWide;
    private final int tilesHigh;
    private final int lineHeight;

    private GameFont(byte[] glyphs, byte[] widths, int glyphCount, int tilesWide, int tilesHigh, int lineHeight) {
        this.glyphs = glyphs;
        this.widths = widths;
        this.glyphCount = glyphCount;
        this.tilesWide = tilesWide;
        this.tilesHigh = tilesHigh;
        this.lineHeight = lineHeight;
    }

    /** The font of the first of these game folders that has one, or null. */
    static GameFont load(File... gameFolders) {
        for (File folder : gameFolders) {
            if (folder == null) {
                continue;
            }
            for (String archive : ARCHIVES) {
                File file = new File(folder, archive);
                if (!file.isFile()) {
                    continue;
                }
                try {
                    GameFont font = parse(firstNarcMember(file));
                    if (font != null) {
                        return font;
                    }
                } catch (IOException | RuntimeException e) {
                    Log.w(TAG, "Could not read " + file + ": " + e);
                }
            }
        }
        return null;
    }

    /** The first file of a NARC archive (BTAF: the files' offsets; BTNF: names, skipped; GMIF: the files). */
    private static byte[] firstNarcMember(File file) throws IOException {
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            long length = in.length();
            if (length < 0x30 || length > MAX_ARCHIVE_BYTES) {
                throw new IOException("unexpected size " + length);
            }
            byte[] bytes = new byte[(int) length];
            in.readFully(bytes);
            ByteBuffer data = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN);
            if (data.getInt(0) != 0x4352414E /* "NARC" */ || data.getInt(16) != 0x46415442 /* "BTAF" */) {
                throw new IOException("not a NARC");
            }
            int fatSize = data.getInt(20);
            int fileCount = data.getInt(24);
            if (fileCount < 1 || fatSize < 12 + 8 || fatSize > length - 16 - 16) {
                throw new IOException("bad file table");
            }
            int start = data.getInt(28);
            int end = data.getInt(32);
            int names = 16 + fatSize;
            if (data.getInt(names) != 0x464E5442 /* "BTNF" */) {
                throw new IOException("no name table");
            }
            int namesSize = data.getInt(names + 4);
            if (namesSize < 8 || namesSize > length - names - 8) {
                throw new IOException("bad name table");
            }
            int images = names + namesSize;
            if (data.getInt(images) != 0x46494D47 /* "GMIF" */) {
                throw new IOException("no file images");
            }
            long base = images + 8L;
            if (start < 0 || end < start || base + end > length) {
                throw new IOException("bad first file");
            }
            byte[] member = new byte[end - start];
            System.arraycopy(bytes, (int) base + start, member, 0, member.length);
            return member;
        }
    }

    private static GameFont parse(byte[] file) {
        if (file.length < HEADER_BYTES) {
            return null;
        }
        ByteBuffer data = ByteBuffer.wrap(file).order(ByteOrder.LITTLE_ENDIAN);
        int headerSize = data.getInt(0);
        int widthTable = data.getInt(4);
        int count = data.getInt(8);
        int lineHeight = data.get(13) & 0xFF;
        int tilesWide = data.get(14) & 0xFF;
        int tilesHigh = data.get(15) & 0xFF;
        if (headerSize < HEADER_BYTES || count < 1 || count > 0x4000 || tilesWide < 1 || tilesWide > 2
                || tilesHigh < 1 || tilesHigh > 2 || lineHeight < 1 || lineHeight > tilesHigh * 8) {
            return null;
        }
        long glyphBytes = (long) count * TILE_BYTES * tilesWide * tilesHigh;
        if (headerSize + glyphBytes > file.length || widthTable < 0 || (long) widthTable + count > file.length) {
            return null;
        }
        byte[] glyphs = new byte[(int) glyphBytes];
        System.arraycopy(file, headerSize, glyphs, 0, glyphs.length);
        byte[] widths = new byte[count];
        System.arraycopy(file, widthTable, widths, 0, count);
        return new GameFont(glyphs, widths, count, tilesWide, tilesHigh, lineHeight);
    }

    /**
     * A character's code in the games' text encoding (both games' charmap.txt: digits from 0x0121, capitals from
     * 0x012B, small letters from 0x0145), or -1 for one this class doesn't map.
     */
    private static int charCode(char c) {
        if (c >= '0' && c <= '9') {
            return 0x0121 + (c - '0');
        }
        if (c >= 'A' && c <= 'Z') {
            return 0x012B + (c - 'A');
        }
        if (c >= 'a' && c <= 'z') {
            return 0x0145 + (c - 'a');
        }
        switch (c) {
            case 'é': return 0x0188; // é
            case '!': return 0x01AB;
            case '?': return 0x01AC;
            case ',': return 0x01AD;
            case '.': return 0x01AE;
            case '/': return 0x01B1;
            case '\'':
            case '\u2019': return 0x01B3; // ’
            case '(': return 0x01B9;
            case ')': return 0x01BA;
            case '+': return 0x01BD;
            case '-': return 0x01BE;
            case '&': return 0x01C2;
            case ':': return 0x01C4;
            case '%': return 0x01D2;
            case ' ': return 0x01DE;
            default: return -1;
        }
    }

    private int glyphIndex(char c) {
        int code = charCode(c);
        return code >= 1 && code <= glyphCount ? code - 1 : -1;
    }

    /** Whether every character of the text has a glyph. */
    boolean covers(String text) {
        for (int i = 0; i < text.length(); i++) {
            if (glyphIndex(text.charAt(i)) < 0) {
                return false;
            }
        }
        return !text.isEmpty();
    }

    private int pixel(int glyph, int x, int y) {
        int tile = (y / 8) * tilesWide + x / 8;
        // Each row is a 16-bit word whose high byte is the left four pixels
        int offset = (glyph * tilesWide * tilesHigh + tile) * TILE_BYTES + (y % 8) * 2 + (x % 8 < 4 ? 1 : 0);
        return (glyphs[offset] >> (6 - 2 * (x % 4))) & 3;
    }

    /** The text at the font's own size (a pixel per font pixel), in the given colour with the game's drop shadow. */
    Bitmap render(String text, int color, int shadowColor) {
        int width = 0;
        for (int i = 0; i < text.length(); i++) {
            int glyph = glyphIndex(text.charAt(i));
            width += glyph < 0 ? 0 : Math.min(widths[glyph] & 0xFF, tilesWide * 8);
        }
        Bitmap bitmap = Bitmap.createBitmap(Math.max(width, 1), lineHeight, Bitmap.Config.ARGB_8888);
        int penX = 0;
        for (int i = 0; i < text.length(); i++) {
            int glyph = glyphIndex(text.charAt(i));
            if (glyph < 0) {
                continue;
            }
            int glyphWidth = Math.min(widths[glyph] & 0xFF, tilesWide * 8);
            for (int y = 0; y < lineHeight; y++) {
                for (int x = 0; x < glyphWidth; x++) {
                    int value = pixel(glyph, x, y);
                    if (value == 1) {
                        bitmap.setPixel(penX + x, y, color);
                    } else if (value == 2) {
                        bitmap.setPixel(penX + x, y, shadowColor);
                    }
                }
            }
            penX += glyphWidth;
        }
        return bitmap;
    }

    /**
     * A line of text about heightDp tall: in the game's font, enlarged by a whole factor with hard pixel edges, when
     * there is a font and it covers the text; else in a system font.
     */
    static View label(Context context, GameFont font, String text, int heightDp, int color) {
        float density = context.getResources().getDisplayMetrics().density;
        if (font != null && font.covers(text)) {
            int scale = Math.max(1, Math.round(heightDp * density / font.lineHeight));
            Bitmap bitmap = font.render(text, color, 0xB0000000);
            BitmapDrawable drawable = new BitmapDrawable(context.getResources(), bitmap);
            drawable.setFilterBitmap(false);
            drawable.setAntiAlias(false);
            ImageView view = new ImageView(context);
            view.setImageDrawable(drawable);
            view.setScaleType(ImageView.ScaleType.FIT_XY);
            view.setLayoutParams(new ViewGroup.LayoutParams(bitmap.getWidth() * scale, bitmap.getHeight() * scale));
            view.setContentDescription(text);
            return view;
        }
        TextView view = new TextView(context);
        view.setText(text);
        view.setTextColor(color);
        view.setTextSize(TypedValue.COMPLEX_UNIT_DIP, heightDp * 0.8f);
        view.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
        view.setSingleLine(true);
        view.setIncludeFontPadding(false);
        view.setLayoutParams(new ViewGroup.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
            ViewGroup.LayoutParams.WRAP_CONTENT));
        return view;
    }
}
