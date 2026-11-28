package org.pokeplatinum.port;

import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.EnumMap;
import java.util.List;
import java.util.Map;

/**
 * SinjohDS's first-time setup (and the picker's "Setup" after that): the player's ROMs folder, the ROMs found in it,
 * and which to add. At least Platinum or HeartGold/SoulSilver; Black 2/White 2 (Gen 5 battles) and a Japanese
 * HeartGold/SoulSilver (Japanese Game Corner) are optional. The chosen ROMs are copied where each engine picks them
 * up at its next start (PlatinumActivity.requestRomImport; Gen5Rom_ImportPending and SlotsRom_ImportPending).
 */
final class SetupPage implements PickerPage {
    private static final String TAG = "SinjohDS";
    private static final String PREF_ROM = "rom.";

    /**
     * A ROM the setup knows how to use. The clean dumps' digests are the ones the games check against: Platinum's
     * src/port/rom_patches.c, HGSS's lib/port/rom_hacks.c (SIM_Prj_KnownRom), src/port/gen5_rom.cpp (sKnownRoms).
     */
    enum Kind {
        PLATINUM("Pokemon Platinum (USA)", "", new String[] {"CPUE"}, "MD5",
            "49b5ae12ea219950a9010e21215b109b", "ab828b0d13f09469a71460a34d0de51b",
            "01073f4889bf50f24ca966c4f1e07fd0"),
        HEARTGOLD("Pokemon HeartGold (USA)", "", new String[] {"IPKE"}, "MD5",
            "258cea3a62ac0d6eb04b5a0fd764d788", "ae2a483d0a5e8130d39f44f41a86df57"),
        SOULSILVER("Pokemon SoulSilver (USA)", "", new String[] {"IPGE"}, "MD5",
            "8a6c8888bed9e1dce952f840351b73f2", "981691920015f00bfde4894a7d737470",
            "545aa550bafeebdd71ee0256d4c122a0"),
        BW2("Black 2 or White 2 (USA)", "Optional. Required for Gen 5 battles.", new String[] {"IREO", "IRDO"}, "SHA-1",
            "e51e6dfb8678a3d19dcd2a10691b96a569ca0abb", "b5d7490be7b415b8f1e672a53e978a9cc667e56a"),
        JAPANESE("HeartGold or SoulSilver (Japan)", "Optional. For the Japanese Game Corner.",
            new String[] {"IPKJ", "IPGJ"}, null);

        final String title;
        final String note;
        final List<String> codes;
        /** The clean dumps' digests (digest null: any dump with the code will do). */
        final String digest;
        final List<String> clean;

        Kind(String title, String note, String[] codes, String digest, String... clean) {
            this.title = title;
            this.note = note;
            this.codes = Arrays.asList(codes);
            this.digest = digest;
            this.clean = Arrays.asList(clean);
        }
    }

    /** A ROM picked for a kind: from the folder or by hand. */
    private static final class Picked {
        final Uri uri;
        final String name;
        /** A dump the games know; false: used if chosen by hand, but it may not work. */
        final boolean clean;

        Picked(Uri uri, String name, boolean clean) {
            this.uri = uri;
            this.name = name;
            this.clean = clean;
        }
    }

    private final LauncherActivity launcher;
    private final boolean first;
    private final Map<Kind, Picked> picked = new EnumMap<>(Kind.class);
    /** What the page is busy with (scanning, copying), or null. */
    private String busy;
    private String message = "";

    SetupPage(LauncherActivity launcher, boolean first) {
        this.launcher = launcher;
        this.first = first;
        scan();
    }

    @Override
    public void fill(PickerPage.Lines list) {
        list.heading(first ? "Welcome to SinjohDS" : "Setup");
        if (busy != null) {
            list.text(busy);
            return;
        }
        list.text("Add your own game ROMs: at least Platinum, HeartGold or SoulSilver.");
        boolean both = picked.containsKey(Kind.HEARTGOLD) && picked.containsKey(Kind.SOULSILVER);
        boolean second = added(Kind.HEARTGOLD) && picked.containsKey(Kind.SOULSILVER) && !added(Kind.SOULSILVER)
            || added(Kind.SOULSILVER) && picked.containsKey(Kind.HEARTGOLD) && !added(Kind.HEARTGOLD);
        if (both || second) {
            list.text("HeartGold and SoulSilver: one is set up here; add the other with + Add a game.");
        }
        String folder = RomFolder.displayName(launcher);
        list.button(folder.isEmpty() ? "Choose your ROMs folder" : "ROMs folder: " + folder, 0, true,
            launcher::pickRomFolder);
        for (Kind kind : Kind.values()) {
            Picked rom = picked.get(kind);
            String state = added(kind) ? "Added" : rom == null ? "Choose file"
                : rom.name + (rom.clean ? "" : " (unrecognised dump)");
            list.button(kind.title + "\n" + (kind.note.isEmpty() ? "" : kind.note + "\n") + state,
                rom != null || added(kind) ? 0xFF2F4A3A : 0, !added(kind), () -> launcher.pickRomFile(kind));
        }
        if (!message.isEmpty()) {
            list.text(message);
        }
        list.toggle("Check GitHub for updates", launcher.updateChecks(), launcher::flipUpdateChecks);
        if (!first) {
            list.button("Check for updates now", 0, true, launcher::checkForUpdatesNow);
        }
        boolean ready = false;
        for (Kind kind : new Kind[] {Kind.PLATINUM, Kind.HEARTGOLD, Kind.SOULSILVER}) {
            ready |= added(kind) || picked.containsKey(kind);
        }
        list.button(ready ? "Done" : "Add Platinum, HeartGold or SoulSilver to continue", 0xFF2E7D32, ready,
            this::finish);
    }

