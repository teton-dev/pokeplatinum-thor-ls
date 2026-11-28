package org.pokeplatinum.port;

import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.provider.Settings;
import android.util.Log;

import java.io.File;
import java.io.IOException;

/** The update prompt: the new version, its short "what's new", and Update / Later / Skip. */
final class UpdatePage implements PickerPage {
    private static final String TAG = "SinjohDS";

    private final LauncherActivity launcher;
    private final AppUpdater.Release release;
    private final String current;
    /** The download or install under way, or null. */
    private String busy;
    private String message = "";

    UpdatePage(LauncherActivity launcher, AppUpdater.Release release, String current) {
        this.launcher = launcher;
        this.release = release;
        this.current = current;
    }

    @Override
    public void fill(PickerPage.Lines list) {
        list.heading("Update " + release.tag + " is available");
        if (busy != null) {
            list.text(busy);
            return;
        }
        list.text("You have " + current + ". Games and saves are kept.");
        if (!release.notes.isEmpty()) {
            list.text(release.notes);
        }
        if (launcher.gameRunning()) {
            list.text("A game is running: save in it first, installing closes it.");
        }
        if (!message.isEmpty()) {
            list.text(message);
        }
        list.button("Update now", 0xFF2E7D32, true, this::start);
        list.button("Later", 0, true, launcher::closePage);
        list.button("Skip this version", 0, true, () -> {
            launcher.skipUpdate(release.tag);
            launcher.closePage();
        });
    }

    @Override
    public boolean back() {
        return busy == null;
    }

    private void start() {
        if (!launcher.getPackageManager().canRequestPackageInstalls()) {
            message = "Allow SinjohDS to install apps on the next screen, come back, and choose Update again.";
            launcher.refresh();
            launcher.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                Uri.parse("package:" + launcher.getPackageName())));
            return;
        }
        say("Downloading " + release.tag + "...");
        Context context = launcher.getApplicationContext();
        new Thread(() -> {
            try {
                File apk = AppUpdater.download(context, release,
                    done -> launcher.runOnUiThread(() -> say("Downloading " + release.tag + "... " + done)));
                launcher.runOnUiThread(() -> say("Installing: confirm in Android's prompt. SinjohDS then closes."));
                AppUpdater.install(context, apk, problem -> launcher.runOnUiThread(() -> {
                    if (problem != null) {
                        failed(problem);
                    }
                }));
            } catch (IOException | RuntimeException e) {
                Log.e(TAG, "Update failed", e);
                launcher.runOnUiThread(() -> failed(String.valueOf(e.getMessage())));
            }
        }, "Update").start();
    }

    private void say(String words) {
        busy = words;
        launcher.refresh();
    }

    private void failed(String why) {
        busy = null;
        message = "Update failed: " + why;
        launcher.refresh();
    }
}
