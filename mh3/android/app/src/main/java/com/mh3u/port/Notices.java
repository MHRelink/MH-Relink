package com.mh3u.port;

import com.mh4u.port.BuildConfig;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.util.Log;

import java.security.MessageDigest;
import java.util.Locale;

/** The unofficial-build notice before the game starts, once per version. */
final class Notices {
    private static final String TAG = "MH3U";
    static final String REPO = "3u-native";
    // the release key's certificate (android/mh4u.keystore), as the README's Official downloads lists it
    private static final String OFFICIAL = "837BCE4A0404FB5DF2BCC046BE910AD01F87E65298BF755E87559CA2ECF6BED3";  // (MH3U's own key, android/mh3u.keystore)
    private Notices() {}

    private static SharedPreferences prefs(Context c) { return c.getSharedPreferences(BuildConfig.RELINK ? "mh3u-notices" : "notices", Context.MODE_PRIVATE); }

    static String version(Context c) {
        try {
            return c.getPackageManager().getPackageInfo(c.getPackageName(), 0).versionName;
        } catch (PackageManager.NameNotFoundException e) {
            return "";
        }
    }

    /** The APK is signed with khorne-hub's key (any of its signers, as Android lists them). */
    @SuppressWarnings("deprecation")
    static boolean official(Context c) {
        try {
            PackageInfo info = c.getPackageManager().getPackageInfo(c.getPackageName(), PackageManager.GET_SIGNING_CERTIFICATES);
            Signature[] signers = info.signingInfo == null ? null
                    : info.signingInfo.hasMultipleSigners() ? info.signingInfo.getApkContentsSigners()
                    : info.signingInfo.getSigningCertificateHistory();
            if (signers == null) return true;  // (nothing to compare: say nothing)
            MessageDigest sha = MessageDigest.getInstance("SHA-256");
            for (Signature s : signers) {
                StringBuilder hex = new StringBuilder();
                for (byte b : sha.digest(s.toByteArray())) hex.append(String.format(Locale.ROOT, "%02X", b));
                if (hex.toString().equals(OFFICIAL)) return true;
            }
            return false;
        } catch (Exception e) {
            Log.w(TAG, "notices: the signature: " + e);
            return true;
        }
    }

    /**
     * Before the game starts: the notices that are due, one after the other, then `then` (on this thread). With none,
     * `then` runs at once.
     */
    static void beforeGame(Activity a, Runnable then) {
        boolean es = Look.es();
        String mine = version(a);
        SharedPreferences p = prefs(a);
        if (!official(a) && !mine.equals(p.getString("unofficial_seen", null))) {
            p.edit().putString("unofficial_seen", mine).apply();
            Look.notice(a, es ? "ESTA NO ES LA VERSIÓN OFICIAL" : "THIS IS NOT THE OFFICIAL VERSION",
                    es ? "Esta copia no está firmada por khorne-hub, así que no es la versión oficial: alguien la cambió o la "
                         + "volvió a firmar. Las versiones oficiales están solo en github.com/khorne-hub/" + REPO + "."
                       : "This copy isn't signed by khorne-hub, so it isn't the official version: someone changed it or signed "
                         + "it again. The official versions are only at github.com/khorne-hub/" + REPO + ".",
                    new Look.Choice(es ? "Continuar" : "Continue", true, then));
            return;
        }
        then.run();
    }

}