    @Override
    public boolean back() {
        if (busy != null) {
            return false;
        }
        if (first) {
            launcher.finish();
            return false;
        }
        return true;
    }

    /** Whether the ROM is already in the app (or waiting for its engine's next start). */
    private boolean added(Kind kind) {
        File platinum = launcher.engineFolder(PlatinumActivity.class);
        File heartGold = launcher.engineFolder(HeartGoldActivity.class);
        File shared = PlatinumActivity.sharedDirectory(launcher);
        switch (kind) {
            case PLATINUM:
                return GameCart.in(platinum) != null || new File(platinum, PlatinumActivity.SETUP_ROM).isFile();
            case HEARTGOLD:
            case SOULSILVER:
                String code = kind.codes.get(0).substring(0, 3);
                for (GameCart cart : GameCart.list(heartGold)) {
                    if (cart.gameCode.startsWith(code)) {
                        return true;
                    }
                }
                return code.equals(RomFolder.gameCode(new File(heartGold, PlatinumActivity.SETUP_ROM)));
            case BW2:
                return new File(shared, "gen5/rom.txt").isFile() || new File(shared, "setup-bw2.nds").isFile()
                    || new File(platinum, "gen5/rom.txt").isFile() || new File(heartGold, "gen5/rom.txt").isFile();
            default:
                return new File(heartGold, "slots-jp/rom.txt").isFile()
                    || new File(heartGold, "setup-jp.nds").isFile();
        }
    }

    /** Where the engine looks for the ROM at its next start. */
    private File destination(Kind kind) {
        switch (kind) {
            case PLATINUM:
                return new File(launcher.engineFolder(PlatinumActivity.class), PlatinumActivity.SETUP_ROM);
            case HEARTGOLD:
            case SOULSILVER:
                return new File(launcher.engineFolder(HeartGoldActivity.class), PlatinumActivity.SETUP_ROM);
            case BW2:
                return new File(PlatinumActivity.sharedDirectory(launcher), "setup-bw2.nds");
            default:
                return new File(launcher.engineFolder(HeartGoldActivity.class), "setup-jp.nds");
        }
    }

    /** Looks through the ROMs folder for each kind still missing; a clean dump wins over any other of its code. */
    void scan() {
        if (RomFolder.get(launcher) == null) {
            return;
        }
        busy = "Looking through your ROMs folder...";
        Context context = launcher.getApplicationContext();
        new Thread(() -> {
            Map<Kind, Picked> found = new EnumMap<>(Kind.class);
            List<RomFolder.Rom> roms = new ArrayList<>(RomFolder.scan(context));
            for (Kind kind : Kind.values()) {
                for (RomFolder.Rom rom : roms) {
                    if (!kind.codes.contains(rom.gameCode)) {
                        continue;
                    }
                    // A hack has the same code as its game: only the digest tells them apart
                    if (kind.digest == null || kind.clean.contains(digest(context, rom.uri, kind.digest))) {
                        found.put(kind, new Picked(rom.uri, rom.name, true));
                        break;
                    }
                }
            }
            launcher.runOnUiThread(() -> {
                busy = null;
                for (Map.Entry<Kind, Picked> entry : found.entrySet()) {
                    picked.put(entry.getKey(), entry.getValue());
                    remember(entry.getKey(), entry.getValue().uri);
                }
                message = roms.isEmpty() ? "No .nds files in that folder." : "";
                launcher.refresh();
            });
        }, "SetupScan").start();
    }

