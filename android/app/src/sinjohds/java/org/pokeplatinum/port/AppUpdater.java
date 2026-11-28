package org.pokeplatinum.port;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.os.Build;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Arrays;
import java.util.function.Consumer;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Updates SinjohDS from the newest release of github.com/teton-dev/SinjohDS (docs/thor/dev/releases.md): the release's
 * .apk, downloaded and checked (SHA-256 when the notes give one, package name, a higher version code, the same
 * signing key), then handed to Android's PackageInstaller. Android installs it over this app only when it is signed
 * with the app's key. The check sends nothing but a request for the public release; nothing is downloaded without the
 * player's yes. The prompt shows the release's whatsnew.txt: a few short lines written for players.
 */
final class AppUpdater {
    static final String REPO = "teton-dev/SinjohDS";
    private static final String API = "https://api.github.com/repos/" + REPO + "/releases/latest";
    private static final String DOWNLOAD_PREFIX = "https://github.com/" + REPO + "/releases/download/";
    private static final String ACTION = "app.sinjohds.UPDATE_RESULT";
    private static final long MAX_APK = 300L << 20;
    private static final int MAX_ANSWER = 1 << 20;
    private static final int MAX_WHATS_NEW_FILE = 16 << 10;
    /** What the prompt shows at most. */
    private static final int MAX_NOTES_LINES = 8;
    private static final int MAX_NOTES_CHARS = 600;

    /** The newest release: its tag ("v1.0.1"), APK, the SHA-256 if the notes give one, and what the prompt shows. */
    static final class Release {
        String tag = "";
        String apkUrl;
        String sha256;
        String notes = "";
    }

    private AppUpdater() {
    }

    /** The latest published release (not a draft or pre-release). Blocking: call from a worker thread. */
    static Release fetchLatest() throws IOException {
        Release release = new Release();
        String whatsNewUrl = null;
        String body;
        try {
            JSONObject answer = new JSONObject(httpString(API, MAX_ANSWER));
            release.tag = answer.getString("tag_name");
            body = answer.optString("body", "");
            JSONArray assets = answer.getJSONArray("assets");
            for (int i = 0; i < assets.length(); i++) {
                JSONObject asset = assets.getJSONObject(i);
                String name = asset.getString("name");
                String url = asset.getString("browser_download_url");
                if (!url.startsWith(DOWNLOAD_PREFIX)) {
                    continue;
                }
                if (name.endsWith(".apk") && release.apkUrl == null) {
                    release.apkUrl = url;
                } else if (name.equals("whatsnew.txt") && asset.optLong("size", 0) <= MAX_WHATS_NEW_FILE) {
                    whatsNewUrl = url;
                }
            }
        } catch (JSONException e) {
            throw new IOException("unexpected answer from GitHub");
        }
        if (release.apkUrl == null) {
            throw new IOException("the latest release has no APK");
        }
        Matcher sum = Pattern.compile("(?i)sha-?256\\W{0,6}([0-9a-f]{64})").matcher(body);
        if (sum.find()) {
            release.sha256 = sum.group(1).toLowerCase();
        }
        String notes = "";
        if (whatsNewUrl != null) {
            try {
                notes = httpString(whatsNewUrl, MAX_WHATS_NEW_FILE);
            } catch (IOException e) {
                // The release notes stand in
            }
        }
        release.notes = shorten(notes.trim().isEmpty() ? body : notes);
        return release;
    }

    /** The first few lines, without Markdown headings or blank lines: what fits an update prompt. */
    static String shorten(String notes) {
        StringBuilder out = new StringBuilder();
        int lines = 0;
        for (String raw : notes.split("\n")) {
            String line = raw.trim().replace("**", "").replace("`", "");
            if (line.isEmpty() || line.startsWith("#") || line.toLowerCase().startsWith("sha")) {
                continue;
            }
            if (lines == MAX_NOTES_LINES || out.length() + line.length() > MAX_NOTES_CHARS) {
                out.append("\n...");
                break;
            }
            out.append(lines++ > 0 ? "\n" : "").append(line);
        }
        return out.toString();
    }

