package com.mh4u.port;

import android.app.Activity;
import android.content.Intent;
import android.graphics.drawable.Drawable;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** The front door only. Each port handles its own validation, region and SDL lifecycle. */
public final class RelinkActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        String profile = getIntent().getStringExtra(GameSelectionActivity.EXTRA_PROFILE);
        if ("mh3u".equals(profile) || "mh4u".equals(profile) || "mh4g".equals(profile)) {
            open(profile);
            finish();
            return;
        }

        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(Look.PANEL);
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER);
        int gap = Look.dp(this, 12);
        page.setPadding(gap, gap, gap, gap);
        page.addView(Look.text(this, getString(R.string.app_name), 28, Look.GOLD, true));
        TextView note = Look.text(this, LauncherLocale.text(
                "Choose game\nEach game keeps its own files, mods, saves and settings.",
                "Elige el juego\nCada juego guarda por separado sus archivos, mods, partidas y ajustes."),
                16, Look.CREAM, false);
        note.setGravity(Gravity.CENTER);
        note.setPadding(0, gap, 0, gap);
        page.addView(note);
        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER);
        row.addView(choice("MH3U / MH3G", R.drawable.mh3u, 0xff164656, "mh3u"));
        row.addView(choice("MH4U / MH4G", R.drawable.mh4u, Look.BRONZE, null));
        int width = Math.min(Look.dp(this, 480), getResources().getDisplayMetrics().widthPixels - 2 * gap);
        page.addView(row, width, LinearLayout.LayoutParams.WRAP_CONTENT);
        scroll.addView(page);
        setContentView(scroll);
    }

    private Button choice(String text, int icon, int color, String profile) {
        Button button = Look.button(this, text, true);
        int pad = Look.dp(this, 12), size = Look.dp(this, 72);
        Drawable image = getDrawable(icon);
        image.setBounds(0, 0, size, size);
        button.setCompoundDrawables(null, image, null, null);
        button.setCompoundDrawablePadding(pad);
        button.setPadding(pad, pad, pad, pad);
        button.setBackground(Look.plate(this, color, 10));
        button.setOnFocusChangeListener((v, focused) ->
                v.setBackground(Look.plate(this, focused ? 0xff78522c : color, 10)));
        button.setOnClickListener(v -> open(profile));
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1);
        params.setMargins(pad / 2, 0, pad / 2, 0);
        button.setLayoutParams(params);
        return button;
    }

    private void open(String profile) {
        Intent intent;
        if ("mh3u".equals(profile)) {
            intent = new Intent(this, com.mh3u.port.GameFolderActivity.class);
        } else {
            intent = new Intent(this, GameSelectionActivity.class);
            if (profile != null) intent.putExtra(GameSelectionActivity.EXTRA_PROFILE, profile);
        }
        startActivity(intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
    }
}
