package org.pokeplatinum.port;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.ActivityOptions;
import android.app.Presentation;
import android.content.ActivityNotFoundException;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.res.ColorStateList;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.hardware.display.DisplayManager;
import android.os.BatteryManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.text.format.DateFormat;
import android.util.Log;
import android.util.TypedValue;
import android.view.ContextThemeWrapper;
import android.view.Display;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;

/**
 * SinjohDS's game picker (merge-apps.md): every game of both engines as a cartridge. On a dual-screen device the
 * games are listed on the lower screen, chosen by touch or with the D-pad and A (B goes back, or closes the picker);
 * the top screen shows them as a row of carts, the chosen one in the light of a slot at the bottom of the screen
 * (CartStage: starting a game pushes its cart into that slot with a click first), under a status bar with that game's name, the time and the battery. With one screen, the list is on it. The app's name and version are in the list's bottom-left corner
 * and the chosen game's version in its bottom-right one, in the games' own font when a game is extracted (GameFont).
 *
 * <p>The games: first Platinum, HeartGold and SoulSilver (those the player has added); choosing one that has ROM hacks
 * brings the hacks' carts in beside it as a second choice. "Show every game at once" lists them all in one row
 * instead: Platinum, its hacks, HeartGold, its hacks, SoulSilver, its hacks. The game played last is the one
 * highlighted when the picker opens (lastGame), and "Start the last game right away" skips the picker for it; the settings'
 * "Cartridges" (NativeSettings) comes back here from a game.
 *
 * <p>Screens: the picker holds the lower screen only while it is in front (its Presentation goes with onPause), and it
 * closes once a game starts. The game then owns both screens while it is open (PlatinumActivity, SecondaryScreen), and
 * when the game is closed both go back to the home screen (Cocoon on the Thor and the Duo), not to this picker.
 *
 * <p>Each engine runs in its own process (src/sinjohds/AndroidManifest.xml), one at a time: starting one ends the
 * other's. That keeps both from importing or removing the shared Black 2/White 2 files, and the memory of one game
 * only. A game is started through its engine's own carts.ini (libntr's sim_carts.cpp owns the games; this picker
 * only says which one, and that the engine's own "Choose a game" is not needed this once).
 */
public class LauncherActivity extends Activity implements DisplayManager.DisplayListener {
    private static final String TAG = "SinjohDS";

    private static final int BACKGROUND = 0xFF15171C;
    private static final int OPTION = 0xFF262A33;
    private static final int TEXT = 0xFFECF0F7;
    private static final int STATUS_BAR = 0x8C0B0D11;
    private static final int STATUS_TEXT_DP = 18;
    private static final int SWITCH_ON = 0xFF8FD9B6;
    /** A game starts this long after it is chosen even if the cart's seating never reports back. */
    private static final int SEAT_TIMEOUT_MS = 1200;
    /** A process just ended is given this long to be gone, so that the game starts in a new one. */
    private static final int ENDED_PROCESS_MS = 250;

    // What the picker remembers (its own preferences)
    private static final String PREFERENCES = "picker";
    private static final String PREF_SHOW_ALL = "showAll";
    private static final String PREF_AUTO_START = "autoStart";
    private static final String PREF_LAST_ENGINE = "lastEngine";

    /** The official games' order in the row, by the first three letters of their game codes; anything else follows. */
    private static final String[] VERSION_ORDER = {"CPU", "IPK", "IPG"};

    /** An engine: its activity, and its process (the name after the package's, as in the manifest). */
    private static final class Engine {
        final String title;
        final Class<? extends PlatinumActivity> activity;
        final String processSuffix;
        final int accent;

        Engine(String title, Class<? extends PlatinumActivity> activity, String processSuffix, int accent) {
            this.title = title;
            this.activity = activity;
            this.processSuffix = processSuffix;
            this.accent = accent;
        }
    }

    // The accents are the two apps' own (Eterna's mint, Goldenrod's gold: settings_accent in each)
    private static final Engine[] ENGINES = {
        new Engine("Platinum", PlatinumActivity.class, ":platinum", 0xFF8FD9B6),
        new Engine("HeartGold / SoulSilver", HeartGoldActivity.class, ":heartgold", 0xFFF6C04A),
    };

    /** A game to start: a cart of an engine, or an engine that has no game yet (cart null: it asks for a ROM). */
    private static final class Game {
        final Engine engine;
        final GameCart cart;
        /** libntr's name for the cart: "" for the engine's first game, else its folder under carts/. */
        final String id;
        /** An official game's ROM hacks (the games of its game code that aren't official). */
        final List<Game> hacks = new ArrayList<>();

