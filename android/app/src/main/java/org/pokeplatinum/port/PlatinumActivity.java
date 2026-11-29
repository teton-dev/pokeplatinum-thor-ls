package org.pokeplatinum.port;

import android.Manifest;
import android.app.ActivityOptions;
import android.content.ActivityNotFoundException;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.res.Configuration;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.net.Uri;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.Settings;
import android.os.Bundle;
import android.util.Log;
import android.view.Display;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.List;

/**
 * SDL activity hosting the game (libmain.so). Adds what the native side can't do alone:
 * the lower-screen Presentation on dual-screen devices, and importing the player's ROM
 * through the system file picker.
 *
 * The same file in Eterna (Platinum) and Goldenrod (HGSS). What differs per engine comes from the activity's
 * {@code <meta-data>} in the manifest (see {@link #engineValue}), so SinjohDS can declare one activity per engine,
 * each in its own process, with this class (or an empty subclass) behind both.
 */
public class PlatinumActivity extends SDLActivity {
    private static final String TAG = "PlatinumActivity";
    private static final int REQUEST_ROM = 0x504C; // "PL"
    private static final int REQUEST_OPEN_DOCUMENT = 0x504D;
    private static final int REQUEST_CREATE_DOCUMENT = 0x504E;
    private static final int REQUEST_OPEN_FOLDER = 0x504F;
    private static final int REQUEST_IMPORT_FOLDER = 0x5050;
    private static final int REQUEST_FOLDER_PATH = 0x5051;
    private static final int REQUEST_STORAGE = 0x5052;

    /** File waiting to be written to the document the player is choosing (export). */
    private String pendingExportSource;

    private SecondaryScreen secondaryScreen;

    /** The settings in Android's own views (libntr's pages, see NativeSettings). */
    private NativeSettings nativeSettings;
    /** The cart over the game's picture while the game picker is on the lower screen, else null. */
    private CartStage cartStage;

    // Per-engine values, from the activity's <meta-data> (defaults: the one-game apps as they were)
    /** The game's native library, without "lib" and ".so". */
    private static final String META_LIBRARY = "org.pokeplatinum.port.engine.library";
    /**
     * This engine's folder inside the app's files directory (SinjohDS: "platinum", "heartgold"). Unset in the one-game
     * apps, whose files stay directly in the files directory.
     */
    private static final String META_DATA_FOLDER = "org.pokeplatinum.port.engine.dataFolder";
    /** Name of the Wi-Fi multicast lock held while Link play looks for devices. */
    private static final String META_LINK_LOCK = "org.pokeplatinum.port.engine.linkLock";
    /** Beside the engines' folders: files both engines use (the Black 2/White 2 import). */
    private static final String SHARED_FOLDER = "shared";

    private Bundle engineMetaData;

