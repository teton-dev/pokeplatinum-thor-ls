package org.pokeplatinum.port;

import android.content.Context;
import android.content.pm.PackageManager;
import android.view.Gravity;
import android.view.View;
import android.widget.LinearLayout;

/**
 * The pickers' corner labels, in the game's font when a game is extracted (GameFont): the app's name with its version
 * number for the bottom-left corner, and the chosen game's version for the bottom-right one, each on one line. The name and the number
 * are the app's own (its label and versionName, set in android/app/build.gradle), never written here.
 */
final class PickerLabels {
    private static final int TEXT = 0xFFECF0F7;
    private static final int TEXT_DIM = 0xFF96A2B4;
    private static final int LARGE_DP = 26;
    private static final int SMALL_DP = 13;

    /** The corner labels' distance from the screen's edges, in dp. */
    static final int MARGIN_DP = 14;

    private PickerLabels() {
    }

    /** "SinjohDS 1.0.0": the app's name, and its version number smaller beside it. */
    static View brand(Context context, GameFont font) {
        String name = context.getApplicationInfo().loadLabel(context.getPackageManager()).toString();
        String version = "";
        try {
            version = context.getPackageManager().getPackageInfo(context.getPackageName(), 0).versionName;
        } catch (PackageManager.NameNotFoundException ignored) {
            // The app's own package is always found
        }
        LinearLayout row = new LinearLayout(context);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.BOTTOM);
        row.addView(GameFont.label(context, font, name, LARGE_DP, TEXT));
        if (version != null && !version.isEmpty()) {
            View number = GameFont.label(context, font, version, SMALL_DP, TEXT_DIM);
            LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(number.getLayoutParams());
            params.leftMargin = dp(context, 8);
            row.addView(number, params);
        }
        return row;
    }

    /**
     * A game's version on one line: its name (GameCart.versionTitle), and the smaller note beside it ("HeartGold
     * Version"; a hack's name, then the version it is a hack of). Empty for no game.
     */
    static View version(Context context, GameFont font, GameCart cart) {
        LinearLayout row = new LinearLayout(context);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.BOTTOM);
        if (cart == null) {
            return row;
        }
        String title = cart.versionTitle();
        if (!title.isEmpty()) {
            row.addView(GameFont.label(context, font, title, LARGE_DP, TEXT));
        }
        String note = cart.versionNote();
        if (!note.isEmpty()) {
            View small = GameFont.label(context, font, note, SMALL_DP, TEXT_DIM);
            LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(small.getLayoutParams());
            params.leftMargin = dp(context, 8);
            row.addView(small, params);
        }
        return row;
    }

    static int dp(Context context, int value) {
        return Math.round(value * context.getResources().getDisplayMetrics().density);
    }
}
