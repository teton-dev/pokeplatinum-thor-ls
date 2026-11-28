package org.pokeplatinum.port;

import android.content.Context;
import android.content.UriPermission;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.util.Log;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.List;

/**
 * The player's ROMs folder, as SinjohDS's setup screen was given it (Android's folder picker, with a grant that
 * lasts): the ROMs in it are what the setup offers, and a ROM hack's patched copy is saved back there. Which folder
 * it is lives in a file of the app's, so that the engines' processes read it too.
 */
public final class RomFolder {
    private static final String TAG = "RomFolder";
    private static final String NOTE = "roms-folder.txt";
    /** Subfolders looked into below the chosen folder. */
    private static final int DEPTH = 1;
    private static final int MAX_FILES = 400;

    /** A .nds file in the folder: its document, name and the game code in its header ("" when unreadable). */
    public static final class Rom {
        public final Uri uri;
        public final String name;
        public final String gameCode;

        Rom(Uri uri, String name, String gameCode) {
            this.uri = uri;
            this.name = name;
            this.gameCode = gameCode;
        }
    }

    private RomFolder() {
    }

    private static File note(Context context) {
        File files = context.getExternalFilesDir(null);
        return new File(files != null ? files : context.getFilesDir(), NOTE);
    }

    /** The folder, while the app still holds the right to read and write it; else null. */
    public static Uri get(Context context) {
        try {
            Uri tree = Uri.parse(new String(Files.readAllBytes(note(context).toPath()), StandardCharsets.UTF_8).trim());
            for (UriPermission held : context.getContentResolver().getPersistedUriPermissions()) {
                if (held.getUri().equals(tree) && held.isReadPermission()) {
                    return tree;
                }
            }
        } catch (IOException | RuntimeException e) {
            // Never chosen
        }
        return null;
    }

    /** Remembers a tree whose grant the caller has made persistent (takePersistableUriPermission). */
    public static void set(Context context, Uri tree) {
        try {
            Files.write(note(context).toPath(), tree.toString().getBytes(StandardCharsets.UTF_8));
        } catch (IOException e) {
            Log.e(TAG, "Could not remember the ROMs folder", e);
        }
    }

    /** The folder's own name, for a line on screen ("" without a folder). */
    public static String displayName(Context context) {
        Uri tree = get(context);
        if (tree == null) {
            return "";
        }
        String id = DocumentsContract.getTreeDocumentId(tree);
        String path = id.substring(id.indexOf(':') + 1);
        return path.isEmpty() ? id : path;
    }

    /** Every .nds in the folder and its direct subfolders. Reads each header: not for the UI thread. */
    public static List<Rom> scan(Context context) {
        List<Rom> roms = new ArrayList<>();
        Uri tree = get(context);
        if (tree != null) {
            try {
                list(context, tree, DocumentsContract.getTreeDocumentId(tree), 0, roms);
            } catch (RuntimeException e) {
                Log.w(TAG, "Could not list the ROMs folder", e);
            }
        }
        return roms;
    }

    private static void list(Context context, Uri tree, String folder, int depth, List<Rom> roms) {
        String[] columns = {
            DocumentsContract.Document.COLUMN_DOCUMENT_ID,
            DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_MIME_TYPE,
        };
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, folder);
        try (Cursor cursor = context.getContentResolver().query(children, columns, null, null, null)) {
            while (cursor != null && cursor.moveToNext() && roms.size() < MAX_FILES) {
                String id = cursor.getString(0);
                String name = cursor.getString(1);
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(cursor.getString(2))) {
                    if (depth < DEPTH) {
                        list(context, tree, id, depth + 1, roms);
                    }
                } else if (name != null && name.toLowerCase().endsWith(".nds")) {
                    Uri uri = DocumentsContract.buildDocumentUriUsingTree(tree, id);
                    roms.add(new Rom(uri, name, gameCode(context, uri)));
                }
            }
        }
    }

    /** The game code of a ROM file of the app's, or "". */
    static String gameCode(File rom) {
        byte[] header = new byte[16];
        try (InputStream in = new FileInputStream(rom)) {
            return in.read(header) == header.length ? new String(header, 12, 4, StandardCharsets.US_ASCII) : "";
        } catch (IOException e) {
            return "";
        }
    }

    /** The four letters at 0x0C of a ROM's header, or "". */
    public static String gameCode(Context context, Uri document) {
        byte[] header = new byte[16];
        try (InputStream in = context.getContentResolver().openInputStream(document)) {
            int read = 0;
            while (in != null && read < header.length) {
                int count = in.read(header, read, header.length - read);
                if (count <= 0) {
                    break;
                }
                read += count;
            }
            return read == header.length ? new String(header, 12, 4, StandardCharsets.US_ASCII) : "";
        } catch (IOException | RuntimeException e) {
            return "";
        }
    }

    /**
     * Writes a copy of source into the folder as name. The storage provider gives a file whose name is taken another
     * one, so nothing there is overwritten. A half-written copy is removed.
     */
    public static boolean saveCopy(Context context, File source, String name) {
        Uri tree = get(context);
        if (tree == null) {
            return false;
        }
        String safe = name.replaceAll("[\\\\/:*?\"<>|\\p{Cntrl}]", "_").trim();
        if (safe.isEmpty() || safe.startsWith(".")) {
            safe = "_" + safe;
        }
        Uri copy = null;
        try {
            Uri folder = DocumentsContract.buildDocumentUriUsingTree(tree, DocumentsContract.getTreeDocumentId(tree));
            copy = DocumentsContract.createDocument(context.getContentResolver(), folder, "application/octet-stream",
                safe);
            if (copy == null) {
                return false;
            }
            try (InputStream in = new FileInputStream(source);
                 OutputStream out = context.getContentResolver().openOutputStream(copy, "wt")) {
                if (out == null) {
                    throw new IOException("Could not write " + safe);
                }
                byte[] buffer = new byte[1 << 20];
                for (int count; (count = in.read(buffer)) > 0; ) {
                    out.write(buffer, 0, count);
                }
            }
            return true;
        } catch (IOException | RuntimeException e) {
            Log.e(TAG, "Could not save " + safe + " to the ROMs folder", e);
            if (copy != null) {
                try {
                    DocumentsContract.deleteDocument(context.getContentResolver(), copy);
                } catch (IOException | RuntimeException ignored) {
                    // Left half written: the log says so above
                }
            }
            return false;
        }
    }
}