        Game(Engine engine, GameCart cart, String id) {
            this.engine = engine;
            this.cart = cart;
            this.id = id;
        }

        String versionCode() {
            return cart != null && cart.gameCode.length() == 4 ? cart.gameCode.substring(0, 3) : "";
        }

        boolean official() {
            return cart == null || cart.isOfficial();
        }
    }

    /** A place the D-pad stops at: a game's line, or one of the two switches under the games. */
    private static final class Row {
        final Game game;
        final String option;
        final View view;
        /** An option's switch (null for a game). */
        final Switch toggle;

        Row(Game game, String option, View view, Switch toggle) {
            this.game = game;
            this.option = option;
            this.view = view;
            this.toggle = toggle;
        }
    }

    private DisplayManager displayManager;
    private SharedPreferences preferences;
    private final Handler handler = new Handler(Looper.getMainLooper());
    /** The game list on the lower screen, while this is in front and there is one. */
    private ListPresentation lowerScreen;
    private boolean resumed;
    private boolean starting;
    /** The cart row on the top screen, when the list is on the lower one and the app has the cart model. */
    private CartStage cartStage;
    /** The games' font, from whichever engine has a game extracted; null (a system font) with none. */
    private GameFont font;

    /** The official games (and the hacks without theirs, and the engines without a game), in the row's order. */
    private final List<Game> topGames = new ArrayList<>();
    /** The official game whose hacks are being chosen from, or null at the first choice. */
    private Game opened;
    /** The games shown now, left to right. */
    private final List<Game> shown = new ArrayList<>();
    /** The list's lines: the shown games, then the options. */
    private final List<Row> rows = new ArrayList<>();
    private int selected;
    /** The game last pointed at (the line pointed at may be an option). */
    private Game pointed;

    // The list's views, wherever it is shown (lower screen, or this window with one screen)
    private LinearLayout listColumn;
    private FrameLayout versionCorner;

    // The top screen's status bar: the pointed-at game's name, and the device's time and battery
    private FrameLayout statusName;
    private FrameLayout statusClock;
    private FrameLayout statusBattery;
    private BatteryIcon batteryIcon;
    /** Listens for the minute's tick and the battery's changes while the picker is in front. */
    private final BroadcastReceiver statusReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            if (Intent.ACTION_BATTERY_CHANGED.equals(intent.getAction())) {
                showBattery(intent);
            } else {
                showClock();
            }
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        displayManager = getSystemService(DisplayManager.class);
        displayManager.registerDisplayListener(this, new Handler(Looper.getMainLooper()));
        preferences = getSharedPreferences(PREFERENCES, MODE_PRIVATE);
        SecondaryScreen.fillDisplay(getWindow());
        loadGames();