    /** Whether tag ("v1.0.1") is a higher version than current ("1.0.0"). A tag without a number is never newer. */
    static boolean isNewer(String tag, String current) {
        int[] a = numbers(tag);
        int[] b = numbers(current);
        if (a == null || b == null) {
            return false;
        }
        for (int i = 0; i < Math.max(a.length, b.length); i++) {
            int x = i < a.length ? a[i] : 0;
            int y = i < b.length ? b[i] : 0;
            if (x != y) {
                return x > y;
            }
        }
        return false;
    }

    private static int[] numbers(String version) {
        Matcher found = Pattern.compile("\\d+(?:\\.\\d+)*").matcher(version == null ? "" : version);
        if (!found.find()) {
            return null;
        }
        String[] parts = found.group().split("\\.");
        int[] out = new int[parts.length];
        try {
            for (int i = 0; i < parts.length; i++) {
                out[i] = Integer.parseInt(parts[i]);
            }
        } catch (NumberFormatException e) {
            return null;
        }
        return out;
    }

    /** Downloads and checks the release's APK; a finished earlier download is used again. Blocking. */
    static File download(Context context, Release release, Consumer<String> progress) throws IOException {
        File folder = new File(context.getCacheDir(), "update");
        if (!folder.isDirectory() && !folder.mkdirs()) {
            throw new IOException("cannot store the download");
        }
        File apk = new File(folder, "SinjohDS-" + release.tag.replaceAll("[^A-Za-z0-9._-]", "_") + ".apk");
        File[] old = folder.listFiles();
        if (old != null) {
            for (File file : old) {
                if (!file.equals(apk)) {
                    //noinspection ResultOfMethodCallIgnored
                    file.delete();
                }
            }
        }
        if (apk.isFile() && verifies(context, apk, release)) {
            return apk;
        }
        File part = new File(folder, apk.getName() + ".part");
        HttpURLConnection connection = open(release.apkUrl, "application/octet-stream");
        long total = connection.getContentLengthLong();
        try (InputStream in = connection.getInputStream(); OutputStream out = new FileOutputStream(part)) {
            byte[] buffer = new byte[1 << 16];
            long got = 0;
            int shown = -1;
            for (int count; (count = in.read(buffer)) > 0; ) {
                got += count;
                if (got > MAX_APK) {
                    throw new IOException("download too large");
                }
                out.write(buffer, 0, count);
                int percent = total > 0 ? (int) (got * 100 / total) : (int) (got >> 20);
                if (percent != shown) {
                    shown = percent;
                    progress.accept(total > 0 ? percent + "%" : percent + " MB");
                }
            }
        } catch (IOException e) {
            //noinspection ResultOfMethodCallIgnored
            part.delete();
            throw e;
        } finally {
            connection.disconnect();
        }
        //noinspection ResultOfMethodCallIgnored
        apk.delete();
        if (!part.renameTo(apk)) {
            throw new IOException("cannot store the download");
        }
        if (!verifies(context, apk, release)) {
            //noinspection ResultOfMethodCallIgnored
            apk.delete();
            throw new IOException("the download failed its checks (checksum, package, version or signature)");
        }
        return apk;
    }

    private static boolean verifies(Context context, File apk, Release release) {
        try {
            if (release.sha256 != null && !release.sha256.equals(sha256(apk))) {
                return false;
            }
            PackageManager packages = context.getPackageManager();
            PackageInfo next = packages.getPackageArchiveInfo(apk.getPath(), PackageManager.GET_SIGNING_CERTIFICATES);
            if (next == null || !context.getPackageName().equals(next.packageName)) {
                return false;
            }
            PackageInfo now = packages.getPackageInfo(context.getPackageName(), PackageManager.GET_SIGNING_CERTIFICATES);
            // Some Android versions give no signers for a file; the installer checks them in any case
            if (next.signingInfo != null && now.signingInfo != null) {
                Signature[] theirs = next.signingInfo.getApkContentsSigners();
                Signature[] ours = now.signingInfo.getApkContentsSigners();
                if (!Arrays.equals(theirs, ours)) {
                    return false;
                }
            }
            return next.getLongVersionCode() > now.getLongVersionCode();
        } catch (IOException | NoSuchAlgorithmException | PackageManager.NameNotFoundException | RuntimeException e) {
            return false;
        }
    }