    /** A per-engine value from this activity's manifest entry, or fallback when it has none. */
    private String engineValue(String key, String fallback) {
        if (engineMetaData == null) {
            try {
                ActivityInfo info = getPackageManager().getActivityInfo(getComponentName(), PackageManager.GET_META_DATA);
                engineMetaData = info.metaData != null ? info.metaData : new Bundle();
            } catch (PackageManager.NameNotFoundException e) {
                engineMetaData = new Bundle();
            }
        }
        String value = engineMetaData.getString(key);
        return value != null && !value.isEmpty() ? value : fallback;
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", engineValue(META_LIBRARY, "main") };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        moveToMainDisplay();
        keepImmersive();
        preferSixtyHertz();
        installBundledFiles();
        secondaryScreen = new SecondaryScreen(this);
        nativeSettings = new NativeSettings(this);
        addContentView(nativeSettings, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
            ViewGroup.LayoutParams.MATCH_PARENT));
    }

    // --- the settings in Android's own views (libntr's sim_settings.cpp calls these) ----------------

    /** Called from native code: whether the settings open in Android's views (Settings > Advanced > Android menus). */
    public boolean nativeSettingsEnabled() {
        return getPreferences(MODE_PRIVATE).getBoolean("nativeSettings", true);
    }

    /** Called from native code (Settings > Advanced > Android menus). */
    public void setNativeSettingsEnabled(boolean on) {
        getPreferences(MODE_PRIVATE).edit().putBoolean("nativeSettings", on).apply();
    }

    /** Called from native code (render thread): what the settings show now, as JSON. */
    public void nativeSettingsState(String json) {
        if (nativeSettings != null) {
            nativeSettings.postState(json);
        }
    }

    /** Called from native code (render thread): the settings closed. */
    public void nativeSettingsClosed() {
        if (nativeSettings != null) {
            nativeSettings.close();
        }
    }

    /**
     * The settings go over the bottom screen when the device has two (the top one keeps showing the game, so colour
     * changes are seen as they are made), and over the game otherwise.
     */
    private void placeSettings(boolean show) {
        if (nativeSettings == null) {
            return;
        }
        if (show && secondaryScreen != null && secondaryScreen.hostOverlay(nativeSettings)) {
            return;
        }
        // Over the game: the top screen is the settings' own now, not the picker's cart's
        hidePickerCart();
        ViewGroup content = findViewById(android.R.id.content);
        if (nativeSettings.getParent() != content) {
            if (nativeSettings.getParent() instanceof ViewGroup) {
                ((ViewGroup) nativeSettings.getParent()).removeView(nativeSettings);
            }
            addContentView(nativeSettings, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
            if (!show) {
                // Closing moved it out of the bottom screen's window mid-fade: the fade's end never hid it, and the
                // old page stayed over the game on the top screen with nothing listening to it
                nativeSettings.animate().cancel();
                nativeSettings.setVisibility(View.GONE);
                nativeSettings.setAlpha(1f);
            }
        }
    }

    /**
     * The game picker (NativeSettings) points at one of its games: with the picker on the lower screen, the top
     * screen shows the games' carts, that one in the middle (CartStage). Nothing
     * when the picker is over the game itself, or in an app built without the cart model.
     */
    void showPickerCarts(List<GameCart> carts, int chosen) {
        if (nativeSettings == null || nativeSettings.getRootView() == getWindow().getDecorView()) {
            return;
        }
        if (cartStage != null) {
            cartStage.setCarts(carts, chosen);
            return;
        }
        cartStage = CartStage.create(this, NativeSettings.BACKDROP);
        if (cartStage == null) {
            return;
        }
        // Above the game's own surface, under this window's views
        cartStage.setZOrderMediaOverlay(true);
        addContentView(cartStage, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
            ViewGroup.LayoutParams.MATCH_PARENT));
        cartStage.setCarts(carts, chosen);
    }

    /** The picker is gone: the cart's view goes with it (and its drawing: nothing of it runs during the game). */
    void hidePickerCart() {
        if (cartStage != null) {
            if (cartStage.getParent() instanceof ViewGroup) {
                ((ViewGroup) cartStage.getParent()).removeView(cartStage);
            }
            cartStage = null;
        }
    }

    /**
     * Asks the app's game picker to show itself even when it is set to start the last game right away: the settings'
     * "Cartridges" (see openCartridges).
     */
    static final String EXTRA_CARTRIDGES = "org.pokeplatinum.port.cartridges";

    /** The app's own launch entry when it is a game picker (SinjohDS's) and not this game itself, else null. */
    private Intent cartridgesIntent() {
        Intent launch = getPackageManager().getLaunchIntentForPackage(getPackageName());
        if (launch == null || launch.getComponent() == null
                || launch.getComponent().getClassName().equals(getClass().getName())) {
            return null;
        }
        return launch;
    }

    /** Whether the settings offer "Cartridges": the app has a game picker to go back to. */
    boolean hasCartridges() {
        return cartridgesIntent() != null;
    }

    /**
     * The settings' "Cartridges": back to the app's game picker, on the main display. The game stays as it is behind
     * it (paused, like behind any other app): choosing it again there brings it back where it was left, and choosing
     * another game ends it (LauncherActivity.start).
     */
    void openCartridges() {
        Intent launch = cartridgesIntent();
        if (launch == null) {
            return;
        }
        launch.putExtra(EXTRA_CARTRIDGES, true);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        Bundle options = Build.VERSION.SDK_INT >= Build.VERSION_CODES.R
            ? ActivityOptions.makeBasic().setLaunchDisplayId(Display.DEFAULT_DISPLAY).toBundle()
            : null;
        try {
            startActivity(launch, options);
        } catch (ActivityNotFoundException | SecurityException e) {
            Log.e(TAG, "Could not open the game picker", e);
        }
    }

    /** The bottom screen's display went away with the settings on it: back over the game. */
    void settingsOrphaned() {
        if (nativeSettings != null && nativeSettings.getParent() == null) {
            placeSettings(nativeSettings.isOpen());
        }
    }

    /** A new bottom screen is up (after a pause, say): open settings go back onto it. */
    void settingsRehome() {
        if (nativeSettings != null && nativeSettings.isOpen()) {
            placeSettings(true);
        }
    }

    /** The settings' views are up: the game stays full screen behind them. */
    void nativeSettingsShown() {
        placeSettings(true);
        keepImmersive();
        // The focus moving into the settings brings the navigation bar in: hidden again once it has
        getWindow().getDecorView().postDelayed(this::keepImmersive, 250);
    }

    /** The settings' views are gone: the game's view takes the keys again, without a focus outline. */
    void nativeSettingsHidden() {
        placeSettings(false);
        keepImmersive();
        if (mSurface != null) {
            mSurface.setDefaultFocusHighlightEnabled(false);
            mSurface.requestFocus();
        }
    }

    /**
     * The whole top screen for the game (SecondaryScreen.fillDisplay), again whenever the bars may be back: SDL's own
     * immersive mode still left the system bars' space out (1920x970 of the Thor's 1920x1080), and focus moving between
     * the settings' views and the game's brought the bars back, which then took a strip off the bottom of the game.
     */
    private void keepImmersive() {
        SecondaryScreen.fillDisplay(getWindow());
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            keepImmersive();
        }
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (nativeSettings != null && nativeSettings.isOpen() && nativeSettings.handleKey(event)) {
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (nativeSettings != null && nativeSettings.isOpen() && nativeSettings.handleMotion(event)) {
            return true;
        }
        return super.dispatchGenericMotionEvent(event);
    }

    /**
     * Launched on a second panel (the Thor's lower screen has a launcher of its own), the game would draw both DS
     * screens there: the lower screen goes on a display other than the game's own and the main one, and there is
     * none left. Asking for this activity on the main display moves its task there (singleInstance: the running
     * one is reused, not restarted), and the lower screen then goes on the panel it was launched from.
     */
    private void moveToMainDisplay() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R || getDisplay() == null
                || getDisplay().getDisplayId() == Display.DEFAULT_DISPLAY) {
            return;
        }
        android.hardware.display.DisplayManager displays =
            (android.hardware.display.DisplayManager) getSystemService(DISPLAY_SERVICE);
        Display main = displays.getDisplay(Display.DEFAULT_DISPLAY);
        if (main == null || !main.isValid() || main.getState() == Display.STATE_OFF) {
            return;
        }
        SecondaryScreen.log("Launched on display " + getDisplay().getDisplayId() + ": moving to the main display");
        Intent intent = new Intent(this, getClass()).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            startActivity(intent, ActivityOptions.makeBasic().setLaunchDisplayId(Display.DEFAULT_DISPLAY).toBundle());
        } catch (SecurityException | ActivityNotFoundException e) {
            SecondaryScreen.log("Could not move to the main display: " + e);
        }
    }

    /**
     * The game paces itself to 60 fps. On 90/120 Hz panels (the Thor's top screen) ask for
     * the 60 Hz mode at the current resolution so every frame lands on a vsync.
     */
    private void preferSixtyHertz() {
        //noinspection deprecation
        Display display = getWindowManager().getDefaultDisplay();
        Display.Mode current = display.getMode();
        for (Display.Mode mode : display.getSupportedModes()) {
            if (Math.abs(mode.getRefreshRate() - 60f) < 1f
                    && mode.getPhysicalWidth() == current.getPhysicalWidth()
                    && mode.getPhysicalHeight() == current.getPhysicalHeight()) {
                Window window = getWindow();
                WindowManager.LayoutParams params = window.getAttributes();
                params.preferredDisplayModeId = mode.getModeId();
                window.setAttributes(params);
                return;
            }
        }
    }

    private int displayIdForLog() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && getDisplay() != null) {
            return getDisplay().getDisplayId();
        }
        return -1;
    }

    @Override
    protected void onResume() {
        super.onResume();
        SecondaryScreen.log("resumed on display " + displayIdForLog());
        if (secondaryScreen != null) {
            secondaryScreen.show();
            // Again once the window has settled: after moveToMainDisplay it can resume while still counted on the
            // display it was launched on
            // (and later again: launched from Cocoon on the Duo's lower panel, the game sometimes stayed on the top
            // screen alone until it was closed)
            for (int delayMs : new int[] {500, 1500, 3000}) {
                getWindow().getDecorView().postDelayed(() -> {
                    if (secondaryScreen != null) {
                        secondaryScreen.refresh();
                    }
                }, delayMs);
            }
        }
    }

    @Override
    public void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        SecondaryScreen.log("configuration changed, on display " + displayIdForLog());
        // A move to another display (moveToMainDisplay) comes as a configuration change: the lower screen follows
        if (secondaryScreen != null) {
            secondaryScreen.refresh();
        }
    }

    @Override
    protected void onPause() {
        if (secondaryScreen != null) {
            secondaryScreen.hide();
        }
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        if (secondaryScreen != null) {
            secondaryScreen.release();
            secondaryScreen = null;
        }
        super.onDestroy();
    }

    /** The app's own files directory: Android/data/<package>/files (internal storage if that's unavailable). */
    private static File appFilesDirectory(Context context) {
        File dir = context.getExternalFilesDir(null);
        return dir != null ? dir : context.getFilesDir();
    }

    private File appFilesDirectory() {
        return appFilesDirectory(this);
    }

    /**
     * An engine's data directory (dataDirectory) as seen from outside its activity: SinjohDS's picker reads the games'
     * icons and font from it. Only named here, never made.
     */
    static File engineDataDirectory(Context context, Class<? extends PlatinumActivity> engine) {
        String folder = null;
        try {
            ActivityInfo info = context.getPackageManager().getActivityInfo(new ComponentName(context, engine),
                PackageManager.GET_META_DATA);
            folder = info.metaData != null ? info.metaData.getString(META_DATA_FOLDER) : null;
        } catch (PackageManager.NameNotFoundException ignored) {
            // Not an activity of this app: the files directory itself
        }
        File files = appFilesDirectory(context);
        return folder == null || folder.isEmpty() ? files : new File(files, folder);
    }

    /** A folder in the app's files directory, made if missing. */
    private File appFolder(String name) {
        File dir = new File(appFilesDirectory(), name);
        if (!dir.isDirectory() && !dir.mkdirs()) {
            Log.w(TAG, "Could not make " + dir);
        }
        return dir;
    }

    /**
     * Where libntr keeps the extracted ROM, saves and config files (its working directory): the files directory, or
     * this engine's folder in it. The one place that decides it: libntr asks for it at start (dataDirectoryPath).
     */
    File dataDirectory() {
        String folder = engineValue(META_DATA_FOLDER, null);
        return folder == null ? appFilesDirectory() : appFolder(folder);
    }

    /** Files both engines use: "shared" beside the engines' folders, or the data directory in a one-game app. */
    File sharedDirectory() {
        return engineValue(META_DATA_FOLDER, null) == null ? appFilesDirectory() : appFolder(SHARED_FOLDER);
    }

    /** Called from native code (sim_android.cpp, at start): the directory to work in. */
    @SuppressWarnings("unused")
    public String dataDirectoryPath() {
        return dataDirectory().getAbsolutePath();
    }

    /** Called from native code (sim_android.cpp, at start): see sharedDirectory. */
    @SuppressWarnings("unused")
    public String sharedDirectoryPath() {
        return sharedDirectory().getAbsolutePath();
    }

    /**
     * firmware.bin is the port's own placeholder for the DS Wi-Fi settings block (no real
     * firmware). It ships in the APK assets and is copied out once.
     */
    private void installBundledFiles() {
        File firmware = new File(dataDirectory(), "firmware.bin");
        if (firmware.exists()) {
            return;
        }
        try (InputStream in = getAssets().open("firmware.bin");
             OutputStream out = new FileOutputStream(firmware)) {
            copy(in, out);
        } catch (IOException e) {
            Log.w(TAG, "Could not install firmware.bin", e);
        }
    }

    /** Called from native code (the pacing watchdog, SDL thread): see SecondaryScreen.unstick. */
    @SuppressWarnings("unused")
    public void unstickDisplays(int step) {
        runOnUiThread(() -> {
            if (secondaryScreen != null) {
                secondaryScreen.unstick(step);
            }
        });
    }

    /**
     * Called from native code (sim_carts.cpp) after switching to another game: start this activity again in a fresh
     * process, which then enters that game's directory. This activity rather than the app's launcher entry, which in
     * SinjohDS is the launcher, not the same engine.
     */
    @SuppressWarnings("unused")
    public void restartApp() {
        Intent intent = new Intent(this, getClass());
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        startActivity(intent);
        Runtime.getRuntime().exit(0);
    }

    /** Called from native code (SDL thread) when the ROM files still need extracting. */
    @SuppressWarnings("unused")
    public void requestRomImport() {
        // SinjohDS's setup screen leaves the chosen ROM here: no need to ask for it again
        File chosen = new File(dataDirectory(), SETUP_ROM);
        File target = new File(dataDirectory(), "import.nds");
        if (chosen.isFile() && chosen.renameTo(target)) {
            nativeRomImportFinished(target.getAbsolutePath());
            return;
        }
        runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            // .nds has no registered MIME type, so offer every file
            intent.setType("*/*");
            try {
                startActivityForResult(intent, REQUEST_ROM);
            } catch (ActivityNotFoundException e) {
                Log.e(TAG, "No document picker available", e);
                nativeRomImportFinished(null);
            }
        });
    }

    /**
     * Called from native code (sim_files.cpp): let the player pick any file (a save to
     * import, for example). It is copied into imports/ in the data directory and the
     * copy's path reported through nativeDocumentPicked.
     */
    @SuppressWarnings("unused")
    public void pickDocument() {
        runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("*/*");
            try {
                startActivityForResult(intent, REQUEST_OPEN_DOCUMENT);
            } catch (ActivityNotFoundException e) {
                Log.e(TAG, "No document picker available", e);
                nativeDocumentPicked(null);
            }
        });
    }

    /** The ROM SinjohDS's setup screen leaves in an engine's data directory for its first start. */
    static final String SETUP_ROM = "setup.nds";

    /**
     * Called from native code (sim_android.cpp, from a worker thread): a copy of a ROM, a hack just patched, for the
     * player's ROMs folder.
     */
    @SuppressWarnings("unused")
    public boolean saveRomCopy(String path, String name) {
        return RomFolder.saveCopy(this, new File(path), name);
    }

    /** SinjohDS's folder for files both engines use, as seen from outside their activities. */
    static File sharedDirectory(Context context) {
        return new File(appFilesDirectory(context), SHARED_FOLDER);
    }

    /** Game codes (header bytes 0x0C-0x0F; comma-separated, "IPKE,IPGE") the ROMs copied from a picked folder may have. */
    private String folderGameCode;

    /**
     * Called from native code (sim_files.cpp): let the player pick a folder, e.g. one with
     * a ROM and patches for it. Its patches (.xdelta, .vcdiff) and the ROMs of this game
     * (gameCode, or every .nds/.srl when empty) are copied, also from one folder level
     * down, into imports/folder/NAME in the data directory, whose path is reported
     * through nativeDocumentPicked. Archives and unsupported patch formats it holds are
     * listed in .skipped there.
     */
    @SuppressWarnings("unused")
    public void pickFolder(String gameCode) {
        folderGameCode = gameCode != null ? gameCode : "";
        runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
            try {
                startActivityForResult(intent, REQUEST_OPEN_FOLDER);
            } catch (ActivityNotFoundException e) {
                Log.e(TAG, "No folder picker available", e);
                nativeDocumentPicked(null);
            }
        });
    }

    private static boolean hasExtension(String name, String... extensions) {
        String lower = name.toLowerCase();
        for (String extension : extensions) {
            if (lower.endsWith(extension)) {
                return true;
            }
        }
        return false;
    }

    private static String safeName(String name) {
        String safe = name.replaceAll("[^A-Za-z0-9._ ()-]", "_").trim();
        return safe.isEmpty() || safe.startsWith(".") ? "_" + safe : safe;
    }

    /** The ROM's game code is the expected one (it is read without copying the ROM). */
    private boolean isThisGame(Uri document) {
        if (folderGameCode.isEmpty()) {
            return true;
        }
        try (InputStream in = getContentResolver().openInputStream(document)) {
            byte[] header = new byte[16];
            int read = 0;
            while (in != null && read < header.length) {
                int count = in.read(header, read, header.length - read);
                if (count <= 0) {
                    break;
                }
                read += count;
            }
            if (read != header.length) {
                return false;
            }
            String code = new String(header, 12, 4, java.nio.charset.StandardCharsets.US_ASCII);
            for (String accepted : folderGameCode.split(",")) {
                if (accepted.trim().equals(code)) {
                    return true;
                }
            }
            return false;
        } catch (IOException | RuntimeException e) {
            return false;
        }
    }

    /** Copies the patches and ROMs of a picked folder (and of its direct subfolders). */
    private void copyFolder(Uri tree, String documentId, File target, int depth, StringBuilder skipped)
            throws IOException {
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, documentId);
        String[] columns = {
            DocumentsContract.Document.COLUMN_DOCUMENT_ID,
            DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_MIME_TYPE,
        };
        try (Cursor cursor = getContentResolver().query(children, columns, null, null, null)) {
            if (cursor == null) {
                throw new IOException("Could not list " + tree);
            }
            while (cursor.moveToNext()) {
                String id = cursor.getString(0);
                String name = cursor.getString(1);
                String mime = cursor.getString(2);
                if (name == null) {
                    continue;
                }
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mime)) {
                    if (depth == 0) {
                        copyFolder(tree, id, target, depth + 1, skipped);
                    }
                    continue;
                }
                Uri document = DocumentsContract.buildDocumentUriUsingTree(tree, id);
                boolean patch = hasExtension(name, ".xdelta", ".vcdiff", ".delta");
                boolean rom = hasExtension(name, ".nds", ".srl");
                if (hasExtension(name, ".zip", ".7z", ".rar", ".bps", ".ips", ".ups")) {
                    skipped.append(name).append('\n');
                }
                if (!patch && !(rom && isThisGame(document))) {
                    continue;
                }
                File out = new File(target, safeName(name));
                try (InputStream in = getContentResolver().openInputStream(document);
                     OutputStream os = new FileOutputStream(out)) {
                    if (in == null) {
                        throw new IOException("Could not open " + name);
                    }
                    copy(in, os);
                }
            }
        }
    }

    private String treeName(Uri tree) {
        Uri root = DocumentsContract.buildDocumentUriUsingTree(tree, DocumentsContract.getTreeDocumentId(tree));
        try (Cursor cursor = getContentResolver().query(root,
                new String[] {DocumentsContract.Document.COLUMN_DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst() && cursor.getString(0) != null) {
                return safeName(cursor.getString(0));
            }
        } catch (RuntimeException e) {
            Log.w(TAG, "No name for " + tree, e);
        }
        return "folder";
    }

    private void onFolderPicked(int resultCode, Intent data) {
        Uri tree = (resultCode == RESULT_OK && data != null) ? data.getData() : null;
        if (tree == null) {
            nativeDocumentPicked(null);
            return;
        }
        new Thread(() -> {
            File folders = new File(new File(dataDirectory(), "imports"), "folder");
            deleteRecursively(folders);
            File target = new File(folders, treeName(tree));
            //noinspection ResultOfMethodCallIgnored
            target.mkdirs();
            try {
                StringBuilder skipped = new StringBuilder();
                copyFolder(tree, DocumentsContract.getTreeDocumentId(tree), target, 0, skipped);
                if (skipped.length() > 0) {
                    try (OutputStream os = new FileOutputStream(new File(target, ".skipped"))) {
                        os.write(skipped.toString().getBytes(java.nio.charset.StandardCharsets.UTF_8));
                    }
                }
                nativeDocumentPicked(target.getAbsolutePath());
            } catch (IOException | RuntimeException e) {
                Log.e(TAG, "Folder import failed", e);
                deleteRecursively(folders);
                nativeDocumentPicked(null);
            }
        }, "FolderImport").start();
    }

    /** Extensions (".png,.dds") and target directory of the folder import in progress. */
    private String importExtensions = "";
    private String importTarget = "";

    /**
     * Called from native code (sim_files.cpp): let the player pick a folder whose files with
     * one of the extensions are copied, keeping its folders, into target/NAME (NAME: the
     * folder's). That path is reported through nativeDocumentPicked (null if cancelled or
     * nothing was copied). A texture pack, say.
     */
    @SuppressWarnings("unused")
    public void importFolder(String extensions, String target) {
        importExtensions = ("," + (extensions != null ? extensions : "") + ",").toLowerCase();
        importTarget = target != null ? target : "";
        runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
            try {
                startActivityForResult(intent, REQUEST_IMPORT_FOLDER);
            } catch (ActivityNotFoundException e) {
                Log.e(TAG, "No folder picker available", e);
                nativeDocumentPicked(null);
            }
        });
    }

    private boolean wantedForImport(String name) {
        int dot = name.lastIndexOf('.');
        return dot > 0 && importExtensions.contains("," + name.substring(dot).toLowerCase() + ",");
    }

    /** Copies a picked folder's wanted files and those of every folder in it. */
    private int importTree(Uri tree, String documentId, File target, int depth) throws IOException {
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, documentId);
        String[] columns = {
            DocumentsContract.Document.COLUMN_DOCUMENT_ID,
            DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_MIME_TYPE,
        };
        int copied = 0;
        try (Cursor cursor = getContentResolver().query(children, columns, null, null, null)) {
            if (cursor == null) {
                throw new IOException("Could not list " + tree);
            }
            while (cursor.moveToNext()) {
                String id = cursor.getString(0);
                String name = cursor.getString(1);
                String mime = cursor.getString(2);
                if (name == null) {
                    continue;
                }
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mime)) {
                    if (depth < 16) {
                        copied += importTree(tree, id, new File(target, safeName(name)), depth + 1);
                    }
                    continue;
                }
                if (!wantedForImport(name)) {
                    continue;
                }
                //noinspection ResultOfMethodCallIgnored
                target.mkdirs();
                Uri document = DocumentsContract.buildDocumentUriUsingTree(tree, id);
                try (InputStream in = getContentResolver().openInputStream(document);
                     OutputStream os = new FileOutputStream(new File(target, safeName(name)))) {
                    if (in == null) {
                        throw new IOException("Could not open " + name);
                    }
                    copy(in, os);
                }
                copied++;
            }
        }
        return copied;
    }

    private void onImportFolderPicked(int resultCode, Intent data) {
        Uri tree = (resultCode == RESULT_OK && data != null) ? data.getData() : null;
        if (tree == null || importTarget.isEmpty()) {
            nativeDocumentPicked(null);
            return;
        }
        new Thread(() -> {
            File target = new File(importTarget, treeName(tree));
            try {
                int copied = importTree(tree, DocumentsContract.getTreeDocumentId(tree), target, 0);
                nativeDocumentPicked(copied > 0 ? target.getAbsolutePath() : null);
            } catch (IOException | RuntimeException e) {
                Log.e(TAG, "Folder import failed", e);
                nativeDocumentPicked(null);
            }
        }, "FolderImport").start();
    }

    /**
     * Called from native code (sim_files.cpp): let the player pick a folder to use where it
     * is, e.g. one Syncthing keeps in step with a computer (save sync). Its path is reported
     * through nativeDocumentPicked: null if cancelled or not on the device's storage. Reading
     * and writing it takes "All files access" (hasAllFilesAccess).
     */
    @SuppressWarnings("unused")
    public void pickFolderPath() {
        runOnUiThread(() -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
            try {
                startActivityForResult(intent, REQUEST_FOLDER_PATH);
            } catch (ActivityNotFoundException e) {
                Log.e(TAG, "No folder picker available", e);
                nativeDocumentPicked(null);
            }
        });
    }

    private void onFolderPathPicked(int resultCode, Intent data) {
        Uri tree = (resultCode == RESULT_OK && data != null) ? data.getData() : null;
        String path = treeToPath(tree);
        if (tree != null && path == null) {
            Log.w(TAG, "Not a folder on the device's storage: " + tree);
        }
        nativeDocumentPicked(path);
    }

    /** The file path of a folder the system picker chose on the device's storage, else null. */
    private static String treeToPath(Uri tree) {
        if (tree == null || !"com.android.externalstorage.documents".equals(tree.getAuthority())) {
            return null;
        }
        String id;
        try {
            id = DocumentsContract.getTreeDocumentId(tree);
        } catch (IllegalArgumentException e) {
            return null;
        }
        int colon = id.indexOf(':');
        String volume = colon >= 0 ? id.substring(0, colon) : id;
        String relative = colon >= 0 ? id.substring(colon + 1) : "";
        String base;
        if ("primary".equalsIgnoreCase(volume)) {
            base = Environment.getExternalStorageDirectory().getAbsolutePath();
        } else if ("home".equalsIgnoreCase(volume)) {
            base = Environment.getExternalStorageDirectory().getAbsolutePath() + "/Documents";
        } else {
            base = "/storage/" + volume; // an SD card or USB drive
        }
        return relative.isEmpty() ? base : base + "/" + relative;
    }

    private WifiManager.MulticastLock lanSearchLock;

    /**
     * Called from native code (sim_net.cpp) while the Link play page looks for devices
     * hosting on the network: many devices drop Wi-Fi broadcasts unless an app holds a
     * multicast lock.
     */
    @SuppressWarnings("unused")
    public void setLanSearch(boolean searching) {
        try {
            if (searching) {
                if (lanSearchLock == null) {
                    WifiManager wifi = (WifiManager) getApplicationContext().getSystemService(WIFI_SERVICE);
                    if (wifi == null) {
                        return;
                    }
                    lanSearchLock = wifi.createMulticastLock(engineValue(META_LINK_LOCK, "pokeplatinum-link"));
                    lanSearchLock.setReferenceCounted(false);
                }
                lanSearchLock.acquire();
            } else if (lanSearchLock != null && lanSearchLock.isHeld()) {
                lanSearchLock.release();
            }
        } catch (RuntimeException e) {
            Log.w(TAG, "Multicast lock", e);
        }
    }

    /** Called from native code: whether files anywhere on the device's storage can be used. */
    @SuppressWarnings("unused")
    public boolean hasAllFilesAccess() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            return Environment.isExternalStorageManager();
        }
        return checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
    }

    /**
     * Called from native code: asks for that. On Android 11 and later that's a settings
     * screen ("Allow access to manage all files") the player turns on and comes back from.
     */
    @SuppressWarnings("unused")
    public void requestAllFilesAccess() {
        runOnUiThread(() -> {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                try {
                    startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                            Uri.parse("package:" + getPackageName())));
                } catch (ActivityNotFoundException e) {
                    try {
                        startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                    } catch (ActivityNotFoundException e2) {
                        Log.e(TAG, "No all-files-access settings screen", e2);
                    }
                }
            } else {
                requestPermissions(new String[] { Manifest.permission.READ_EXTERNAL_STORAGE,
                        Manifest.permission.WRITE_EXTERNAL_STORAGE }, REQUEST_STORAGE);
            }
        });
    }

    private static void deleteRecursively(File file) {
        File[] children = file.listFiles();
        if (children != null) {
            for (File child : children) {
                deleteRecursively(child);
            }
        }
        //noinspection ResultOfMethodCallIgnored
        file.delete();
    }

    /**
     * Called from native code: let the player choose where to save a copy of sourcePath
     * (a save to export). Reported through nativeDocumentExported.
     */
    @SuppressWarnings("unused")
    public void exportDocument(String sourcePath, String suggestedName) {
        runOnUiThread(() -> {
            pendingExportSource = sourcePath;
            Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("application/octet-stream");
            intent.putExtra(Intent.EXTRA_TITLE, suggestedName);
            try {
                startActivityForResult(intent, REQUEST_CREATE_DOCUMENT);
            } catch (ActivityNotFoundException e) {
                Log.e(TAG, "No document picker available", e);
                pendingExportSource = null;
                nativeDocumentExported(false);
            }
        });
    }

    private static String displayName(Uri uri) {
        String path = uri.getLastPathSegment();
        if (path == null) {
            return "import.bin";
        }
        int slash = path.lastIndexOf('/');
        int colon = path.lastIndexOf(':');
        String name = path.substring(Math.max(slash, colon) + 1);
        return name.isEmpty() ? "import.bin" : name.replaceAll("[^A-Za-z0-9._-]", "_");
    }

    private void onDocumentPicked(int resultCode, Intent data) {
        Uri uri = (resultCode == RESULT_OK && data != null) ? data.getData() : null;
        if (uri == null) {
            nativeDocumentPicked(null);
            return;
        }
        new Thread(() -> {
            File dir = new File(dataDirectory(), "imports");
            //noinspection ResultOfMethodCallIgnored
            dir.mkdirs();
            File target = new File(dir, displayName(uri));
            try (InputStream in = getContentResolver().openInputStream(uri);
                 OutputStream out = new FileOutputStream(target)) {
                if (in == null) {
                    throw new IOException("Could not open " + uri);
                }
                copy(in, out);
                nativeDocumentPicked(target.getAbsolutePath());
            } catch (IOException e) {
                Log.e(TAG, "Import failed", e);
                //noinspection ResultOfMethodCallIgnored
                target.delete();
                nativeDocumentPicked(null);
            }
        }, "DocumentImport").start();
    }

    private void onDocumentCreated(int resultCode, Intent data) {
        Uri uri = (resultCode == RESULT_OK && data != null) ? data.getData() : null;
        String source = pendingExportSource;
        pendingExportSource = null;
        if (uri == null || source == null) {
            nativeDocumentExported(false);
            return;
        }
        new Thread(() -> {
            try (InputStream in = new FileInputStream(source);
                 OutputStream out = getContentResolver().openOutputStream(uri, "wt")) {
                if (out == null) {
                    throw new IOException("Could not write " + uri);
                }
                copy(in, out);
                nativeDocumentExported(true);
            } catch (IOException e) {
                Log.e(TAG, "Export failed", e);
                nativeDocumentExported(false);
            }
        }, "DocumentExport").start();
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == REQUEST_OPEN_DOCUMENT) {
            onDocumentPicked(resultCode, data);
            return;
        }
        if (requestCode == REQUEST_OPEN_FOLDER) {
            onFolderPicked(resultCode, data);
            return;
        }
        if (requestCode == REQUEST_IMPORT_FOLDER) {
            onImportFolderPicked(resultCode, data);
            return;
        }
        if (requestCode == REQUEST_FOLDER_PATH) {
            onFolderPathPicked(resultCode, data);
            return;
        }
        if (requestCode == REQUEST_CREATE_DOCUMENT) {
            onDocumentCreated(resultCode, data);
            return;
        }
        if (requestCode != REQUEST_ROM) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        Uri uri = (resultCode == RESULT_OK && data != null) ? data.getData() : null;
        if (uri == null) {
            nativeRomImportFinished(null);
            return;
        }

        // Copy off the UI thread: a ROM is 128 MB
        new Thread(() -> {
            File target = new File(dataDirectory(), "import.nds");
            try (InputStream in = getContentResolver().openInputStream(uri);
                 OutputStream out = new FileOutputStream(target)) {
                if (in == null) {
                    throw new IOException("Could not open " + uri);
                }
                copy(in, out);
                nativeRomImportFinished(target.getAbsolutePath());
            } catch (IOException e) {
                Log.e(TAG, "ROM import failed", e);
                //noinspection ResultOfMethodCallIgnored
                target.delete();
                nativeRomImportFinished(null);
            }
        }, "RomImport").start();
    }

    private static void copy(InputStream in, OutputStream out) throws IOException {
        byte[] buffer = new byte[1 << 20];
        int count;
        while ((count = in.read(buffer)) > 0) {
            out.write(buffer, 0, count);
        }
    }

    /** Implemented in libntr (sim_android.cpp). A null path means the player cancelled. */
    static native void nativeRomImportFinished(String path);

    /** Implemented in libntr (sim_files.cpp). A null path means the player cancelled. */
    static native void nativeDocumentPicked(String path);

    /** Implemented in libntr (sim_files.cpp). */
    static native void nativeDocumentExported(boolean ok);
}
