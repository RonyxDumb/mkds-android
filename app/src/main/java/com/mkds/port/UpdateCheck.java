package com.mkds.port;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;

import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;

/**
 * Looks for a newer version of the app among the GitHub releases of the project, once per launch, in the background.
 * The answer goes to whoever asked for it with whenAvailable (the language screen shows a button); without a network
 * nothing happens.
 */
final class UpdateCheck {
    private static final String LATEST = "https://api.github.com/repos/RonyxDumb/mkds-android/releases/latest";

    interface Listener {
        void onUpdate(String version, String url);
    }

    private static boolean sStarted, sDone, sNewBuild;
    private static String sVersion, sUrl; // a newer release, or null
    private static Listener sListener;
    private static final Handler sMain = new Handler(Looper.getMainLooper());

    static void start(Activity activity) {
        if (sStarted) return;
        sStarted = true;
        final String current = currentVersion(activity);
        Thread t = new Thread(() -> {
            String tag = null, url = null;
            try {
                HttpURLConnection c = (HttpURLConnection) new URL(LATEST).openConnection();
                c.setConnectTimeout(5000);
                c.setReadTimeout(5000);
                c.setRequestProperty("Accept", "application/vnd.github+json");
                c.setRequestProperty("User-Agent", "mkds-android");
                if (c.getResponseCode() == 200) {
                    String json;
                    try (InputStream in = c.getInputStream()) {
                        json = new String(readAll(in), "UTF-8");
                    }
                    tag = jsonString(json, "tag_name");
                    url = jsonString(json, "html_url");
                    // A new build of this version (small fixes) counts too: "0.54 build 94".
                    if (tag != null && !newer(tag, current) && !newer(current, tag)) {
                        String build = null;
                        for (String u : jsonStrings(json, "browser_download_url")) {
                            if (u.endsWith("/version.json")) {
                                String v = get(u);
                                if (v != null) build = jsonNumber(v, "build");
                            }
                        }
                        if (build != null && Integer.parseInt(build) > BuildConfig.VERSION_CODE) {
                            tag = tag + " build " + build;
                            sNewBuild = true;
                        }
                    }
                }
                c.disconnect();
            } catch (Exception e) {
                // no network: no answer
            }
            final String found = tag != null && (sNewBuild || newer(tag, current)) ? tag : null, page = url;
            sMain.post(() -> {
                sDone = true;
                sVersion = found;
                sUrl = page;
                if (found != null && sListener != null) sListener.onUpdate(sVersion, sUrl);
            });
        }, "update-check");
        t.setDaemon(true);
        t.start();
    }

    /** Calls listener (on the main thread) when a newer version is known, now or once the check is done. */
    static void whenAvailable(Activity activity, Listener listener) {
        sListener = listener;
        if (sDone && sVersion != null) listener.onUpdate(sVersion, sUrl);
    }

    // "Look for updates" (the title menu's button, the Options row): asks GitHub now and says what it found, a new
    // version (0.54 > 0.55), a new build of this version (build 93 > 94, as the release's version.json gives it) or
    // none, with a button that downloads the APK. language: 0 English .. 4 Spanish.
    private static final String[][] TEXTS = {
        {"Looking for updates…", "Recherche de mises à jour…", "Suche nach Updates…", "Ricerca aggiornamenti…",
            "Buscando actualizaciones…"},
        {"New version available", "Nouvelle version disponible", "Neue Version verfügbar",
            "Nuova versione disponibile", "Nueva versión disponible"},
        {"New build available", "Nouvelle build disponible", "Neuer Build verfügbar", "Nuova build disponibile",
            "Nueva build disponible"},
        {"No update available", "Aucune mise à jour", "Kein Update verfügbar", "Nessun aggiornamento disponibile",
            "No hay actualizaciones"},
        {"Small fixes and improvements to this version.", "Petites corrections et améliorations de cette version.",
            "Kleine Korrekturen und Verbesserungen dieser Version.",
            "Piccole correzioni e miglioramenti di questa versione.",
            "Pequeñas correcciones y mejoras de esta versión."},
        {"Download", "Télécharger", "Herunterladen", "Scarica", "Descargar"},
        {"What's new", "Nouveautés", "Neuigkeiten", "Novità", "Novedades"},
        {"Close", "Fermer", "Schließen", "Chiudi", "Cerrar"},
        {"Could not reach GitHub. Check the connection.", "Impossible de joindre GitHub. Vérifiez la connexion.",
            "GitHub nicht erreichbar. Verbindung prüfen.", "Impossibile raggiungere GitHub. Controlla la connessione.",
            "No se pudo conectar con GitHub. Revisa la conexión."},
        {"Installed", "Installée", "Installiert", "Installata", "Instalada"},
        {"Latest", "Dernière", "Neueste", "Ultima", "Última"},
    };