    private static String sha256(File file) throws IOException, NoSuchAlgorithmException {
        MessageDigest digest = MessageDigest.getInstance("SHA-256");
        try (InputStream in = new FileInputStream(file)) {
            byte[] buffer = new byte[1 << 16];
            for (int count; (count = in.read(buffer)) > 0; ) {
                digest.update(buffer, 0, count);
            }
        }
        StringBuilder text = new StringBuilder();
        for (byte b : digest.digest()) {
            text.append(String.format("%02x", b));
        }
        return text.toString();
    }

    /**
     * Hands the APK to Android's installer, which asks the player to confirm; a successful install ends this app.
     * done gets null once the hand-over succeeded, or why it did not. Blocking: worker thread.
     */
    static void install(Context context, File apk, Consumer<String> done) throws IOException {
        Context app = context.getApplicationContext();
        PackageInstaller installer = app.getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams params =
            new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        params.setAppPackageName(app.getPackageName());
        int id = installer.createSession(params);
        try (PackageInstaller.Session session = installer.openSession(id)) {
            try (OutputStream out = session.openWrite("sinjohds.apk", 0, apk.length());
                 InputStream in = new FileInputStream(apk)) {
                byte[] buffer = new byte[1 << 16];
                for (int count; (count = in.read(buffer)) > 0; ) {
                    out.write(buffer, 0, count);
                }
                session.fsync(out);
            }
            BroadcastReceiver result = new BroadcastReceiver() {
                @Override
                public void onReceive(Context c, Intent intent) {
                    int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
                    if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                        Intent confirm = intent.getParcelableExtra(Intent.EXTRA_INTENT);
                        if (confirm != null) {
                            c.startActivity(confirm.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                        }
                        return;
                    }
                    c.unregisterReceiver(this);
                    done.accept(status == PackageInstaller.STATUS_SUCCESS ? null
                        : String.valueOf(intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE)));
                }
            };
            IntentFilter filter = new IntentFilter(ACTION);
            if (Build.VERSION.SDK_INT >= 33) {
                app.registerReceiver(result, filter, Context.RECEIVER_NOT_EXPORTED);
            } else {
                app.registerReceiver(result, filter);
            }
            int flags = PendingIntent.FLAG_UPDATE_CURRENT
                | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0);
            session.commit(PendingIntent.getBroadcast(app, id,
                new Intent(ACTION).setPackage(app.getPackageName()), flags).getIntentSender());
        } catch (IOException | RuntimeException e) {
            try {
                installer.abandonSession(id);
            } catch (RuntimeException ignored) {
                // Already gone
            }
            throw e instanceof IOException ? (IOException) e : new IOException(e.getMessage());
        }
    }

    private static HttpURLConnection open(String url, String accept) throws IOException {
        HttpURLConnection connection = (HttpURLConnection) new URL(url).openConnection();
        connection.setConnectTimeout(15000);
        connection.setReadTimeout(30000);
        connection.setRequestProperty("User-Agent", "SinjohDS");
        connection.setRequestProperty("Accept", accept);
        int code = connection.getResponseCode();
        if (code != 200) {
            connection.disconnect();
            throw new IOException(code == 403 || code == 429 ? "GitHub is rate limiting this network; try later"
                : code == 404 ? "no release is published yet" : "GitHub answered " + code);
        }
        return connection;
    }

    private static String httpString(String url, int limit) throws IOException {
        HttpURLConnection connection = open(url, "application/vnd.github+json, text/plain, */*");
        try (InputStream in = connection.getInputStream()) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buffer = new byte[1 << 14];
            for (int count; (count = in.read(buffer)) > 0; ) {
                out.write(buffer, 0, count);
                if (out.size() > limit) {
                    throw new IOException("answer too large");
                }
            }
            return new String(out.toByteArray(), StandardCharsets.UTF_8);
        } finally {
            connection.disconnect();
        }
    }
}