        // Straight into the game played last, unless the player came here to choose (the settings' "Cartridges")
        Game last = lastGame();
        boolean choosing = getIntent() != null && getIntent().getBooleanExtra(PlatinumActivity.EXTRA_CARTRIDGES, false);
        if (preferences.getBoolean(PREF_AUTO_START, false) && !choosing && last != null && last.cart != null) {
            start(last);
            return;
        }
        File[] gameFolders = new File[ENGINES.length];
        for (int i = 0; i < ENGINES.length; i++) {
            gameFolders[i] = engineFolder(ENGINES[i]);
        }
        font = GameFont.load(gameFolders);
        showGames(last);
        moveToMainDisplay();
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            SecondaryScreen.fillDisplay(getWindow());
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        resumed = true;
        placeList();
        IntentFilter status = new IntentFilter(Intent.ACTION_TIME_TICK);
        status.addAction(Intent.ACTION_TIME_CHANGED);
        status.addAction(Intent.ACTION_TIMEZONE_CHANGED);
        status.addAction(Intent.ACTION_BATTERY_CHANGED);
        // The battery's last report comes back at once (it is a sticky broadcast)
        Intent battery = registerReceiver(statusReceiver, status);
        if (battery != null) {
            showBattery(battery);
        }
        showClock();
    }

    @Override
    protected void onPause() {
        resumed = false;
        unregisterReceiver(statusReceiver);
        // The lower screen goes back to whatever was there (Cocoon's panel) as soon as the picker isn't in front
        dismissLowerScreen();
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        displayManager.unregisterDisplayListener(this);
        dismissLowerScreen();
        super.onDestroy();
    }

    @Override
    public void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        // Moved to another display (moveToMainDisplay) or rotated: the list follows
        placeList();
    }

    @Override
    public void onDisplayAdded(int displayId) {
        placeList();
    }

    @Override
    public void onDisplayRemoved(int displayId) {
        placeList();
    }

    @Override
    public void onDisplayChanged(int displayId) {
        placeList();
    }

    // --- the games --------------------------------------------------------------------------------

    private File engineFolder(Engine engine) {
        return PlatinumActivity.engineDataDirectory(this, engine.activity);
    }

    /** Reads both engines' games (GameCart.list, libntr's own order) and sorts them into the row's order. */
    private void loadGames() {
        List<Game> all = new ArrayList<>();
        for (Engine engine : ENGINES) {
            File folder = engineFolder(engine);
            List<GameCart> carts = GameCart.list(folder);
            for (GameCart cart : carts) {
                all.add(new Game(engine, cart, cart.folder.equals(folder) ? "" : cart.folder.getName()));
            }
            if (carts.isEmpty()) {
                all.add(new Game(engine, null, ""));
            }
        }
        topGames.clear();
        List<Game> placed = new ArrayList<>();
        for (String version : VERSION_ORDER) {
            Game parent = null;
            for (Game game : all) {
                if (game.cart != null && game.official() && game.versionCode().equals(version)) {
                    // A second copy of an official game is a game of its own; the hacks go with the first
                    topGames.add(game);
                    placed.add(game);
                    parent = parent == null ? game : parent;
                }
            }
            for (Game game : all) {
                if (!game.official() && game.versionCode().equals(version)) {
                    placed.add(game);
                    if (parent != null) {
                        parent.hacks.add(game);
                    } else {
                        topGames.add(game); // a hack without its official game
                    }
                }
            }
        }
        for (Game game : all) {
            if (!placed.contains(game)) {
                topGames.add(game); // an engine without a game, or a game this picker doesn't know
            }
        }
    }

    /**
     * The game played last: the engine this picker started last (its own note), and that engine's own record of its
     * current game (carts.ini's "Current"; the player may have switched games inside it since, in Settings > Games).
     * Null before any game was started, or when that game is gone.
     */
    private Game lastGame() {
        String suffix = preferences.getString(PREF_LAST_ENGINE, null);
        for (Engine engine : ENGINES) {
            if (!engine.processSuffix.equals(suffix)) {
                continue;
            }
            String id = cartsValue(new File(engineFolder(engine), "carts.ini"), "Current", "");
            for (Game game : topGames) {
                if (game.engine == engine && game.id.equals(id)) {
                    return game;
                }
                for (Game hack : game.hacks) {
                    if (hack.engine == engine && hack.id.equals(id)) {
                        return hack;
                    }
                }
            }
        }
        return null;
    }

    private boolean showAll() {
        return preferences.getBoolean(PREF_SHOW_ALL, false);
    }

    /**
     * Fills the row for the current choice (every game; or the official games; or one of them with its hacks) and
     * points at a game: the given one if it is shown, else the first.
     */
    private void showGames(Game pointAt) {
        if (showAll()) {
            opened = null;
        } else if (pointAt != null && !topGames.contains(pointAt)) {
            // A hack (the game played last): its official game is opened, with the hack pointed at
            for (Game game : topGames) {
                if (game.hacks.contains(pointAt)) {
                    opened = game;
                }
            }
        }
        shown.clear();
        if (opened != null) {
            shown.add(opened);
            shown.addAll(opened.hacks);
        } else {
            for (Game game : topGames) {
                shown.add(game);
                if (showAll()) {
                    shown.addAll(game.hacks);
                }
            }
        }
        selected = Math.max(0, shown.indexOf(pointAt));
        pointed = shown.isEmpty() ? null : shown.get(selected);
        if (cartStage != null) {
            cartStage.setCarts(shownCarts(), selected);
        }
        fillList();
    }

    private List<GameCart> shownCarts() {
        List<GameCart> carts = new ArrayList<>();
        for (Game game : shown) {
            carts.add(game.cart);
        }
        return carts;
    }

    // --- screens ----------------------------------------------------------------------------------

    /**
     * Opened from a launcher on the lower panel (Cocoon on the Thor and the Duo), the picker would be there with no
     * screen left for its list: ask for it on the main display, as PlatinumActivity does (singleTask: this task moves).
     */
    private void moveToMainDisplay() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R || getDisplay() == null
                || getDisplay().getDisplayId() == Display.DEFAULT_DISPLAY) {
            return;
        }
        Display main = displayManager.getDisplay(Display.DEFAULT_DISPLAY);
        if (main == null || !main.isValid() || main.getState() == Display.STATE_OFF) {
            return;
        }
        Log.i(TAG, "Opened on display " + getDisplay().getDisplayId() + ": moving to the main display");
        try {
            startActivity(new Intent(this, getClass()).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
                ActivityOptions.makeBasic().setLaunchDisplayId(Display.DEFAULT_DISPLAY).toBundle());
        } catch (SecurityException | ActivityNotFoundException e) {
            Log.w(TAG, "Could not move to the main display: " + e);
        }
    }

    private int ownDisplayId() {
        Display display = getWindow().getDecorView().getDisplay();
        if (display == null && Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            display = getDisplay();
        }
        return display != null ? display.getDisplayId() : Display.DEFAULT_DISPLAY;
    }

    /** The list on the lower screen when there is one (the carts above), else on this window. */
    private void placeList() {
        if (!resumed || isFinishing() || starting) {
            dismissLowerScreen();
            return;
        }
        Display lower = SecondaryScreen.lowerDisplay(displayManager, ownDisplayId());
        if (lowerScreen != null && lower != null && lowerScreen.getDisplay().getDisplayId() == lower.getDisplayId()) {
            return; // already there
        }
        dismissLowerScreen();
        if (lower != null) {
            try {
                lowerScreen = new ListPresentation(this, lower);
                lowerScreen.show();
                setContentView(topScreen());
                return;
            } catch (WindowManager.InvalidDisplayException | WindowManager.BadTokenException e) {
                Log.w(TAG, "Could not show the list on display " + lower.getDisplayId() + ": " + e);
                lowerScreen = null;
            }
        }
        cartStage = null;
        setContentView(listScreen(this));
    }

    private void dismissLowerScreen() {
        if (lowerScreen != null) {
            try {
                lowerScreen.dismiss();
            } catch (RuntimeException ignored) {
                // already gone with its display
            }
            lowerScreen = null;
        }
    }

    /**
     * The top screen while the list is on the lower one: the row of carts, the chosen one slotting in (or the app's
     * name, in an app without the cart model), under the status bar.
     */
    private View topScreen() {
        FrameLayout screen = new FrameLayout(this);
        screen.setBackgroundColor(BACKGROUND);
        cartStage = CartStage.create(this, BACKGROUND);
        if (cartStage != null) {
            screen.addView(cartStage, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));
            cartStage.setCarts(shownCarts(), Math.max(0, shown.indexOf(pointed)));
        } else {
            TextView name = new TextView(this);
            name.setText(R.string.app_name);
            name.setTextColor(Color.WHITE);
            name.setTextSize(TypedValue.COMPLEX_UNIT_SP, 40);
            screen.addView(name, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.CENTER));
        }
        screen.addView(statusBar(), new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.TOP));
        return screen;
    }

    /**
     * The status bar along the top of the top screen, in the games' font: the pointed-at game's name on the left;
     * the time, then the battery (its picture and its charge), on the right.
     */
    private View statusBar() {
        LinearLayout bar = new LinearLayout(this);
        bar.setOrientation(LinearLayout.HORIZONTAL);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setBackgroundColor(STATUS_BAR);
        int side = dp(this, 18);
        bar.setPadding(side, dp(this, 8), side, dp(this, 8));
        statusName = new FrameLayout(this);
        bar.addView(statusName, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
        statusClock = new FrameLayout(this);
        bar.addView(statusClock);
        batteryIcon = new BatteryIcon(this);
        LinearLayout.LayoutParams iconParams = new LinearLayout.LayoutParams(dp(this, 30), dp(this, 15));
        iconParams.leftMargin = dp(this, 18);
        bar.addView(batteryIcon, iconParams);
        statusBattery = new FrameLayout(this);
        LinearLayout.LayoutParams chargeParams = new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        chargeParams.leftMargin = dp(this, 7);
        bar.addView(statusBattery, chargeParams);
        showClock();
        Intent battery = registerReceiver(null, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
        if (battery != null) {
            showBattery(battery);
        }
        showStatusName();
        return bar;
    }

    private void setStatusText(FrameLayout holder, String text, int color) {
        if (holder != null) {
            holder.removeAllViews();
            if (!text.isEmpty()) {
                holder.addView(GameFont.label(this, font, text, STATUS_TEXT_DP, color));
            }
        }
    }

    /** The pointed-at game's name: an official game's in full ("Pokemon HeartGold Version"), a hack's own. */
    private void showStatusName() {
        String name = "";
        if (pointed != null && pointed.cart == null) {
            name = pointed.engine.title;
        } else if (pointed != null) {
            String version = pointed.cart.baseVersion();
            name = pointed.official() && !version.isEmpty() ? "Pok\u00E9mon " + version + " Version"
                : pointed.cart.versionTitle();
        }
        setStatusText(statusName, name, TEXT);
    }

    private void showClock() {
        // The device's own format (12 or 24 hours); its narrow spaces as plain ones, which the games' font has
        String time = DateFormat.getTimeFormat(this).format(new Date()).replace('\u202F', ' ').replace('\u00A0', ' ');
        setStatusText(statusClock, time, TEXT);
    }

    private void showBattery(Intent battery) {
        int level = battery.getIntExtra(BatteryManager.EXTRA_LEVEL, -1);
        int scale = battery.getIntExtra(BatteryManager.EXTRA_SCALE, -1);
        if (level < 0 || scale <= 0) {
            return;
        }
        int percent = Math.round(100f * level / scale);
        int status = battery.getIntExtra(BatteryManager.EXTRA_STATUS, BatteryManager.BATTERY_STATUS_UNKNOWN);
        boolean charging = status == BatteryManager.BATTERY_STATUS_CHARGING
            || status == BatteryManager.BATTERY_STATUS_FULL;
        if (batteryIcon != null) {
            batteryIcon.show(percent, charging);
        }
        setStatusText(statusBattery, percent + "%", TEXT);
    }

    /** The battery's picture: its outline with the charge filled in (green while charging, red when nearly empty). */
    private static final class BatteryIcon extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private int percent = 100;
        private boolean charging;

        BatteryIcon(Context context) {
            super(context);
        }

        void show(int percent, boolean charging) {
            this.percent = Math.max(0, Math.min(100, percent));
            this.charging = charging;
            invalidate();
        }

        @Override
        protected void onDraw(Canvas canvas) {
            float stroke = Math.max(2f, getHeight() / 8f);
            float tip = getWidth() * 0.08f;
            float bodyRight = getWidth() - tip - stroke / 2;
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(stroke);
            paint.setColor(TEXT);
            canvas.drawRoundRect(stroke / 2, stroke / 2, bodyRight, getHeight() - stroke / 2, stroke, stroke, paint);
            paint.setStyle(Paint.Style.FILL);
            canvas.drawRect(bodyRight + stroke / 2, getHeight() * 0.3f, getWidth(), getHeight() * 0.7f, paint);
            paint.setColor(charging ? 0xFF70D08E : percent <= 15 ? 0xFFF27468 : TEXT);
            // The charge, inside the outline with a gap all round
            float inset = stroke * 1.9f;
            float room = bodyRight + stroke / 2 - 2 * inset;
            canvas.drawRect(inset, inset, inset + room * percent / 100f,
                getHeight() - inset, paint);
        }
    }

    /**
     * The list, in the given context (this window's, or the lower screen's): the games and the options in a column
     * that scrolls, over the corner labels.
     */
    private View listScreen(Context context) {
        FrameLayout screen = new FrameLayout(context);
        screen.setBackgroundColor(BACKGROUND);
        listColumn = new LinearLayout(context);
        listColumn.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(context, 24);
        listColumn.setPadding(pad, pad, pad, dp(context, 8));
        ScrollView scroll = new ScrollView(context);
        scroll.setVerticalScrollBarEnabled(false);
        scroll.addView(listColumn);
        FrameLayout.LayoutParams listParams = new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.MATCH_PARENT);
        // The corner labels' strip stays clear of the list
        listParams.bottomMargin = dp(context, PickerLabels.MARGIN_DP * 2 + 30);
        screen.addView(scroll, listParams);

        int margin = dp(context, PickerLabels.MARGIN_DP);
        FrameLayout.LayoutParams brandParams = new FrameLayout.LayoutParams(FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM | Gravity.START);
        brandParams.leftMargin = margin;
        brandParams.bottomMargin = margin;
        screen.addView(PickerLabels.brand(context, font), brandParams);
        versionCorner = new FrameLayout(context);
        FrameLayout.LayoutParams versionParams = new FrameLayout.LayoutParams(FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM | Gravity.END);
        versionParams.rightMargin = margin;
        versionParams.bottomMargin = margin;
        screen.addView(versionCorner, versionParams);
        fillList();
        return screen;
    }

    /** The list's lines for the shown games, then the two options. */
    private void fillList() {
        rows.clear();
        if (listColumn == null) {
            return;
        }
        Context context = listColumn.getContext();
        listColumn.removeAllViews();
        for (Game game : shown) {
            addRow(new Row(game, null, gameButton(context, game), null), rows.isEmpty() ? 0 : 14);
        }
        // The two options side by side under the games
        LinearLayout options = new LinearLayout(context);
        options.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams optionsParams = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT);
        optionsParams.topMargin = dp(context, 22);
        listColumn.addView(options, optionsParams);
        addOption(options, PREF_SHOW_ALL, "Show all games");
        addOption(options, PREF_AUTO_START, "Auto-start last game");
        showOptions();
        showSelection();
    }

    private void addRow(Row row, int gapDp) {
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT);
        params.topMargin = dp(row.view.getContext(), gapDp);
        listColumn.addView(row.view, params);
        addStop(row);
    }

    /** A tap on a line points at it and chooses it, as A does. */
    private void addStop(Row row) {
        int index = rows.size();
        row.view.setOnClickListener(view -> {
            selected = index;
            showSelection();
            activate();
        });
        rows.add(row);
    }

    /** An option: its few words and a switch, in a cell that takes half the list's width. */
    private void addOption(LinearLayout options, String preference, String words) {
        Context context = options.getContext();
        LinearLayout cell = new LinearLayout(context);
        cell.setOrientation(LinearLayout.HORIZONTAL);
        cell.setGravity(Gravity.CENTER_VERTICAL);
        int pad = dp(context, 14);
        cell.setPadding(pad, dp(context, 8), pad, dp(context, 8));
        cell.setBackground(rowBackground(context, OPTION));
        TextView label = new TextView(context);
        label.setText(words);
        label.setTextColor(TEXT);
        label.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        cell.addView(label, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
        // The switch only shows the setting: the whole cell takes the tap, and the D-pad's A
        Switch toggle = new Switch(new ContextThemeWrapper(context, android.R.style.Theme_DeviceDefault));
        toggle.setClickable(false);
        toggle.setFocusable(false);
        int[][] states = {{android.R.attr.state_checked}, {}};
        toggle.setThumbTintList(new ColorStateList(states, new int[] {SWITCH_ON, 0xFFB8BCC6}));
        toggle.setTrackTintList(new ColorStateList(states, new int[] {0x808FD9B6, 0x60B8BCC6}));
        cell.addView(toggle);
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1);
        params.leftMargin = options.getChildCount() == 0 ? 0 : dp(context, 12);
        options.addView(cell, params);
        addStop(new Row(null, preference, cell, toggle));
    }

    private Button gameButton(Context context, Game game) {
        Button button = new Button(context);
        button.setAllCaps(false);
        String title;
        String note;
        if (game.cart == null) {
            title = game.engine.title;
            note = "No game yet: start it to add your ROM";
        } else if (game.official()) {
            title = game.cart.versionTitle();
            note = game.cart.baseVersion().isEmpty() ? "" : "Pokémon " + game.cart.baseVersion() + " Version";
            if (game == opened) {
                note += ", the game itself";
            } else if (!game.hacks.isEmpty() && !showAll()) {
                note += game.hacks.size() == 1 ? ", and a ROM hack of it" : ", and " + game.hacks.size() + " ROM hacks of it";
            }
        } else {
            title = game.cart.versionTitle();
            note = game.cart.versionNote();
        }
        button.setText(note.isEmpty() ? title : title + "\n" + note);
        button.setTextColor(BACKGROUND);
        button.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        int pad = dp(context, 14);
        button.setPadding(pad, pad, pad, pad);
        button.setBackground(rowBackground(context, game.engine.accent));
        button.setFocusable(false);
        return button;
    }

    /** "Activated" marks the D-pad's choice: the lower screen's window never takes focus (the keys stay here). */
    private static StateListDrawable rowBackground(Context context, int color) {
        StateListDrawable states = new StateListDrawable();
        states.addState(new int[] {android.R.attr.state_activated}, rowShape(context, color, true));
        states.addState(new int[] {android.R.attr.state_pressed}, rowShape(context, color, true));
        states.addState(new int[] {}, rowShape(context, color, false));
        return states;
    }

    private static GradientDrawable rowShape(Context context, int color, boolean chosen) {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(color);
        shape.setCornerRadius(dp(context, 14));
        if (chosen) {
            shape.setStroke(dp(context, 4), Color.WHITE);
        }
        return shape;
    }

    private void showOptions() {
        for (Row row : rows) {
            if (row.toggle != null) {
                row.toggle.setChecked(preferences.getBoolean(row.option, false));
            }
        }
    }

    /** Marks the pointed-at line, brings it into view, and shows its game: its version in the corner, its cart in the middle. */
    private void showSelection() {
        if (rows.isEmpty()) {
            return;
        }
        selected = Math.max(0, Math.min(selected, rows.size() - 1));
        for (int i = 0; i < rows.size(); i++) {
            rows.get(i).view.setActivated(i == selected);
        }
        Row row = rows.get(selected);
        row.view.post(() -> row.view.requestRectangleOnScreen(
            new Rect(0, 0, row.view.getWidth(), row.view.getHeight()), false));
        if (row.game != null) {
            pointed = row.game;
            if (cartStage != null) {
                cartStage.choose(selected);
            }
        }
        showStatusName();
        // An option: the game last pointed at stays shown
        if (versionCorner != null) {
            versionCorner.removeAllViews();
            if (pointed != null) {
                versionCorner.addView(PickerLabels.version(versionCorner.getContext(), font, pointed.cart));
            }
        }
    }

    // --- choosing ---------------------------------------------------------------------------------

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        int code = event.getKeyCode();
        boolean down = event.getAction() == KeyEvent.ACTION_DOWN;
        switch (code) {
            case KeyEvent.KEYCODE_DPAD_UP:
            case KeyEvent.KEYCODE_DPAD_LEFT:
            case KeyEvent.KEYCODE_DPAD_DOWN:
            case KeyEvent.KEYCODE_DPAD_RIGHT:
                if (down && !rows.isEmpty()) {
                    // The list runs down the lower screen and the carts across the top one: both ways move along it
                    boolean back = code == KeyEvent.KEYCODE_DPAD_UP || code == KeyEvent.KEYCODE_DPAD_LEFT;
                    selected = (selected + (back ? -1 : 1) + rows.size()) % rows.size();
                    showSelection();
                }
                return true;
            case KeyEvent.KEYCODE_BUTTON_A:
            case KeyEvent.KEYCODE_DPAD_CENTER:
            case KeyEvent.KEYCODE_ENTER:
                if (down && event.getRepeatCount() == 0) {
                    activate();
                }
                return true;
            case KeyEvent.KEYCODE_BUTTON_B:
                if (!down) {
                    if (opened != null) {
                        // Back from a game's hacks to the games
                        Game parent = opened;
                        opened = null;
                        showGames(parent);
                    } else {
                        finish();
                    }
                }
                return true;
            default:
                return super.dispatchKeyEvent(event);
        }
    }

    /** A or a tap on the pointed-at line: an option flips, a game with hacks opens them, any other game starts. */
    private void activate() {
        if (starting || selected < 0 || selected >= rows.size()) {
            return;
        }
        Row row = rows.get(selected);
        if (row.option != null) {
            preferences.edit().putBoolean(row.option, !preferences.getBoolean(row.option, false)).apply();
            if (PREF_SHOW_ALL.equals(row.option)) {
                // The row is filled again around the game last pointed at; the option stays the line pointed at
                showGames(pointed);
                for (int i = 0; i < rows.size(); i++) {
                    selected = PREF_SHOW_ALL.equals(rows.get(i).option) ? i : selected;
                }
                showSelection();
            } else {
                showOptions();
            }
            return;
        }
        Game game = row.game;
        if (opened == null && !showAll() && !game.hacks.isEmpty()) {
            opened = game;
            showGames(game);
            return;
        }
        start(game);
    }

    /**
     * Starts a game on the main display and closes the picker: the game owns both screens now, and closing it goes
     * back to the home screen. The other engine's process is ended first; so is this engine's, unless it is already
     * running this very game (then the game just comes back to the front, where the player left it).
     */
    private void start(Game game) {
        starting = true;
        preferences.edit().putString(PREF_LAST_ENGINE, game.engine.processSuffix).apply();
        boolean ended = false;
        for (Engine other : ENGINES) {
            if (other != game.engine) {
                ended |= endProcess(getPackageName() + other.processSuffix);
            }
        }
        if (game.cart != null) {
            File state = new File(engineFolder(game.engine), "carts.ini");
            boolean running = processId(getPackageName() + game.engine.processSuffix) != -1;
            if (!running || !game.id.equals(cartsValue(state, "Current", ""))) {
                ended |= endProcess(getPackageName() + game.engine.processSuffix);
                chooseCart(state, game.id);
            }
        }
        Intent intent = new Intent(this, game.engine.activity).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        Bundle options = Build.VERSION.SDK_INT >= Build.VERSION_CODES.R
            ? ActivityOptions.makeBasic().setLaunchDisplayId(Display.DEFAULT_DISPLAY).toBundle()
            : null;
        boolean[] launched = {false};
        Runnable launch = () -> {
            if (!launched[0]) {
                launched[0] = true;
                dismissLowerScreen();
                startActivity(intent, options);
                finish();
            }
        };
        if (cartStage != null && resumed) {
            // The cart is pushed into the slot, then the game starts; and it starts anyway if the stage isn't drawing.
            // (The seating also gives a process just ended its moment to be gone.)
            cartStage.seat(launch);
            handler.postDelayed(launch, SEAT_TIMEOUT_MS);
        } else {
            // No carts on screen (one screen, or started without showing the picker)
            handler.postDelayed(launch, ended ? ENDED_PROCESS_MS : 0);
        }
    }

    /** A value of an engine's carts.ini (libntr's sim_carts.cpp writes it: "Key=value" lines), or the fallback. */
    private static String cartsValue(File state, String key, String fallback) {
        try {
            for (String line : Files.readAllLines(state.toPath(), StandardCharsets.UTF_8)) {
                if (line.startsWith(key + "=")) {
                    return line.substring(key.length() + 1).trim();
                }
            }
        } catch (IOException | RuntimeException e) {
            // No file yet: the engine's defaults
        }
        return fallback;
    }

    /**
     * Tells an engine which game to start, in its own carts.ini and its own format (sim_carts.cpp, SaveState): that
     * game, and its "Choose a game" skipped this once, as the player has just chosen here. The engine's "ask every
     * time" setting is kept as it was. The engine must not be running (it would write the file over).
     */
    private static void chooseCart(File state, String id) {
        String ask = cartsValue(state, "AskAtLaunch", "1");
        String text = "[Carts]\nCurrent=" + id + "\nAskAtLaunch=" + ("0".equals(ask) ? "0" : "1")
            + "\nSkipPickerOnce=1\nSoftReset=0\n";
        try (FileOutputStream out = new FileOutputStream(state)) {
            out.write(text.getBytes(StandardCharsets.UTF_8));
        } catch (IOException e) {
            // The engine then starts the game it played last, or asks
            Log.e(TAG, "Could not write " + state + ": " + e);
        }
    }

    /** The process of that name's id, or -1 when it isn't running. */
    private int processId(String processName) {
        ActivityManager manager = getSystemService(ActivityManager.class);
        List<ActivityManager.RunningAppProcessInfo> processes = manager != null ? manager.getRunningAppProcesses() : null;
        if (processes != null) {
            for (ActivityManager.RunningAppProcessInfo info : processes) {
                if (processName.equals(info.processName)) {
                    return info.pid;
                }
            }
        }
        return -1;
    }

    /**
     * Ends an engine's process (the same app, so the same user: Android allows it). Its game is in the background by
     * then, as this picker is in front. True if there was one.
     *
     * TODO(M4/M7): a game that is writing its save when it is ended loses that write. Ask the game to quit, and wait
     * for it, before ending it (merge-apps.md, Risks).
     */
    private boolean endProcess(String processName) {
        int pid = processId(processName);
        if (pid == -1) {
            return false;
        }
        Log.i(TAG, "Ending " + processName + " (pid " + pid + ") before starting another game");
        Process.killProcess(pid);
        return true;
    }

    private static int dp(Context context, int value) {
        return Math.round(value * context.getResources().getDisplayMetrics().density);
    }

    /** The game list on the lower screen. Touchable, never focused: the D-pad and A go to the picker's window. */
    private final class ListPresentation extends Presentation {
        ListPresentation(Context context, Display display) {
            super(context, display);
        }

        @Override
        protected void onCreate(Bundle savedInstanceState) {
            super.onCreate(savedInstanceState);
            Window window = getWindow();
            if (window != null) {
                window.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                        | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL);
            }
            setContentView(listScreen(getContext()));
            SecondaryScreen.fillDisplay(window);
        }
    }
}