    /** A file chosen by hand for a kind: its code must fit; an unknown dump is allowed, and said. */
    void chosen(Kind kind, Uri uri, String name) {
        busy = "Checking " + name + "...";
        launcher.refresh();
        Context context = launcher.getApplicationContext();
        new Thread(() -> {
            boolean fits = kind.codes.contains(RomFolder.gameCode(context, uri));
            boolean clean = fits && (kind.digest == null || kind.clean.contains(digest(context, uri, kind.digest)));
            launcher.runOnUiThread(() -> {
                busy = null;
                if (!fits) {
                    message = name + " isn't " + kind.title + ".";
                } else if (!clean && kind == Kind.BW2) {
                    message = name + " isn't a clean USA dump, which Gen 5 battles need.";
                } else {
                    message = "";
                    picked.put(kind, new Picked(uri, name, clean));
                    remember(kind, uri);
                }
                launcher.refresh();
            });
        }, "SetupCheck").start();
    }

    private static String digest(Context context, Uri uri, String algorithm) {
        try (InputStream in = context.getContentResolver().openInputStream(uri)) {
            if (in == null) {
                return "";
            }
            MessageDigest digest = MessageDigest.getInstance(algorithm);
            byte[] buffer = new byte[1 << 20];
            for (int count; (count = in.read(buffer)) > 0; ) {
                digest.update(buffer, 0, count);
            }
            StringBuilder text = new StringBuilder();
            for (byte b : digest.digest()) {
                text.append(String.format("%02x", b));
            }
            return text.toString();
        } catch (IOException | NoSuchAlgorithmException | RuntimeException e) {
            Log.w(TAG, "Could not read " + uri + ": " + e);
            return "";
        }
    }

    /** The base ROM of each kind, for adding a ROM hack to it later. */
    private void remember(Kind kind, Uri uri) {
        SharedPreferences preferences = launcher.preferences();
        preferences.edit().putString(PREF_ROM + kind.name(), uri.toString()).apply();
    }

    /** The ROM the setup last used for a kind, or null. */
    static Uri remembered(SharedPreferences preferences, Kind kind) {
        String uri = preferences.getString(PREF_ROM + kind.name(), null);
        return uri == null ? null : Uri.parse(uri);
    }

    private void finish() {
        Map<Kind, Picked> copies = new EnumMap<>(Kind.class);
        File heartGold = launcher.engineFolder(HeartGoldActivity.class);
        for (Map.Entry<Kind, Picked> entry : picked.entrySet()) {
            Kind kind = entry.getKey();
            boolean secondHgss = (kind == Kind.HEARTGOLD || kind == Kind.SOULSILVER)
                && (GameCart.in(heartGold) != null || new File(heartGold, PlatinumActivity.SETUP_ROM).isFile()
                    || (kind == Kind.SOULSILVER && picked.containsKey(Kind.HEARTGOLD)));
            if (!added(kind) && !secondHgss) {
                copies.put(kind, entry.getValue());
            }
        }
        busy = "Copying your ROMs...";
        launcher.refresh();
        Context context = launcher.getApplicationContext();
        Map<Kind, File> destinations = new EnumMap<>(Kind.class);
        for (Kind kind : copies.keySet()) {
            destinations.put(kind, destination(kind));
        }
        new Thread(() -> {
            String failed = "";
            for (Map.Entry<Kind, Picked> entry : copies.entrySet()) {
                try {
                    copy(context, entry.getValue().uri, destinations.get(entry.getKey()));
                } catch (IOException | RuntimeException e) {
                    Log.e(TAG, "Setup could not copy " + entry.getValue().name, e);
                    failed = "Couldn't copy " + entry.getValue().name + " (is there enough free space?).";
                }
            }
            String problem = failed;
            launcher.runOnUiThread(() -> {
                busy = null;
                message = problem;
                if (problem.isEmpty()) {
                    launcher.setupDone();
                } else {
                    launcher.refresh();
                }
            });
        }, "SetupCopy").start();
    }

    /** A document's copy at target, complete or not there at all. */
    static void copy(Context context, Uri source, File target) throws IOException {
        File folder = target.getParentFile();
        if (folder != null && !folder.isDirectory() && !folder.mkdirs()) {
            throw new IOException("Could not make " + folder);
        }
        File part = new File(target.getPath() + ".part");
        try (InputStream in = context.getContentResolver().openInputStream(source);
             OutputStream out = new FileOutputStream(part)) {
            if (in == null) {
                throw new IOException("Could not open " + source);
            }
            byte[] buffer = new byte[1 << 20];
            for (int count; (count = in.read(buffer)) > 0; ) {
                out.write(buffer, 0, count);
            }
        } catch (IOException | RuntimeException e) {
            //noinspection ResultOfMethodCallIgnored
            part.delete();
            throw e;
        }
        if (!part.renameTo(target)) {
            throw new IOException("Could not move " + part);
        }
    }

    /** The flags the folder picker's grant is kept with: read, and write for patched copies. */
    static final int FOLDER_GRANT = Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION;
}