    private static boolean sChecking;

    static void checkNow(final Activity activity, int language) {
        if (sChecking) return;
        sChecking = true;
        final int lang = language >= 0 && language < 5 ? language : 0;
        final String current = currentVersion(activity);
        final int currentBuild = BuildConfig.VERSION_CODE;
        final String currentCommit = BuildConfig.GIT_COMMIT;
        android.widget.Toast.makeText(activity, TEXTS[0][lang], android.widget.Toast.LENGTH_SHORT).show();
        Thread t = new Thread(() -> {
            String tag = null, page = null, apk = null, versionJson = null;
            int build = -1;
            String commit = "";
            try {
                String json = get(LATEST);
                if (json != null) {
                    tag = jsonString(json, "tag_name");
                    page = jsonString(json, "html_url");
                    for (String url : jsonStrings(json, "browser_download_url")) {
                        if (url.endsWith(".apk") && apk == null) apk = url;
                        if (url.endsWith("/version.json")) versionJson = url;
                    }
                    if (versionJson != null) {
                        String v = get(versionJson);
                        if (v != null) {
                            String b = jsonNumber(v, "build");
                            if (b != null) build = Integer.parseInt(b);
                            String c = jsonString(v, "commit");
                            if (c != null) commit = c;
                        }
                    }
                }
            } catch (Exception e) {
                tag = null;
            }
            final String fTag = tag, fPage = page, fApk = apk, fCommit = commit;
            final int fBuild = build;
            sMain.post(() -> {
                sChecking = false;
                if (activity.isFinishing()) return;
                showResult(activity, lang, current, currentBuild, currentCommit, fTag, fBuild, fCommit, fPage, fApk);
            });
        }, "update-check-now");
        t.setDaemon(true);
        t.start();
    }

    private static void showResult(Activity activity, int lang, String current, int currentBuild,
            String currentCommit, String tag, int build, String commit, String page, String apk) {
        android.app.AlertDialog.Builder b = new android.app.AlertDialog.Builder(activity);
        String installed = TEXTS[9][lang] + ": " + current + " / Build " + currentBuild
                + (currentCommit.isEmpty() ? "" : " (" + currentCommit + ")");
        if (tag == null) {
            b.setTitle(TEXTS[3][lang]).setMessage(TEXTS[8][lang] + "\n\n" + installed);
        } else {
            String latestVersion = tag.replaceFirst("^v", "");
            String latest = TEXTS[10][lang] + ": " + latestVersion
                    + (build > 0 ? " / Build " + build + (commit.isEmpty() ? "" : " (" + commit + ")") : "");
            boolean newVersion = newer(tag, current);
            boolean newBuild = !newVersion && !newer(current, tag) && build > currentBuild;
            if (newVersion) {
                b.setTitle(TEXTS[1][lang]).setMessage(current + " > " + latestVersion + "\n\n" + installed + "\n" + latest);
            } else if (newBuild) {
                b.setTitle(TEXTS[2][lang]).setMessage("Build " + currentBuild + " > " + build + "\n"
                        + TEXTS[4][lang] + "\n\n" + installed + "\n" + latest);
            } else {
                b.setTitle(TEXTS[3][lang]).setMessage(installed + "\n" + latest);
            }
            if ((newVersion || newBuild) && apk != null) {
                final String url = apk;
                b.setPositiveButton(TEXTS[5][lang], (d, w) -> open(activity, url));
            }
            if (page != null) {
                final String url = page;
                b.setNeutralButton(TEXTS[6][lang], (d, w) -> open(activity, url));
            }
        }
        b.setNegativeButton(TEXTS[7][lang], null);
        try {
            b.show();
        } catch (Exception e) {
            // the activity is going away
        }
    }

    private static String get(String url) throws java.io.IOException {
        HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection();
        try {
            c.setConnectTimeout(8000);
            c.setReadTimeout(8000);
            c.setInstanceFollowRedirects(true);
            c.setRequestProperty("Accept", "application/vnd.github+json");
            c.setRequestProperty("User-Agent", "mkds-android");
            if (c.getResponseCode() != 200) return null;
            try (InputStream in = c.getInputStream()) {
                return new String(readAll(in), "UTF-8");
            }
        } finally {
            c.disconnect();
        }
    }

    // Every string value of key in a JSON text.
    private static java.util.List<String> jsonStrings(String json, String key) {
        java.util.List<String> out = new java.util.ArrayList<>();
        int from = 0;
        while (true) {
            int k = json.indexOf("\"" + key + "\"", from);
            if (k < 0) return out;
            String v = jsonString(json.substring(k), key);
            if (v != null) out.add(v);
            from = k + key.length() + 2;
        }
    }

    // The number value of key in a JSON text.
    private static String jsonNumber(String json, String key) {
        int k = json.indexOf("\"" + key + "\"");
        if (k < 0) return null;
        int i = json.indexOf(':', k) + 1;
        while (i > 0 && i < json.length() && (json.charAt(i) == ' ' || json.charAt(i) == '"')) i++;
        int j = i;
        while (j < json.length() && Character.isDigit(json.charAt(j))) j++;
        return j > i ? json.substring(i, j) : null;
    }

    static void open(Activity activity, String url) {
        try {
            activity.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        } catch (Exception e) {
            // no browser
        }
    }

    private static String currentVersion(Activity activity) {
        try {
            return activity.getPackageManager().getPackageInfo(activity.getPackageName(), 0).versionName;
        } catch (Exception e) {
            return "0";
        }
    }

    // "v0.24" against "0.23": numbers compared part by part.
    static boolean newer(String tag, String current) {
        int[] a = parts(tag), b = parts(current);
        for (int i = 0; i < Math.max(a.length, b.length); i++) {
            int x = i < a.length ? a[i] : 0, y = i < b.length ? b[i] : 0;
            if (x != y) return x > y;
        }
        return false;
    }

    private static int[] parts(String v) {
        String[] p = v.replaceAll("[^0-9.]", "").split("\\.");
        int[] out = new int[p.length];
        for (int i = 0; i < p.length; i++) {
            try {
                out[i] = Integer.parseInt(p[i]);
            } catch (NumberFormatException e) {
                out[i] = 0;
            }
        }
        return out;
    }

    private static byte[] readAll(InputStream in) throws java.io.IOException {
        java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream();
        byte[] buf = new byte[8192];
        int n;
        while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
        return out.toByteArray();
    }

    // The first string value of key in a JSON text (enough for the fields used here).
    private static String jsonString(String json, String key) {
        int k = json.indexOf("\"" + key + "\"");
        if (k < 0) return null;
        int colon = json.indexOf(':', k);
        int q1 = json.indexOf('"', colon + 1);
        int q2 = json.indexOf('"', q1 + 1);
        if (colon < 0 || q1 < 0 || q2 < 0) return null;
        return json.substring(q1 + 1, q2);
    }
}
