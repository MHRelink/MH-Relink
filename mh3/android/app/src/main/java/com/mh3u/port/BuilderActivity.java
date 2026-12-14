package com.mh3u.port;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Bundle;
import android.os.StatFs;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.style.ForegroundColorSpan;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;

/**
 * "Build the game code on this phone" (Settings, Game folder; or the game folder screen when the library is missing or
 * from another version): the player's own game and update from the chosen folder, and a code mod if they want one,
 * make the game's code library here, with no PC. BuilderService does the work; this screen shows what it uses, what it
 * needs (the download, the space, the time, the heat), and then how it goes, stage by stage, and what to do if it stops.
 * The same screen and texts as MHGU for Android's (for the files each game needs).
 *
 * The idea of building the library on the phone is Klark231's (github.com/klark231/mh4u-builder); this is the port's
 * own implementation of it.
 */
public class BuilderActivity extends Activity {
    static final String EXTRA_FOLDER = "folder";
    /** Started from the game's settings: the game is running and has to start again to load the new library. */
    static final String EXTRA_FROM_GAME = "from_game";
    /** Started from the error screen (a library that doesn't match the game's code): once made, Play starts the game. */
    static final String EXTRA_FROM_ERROR = "from_error";

    private boolean es, zh, fromGame, fromError;
    private File folder, game, update;
    private boolean jpnGame, mixedGames;
    /** Which code mods go in: phone_build.py's option (--game-mods, --user-mods) and its folder, or none. */
    private static final class ModChoice {
        final String label, flag, path;
        ModChoice(String label, String flag, String path) { this.label = label; this.flag = flag; this.path = path; }
    }
    private final List<ModChoice> mods = new ArrayList<>();
    private int mod;  // index in mods
    private LinearLayout stagesBox;
    private TextView summary, status, detail, modRow, rightTitle;
    private ProgressBar bar;
    private Button go, close, free, again;
    private final Runnable refresh = this::show;
    /** While a build runs, the screen is shown again every second: its time goes on even when the build says nothing
     *  for a while (before, the whole screen stood still until the next line, which looked like a build stuck at 10 %). */
    private final android.os.Handler ticker = new android.os.Handler(android.os.Looper.getMainLooper());
    private final Runnable tick = new Runnable() {
        @Override
        public void run() {
            if (BuilderService.job.active()) show();
            ticker.postDelayed(this, 1000);
        }
    };

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        es = Look.es();
        zh = Look.zh();
        fromGame = getIntent().getBooleanExtra(EXTRA_FROM_GAME, false);
        fromError = getIntent().getBooleanExtra(EXTRA_FROM_ERROR, false);
        String path = getIntent().getStringExtra(EXTRA_FOLDER);
        if (path == null && !BuilderService.job.folder.isEmpty()) path = BuilderService.job.folder;  // (from the notification)
        if (path == null) path = BuilderTools.readText(new File(AppHome.home(this), "game_folder.txt"));
        folder = path.isEmpty() ? null : new File(path);
        look();
        build();
        if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED)
            requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, 1);
    }

    @Override
    protected void onResume() {
        super.onResume();
        BuilderService.listen(refresh);
        show();
        ticker.postDelayed(tick, 1000);
    }

    @Override
    protected void onPause() {
        super.onPause();
        BuilderService.unlisten(refresh);
        ticker.removeCallbacks(tick);
    }

    /** The folder's game, update and code mods. */
    private void look() {
        game = update = null;
        jpnGame = mixedGames = false;
        mods.clear();
        if (folder == null) return;
        Dump dump = new Dump(es, zh);
        File[] files = folder.listFiles(File::isFile);
        File usa = null, jpn = null, usaUpdate = null, jpnUpdate = null;
        if (files != null) {
            Arrays.sort(files);
            for (File f : files) {
                String n = f.getName().toLowerCase(Locale.ROOT);
                if (!(n.endsWith(".3ds") || n.endsWith(".cci") || n.endsWith(".cxi") || n.endsWith(".cia"))) continue;
                String kind = dump.describe(f);
                if ("game".equals(kind) && usa == null) usa = f;
                else if ("update".equals(kind) && usaUpdate == null) usaUpdate = f;
                else if ("jpn_update".equals(kind) && jpnUpdate == null) jpnUpdate = f;
                else if ("jpn".equals(kind) && jpn == null) jpn = f;
            }
        }
        jpnGame = usa == null && jpn != null;
        mixedGames = usa != null && jpn != null || jpnGame && usaUpdate != null || !jpnGame && jpnUpdate != null;
        game = usa != null ? usa : jpn;
        update = jpnGame ? jpnUpdate : usaUpdate;
        if (!Game.NEEDS_UPDATE) update = null;  // (a game without an update: its own code is the one built, BuilderService)
        // the code mods the game will run with: the game folder's mods/ (what the app copies to its user folder at the
        // next start; a first build, before anything is copied), or the mods on in the app's user folder (load/mods:
        // those of the folder and those added in Settings, in their order), or none
        File from = new File(folder, "mods");
        List<String> inFolder = codeMods(from);
        if (hasCode(from)) inFolder.add(0, Game.title(jpnGame));
        if (!inFolder.isEmpty())
            mods.add(new ModChoice((tr("los de la carpeta mods/: ", "the folder's mods/: ", "mods/ 文件夹中的代码模组：")) + String.join(", ", inFolder),
                    "--game-mods", from.getAbsolutePath()));
        File user = new File(AppHome.home(this), jpnGame ? "user-jpn" : "user");
        List<String> added = codeMods(new File(user, "load/mods"));
        if (!added.isEmpty())
            mods.add(new ModChoice((tr("los activados en Ajustes: ", "the ones on in Settings: ", "设置中启用的代码模组：")) + String.join(", ", added),
                    "--user-mods", user.getAbsolutePath()));
        mods.add(new ModChoice(tr("ninguno", "none", "无"), null, null));
        mod = 0;  // (a code mod in the folder is what the player plays with: built in by default)
    }

    /** The mods of a mods folder (one folder each) that change the game's code. */
    private static List<String> codeMods(File dir) {
        List<String> out = new ArrayList<>();
        File[] kids = dir.listFiles(File::isDirectory);
        if (kids == null) return out;
        Arrays.sort(kids);
        for (File k : kids)
            if (!k.getName().startsWith(".") && !k.getName().matches("(?i)[0-9a-f]{16}") && hasCode(k)) out.add(k.getName());
        return out;
    }

    /** A mod folder (a title folder in it, or exefs) with a code patch or a whole code.bin. */
    private static boolean hasCode(File dir) {
        List<File> roots = new ArrayList<>();
        roots.add(dir);
        for (String t : new String[] {"0004000000126300", "0004000E00126300", "0004000e00126300", "0004000000126100", "0004000E00126100", "0004000000048100"})
            roots.add(new File(dir, t));
        for (File r : roots)
            for (String f : new String[] {"exefs/code.ips", "exefs/code.bps", "exefs/code.bin", "code.ips", "code.bps", "code.bin"})
                if (new File(r, f).isFile()) return true;
        return false;
    }

    // ---- the screen
    private void build() {
        int pad = Look.dp(this, 14);
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setPadding(pad * 2, Look.dp(this, 8), pad * 2, Look.dp(this, 6));
        TextView title = Look.text(this, tr("CREAR EL CÓDIGO DEL JUEGO", "BUILD THE GAME CODE", "生成游戏代码"), 20, Look.GOLD, true);
        title.setGravity(Gravity.CENTER);
        page.addView(title);
        TextView intro = Look.text(this, tr("El código del juego se crea una vez, en este teléfono, desde tu propia copia. No se envía nada a ningún lado.", "The game's code is made once, on this phone, from your own copy. Nothing is sent anywhere.", "从你自己的游戏副本在本机生成一次游戏代码，不会上传任何内容。"), 14, Look.TEXT, false);
        intro.setGravity(Gravity.CENTER);
        intro.setPadding(0, Look.dp(this, 2), 0, Look.dp(this, 8));
        page.addView(intro);

        LinearLayout columns = new LinearLayout(this);
        columns.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout left = panel(tr("QUÉ USA", "WHAT IT USES", "所用文件"));
        summary = Look.text(this, "", 13, Look.TEXT, false);
        summary.setLineSpacing(Look.dp(this, 2), 1);
        left.addView(summary);
        modRow = Look.text(this, "", 13, Look.TEXT, false);
        modRow.setPadding(0, Look.dp(this, 6), 0, 0);
        left.addView(modRow);
        Button modButton = Look.button(this, tr("Cambiar los mods de código", "Change the code mods", "更改代码模组"), false);
        modButton.setOnClickListener(v -> {
            if (BuilderService.busy()) return;
            mod = (mod + 1) % mods.size();
            show();
        });
        LinearLayout.LayoutParams mb = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, Look.dp(this, 38));
        mb.setMargins(0, Look.dp(this, 6), 0, 0);
        left.addView(modButton, mb);
        modButton.setVisibility(mods.size() < 2 ? View.GONE : View.VISIBLE);
        // Start over: a build that was cut, cancelled or failed leaves its work folder and the record it goes on from
        // (inputs.txt); this deletes them, so the next build starts from the beginning (the tools stay unless chosen)
        again = Look.button(this, tr("Empezar de cero", "Start over", "从头开始"), false);
        again.setOnClickListener(v -> {
            if (BuilderService.busy()) return;
            long size = BuilderService.halfDoneSize(this), tools = Math.max(0, BuilderTools.used(this) - size);
            Look.notice(this, tr("¿EMPEZAR DE CERO?", "START OVER?", "要从头开始吗？"), zh
                            ? "将删除未完成构建留下的文件（" + mb(size) + "）和续建记录，下次生成会从头开始。\n\n已下载的工具（" + mb(tools)
                              + "）默认保留，除非你选择一并删除。游戏文件夹中已生成的代码库不会受影响。"
                            : es ? "Se borra lo que dejó la creación sin terminar (" + mb(size) + "): sus archivos de trabajo y el registro "
                                    + "desde donde seguía. La próxima vez que toques Crear, empieza desde el principio.\n\nLas herramientas "
                                    + "descargadas (" + mb(tools) + ") quedan, salvo que elijas borrarlas también. La librería que ya está "
                                    + "en tu carpeta no se toca."
                            : "What the unfinished build left (" + mb(size) + ") is deleted: its work files and the record it went on "
                                    + "from. The next time you tap Build, it starts from the beginning.\n\nThe downloaded tools (" + mb(tools)
                                    + ") stay, unless you choose to delete them too. The library already in your folder is not touched.",
                    new Look.Choice(tr("Empezar de cero", "Start over", "从头开始"), true, () -> clear(false)),
                    new Look.Choice(tr("Empezar de cero y borrar las herramientas", "Start over and delete the tools", "从头开始并删除工具"), false,
                            () -> clear(true)),
                    new Look.Choice(tr("Cancelar", "Cancel", "取消"), false, null));
        });
        LinearLayout.LayoutParams ab = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, Look.dp(this, 38));
        ab.setMargins(0, Look.dp(this, 6), 0, 0);
        left.addView(again, ab);
        // (the tools stay for the next build: this gives their space back; a later build downloads them again)
        free = Look.button(this, "", false);
        free.setOnClickListener(v -> {
            if (BuilderService.busy()) return;
            long size = BuilderTools.used(this);
            Look.notice(this, tr("BORRAR LAS HERRAMIENTAS", "DELETE THE TOOLS", "删除工具"), zh
                            ? "将删除构建工具及未完成构建留下的文件（" + mb(size) + "）。已生成并放在游戏文件夹中的代码库不会删除；再次生成时会重新下载工具。"
                            : es ? "Se borran las herramientas y lo que haya quedado de una creación (" + mb(size) + "). La librería que "
                                    + "ya creaste queda en tu carpeta. Si vuelves a crearla, se descargan otra vez."
                            : "The tools and anything left from a build are deleted (" + mb(size) + "). The library you already "
                                    + "made stays in your folder. If you build it again, they are downloaded again.",
                    new Look.Choice(tr("Borrar", "Delete", "删除"), true, () -> clear(true)),
                    new Look.Choice(tr("Cancelar", "Cancel", "取消"), false, null));
        });
        LinearLayout.LayoutParams fb = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, Look.dp(this, 38));
        fb.setMargins(0, Look.dp(this, 6), 0, 0);
        left.addView(free, fb);
        columns.addView(left, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));

        // (the right panel: what a build needs, before the first one; then its stages and how it goes, or why it stopped)
        LinearLayout right = panel("");
        rightTitle = (TextView) right.getChildAt(0);
        stagesBox = new LinearLayout(this);
        stagesBox.setOrientation(LinearLayout.VERTICAL);
        right.addView(stagesBox);
        detail = Look.text(this, "", 13, Look.TEXT, false);
        detail.setPadding(0, Look.dp(this, 6), 0, 0);
        detail.setLineSpacing(Look.dp(this, 2), 1);
        right.addView(detail);
        LinearLayout.LayoutParams gap = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1);
        gap.setMargins(Look.dp(this, 10), 0, 0, 0);
        columns.addView(right, gap);
        page.addView(columns);

        ScrollView scroll = new ScrollView(this);
        scroll.addView(page);
        LinearLayout whole = new LinearLayout(this);
        whole.setOrientation(LinearLayout.VERTICAL);
        whole.setBackgroundColor(Look.PAGE);
        whole.addView(scroll, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1));

        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(100);
        bar.setProgressTintList(android.content.res.ColorStateList.valueOf(Look.GOLD));
        bar.setProgressBackgroundTintList(android.content.res.ColorStateList.valueOf(Look.BUTTON));
        LinearLayout.LayoutParams bp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, Look.dp(this, 10));
        bp.setMargins(pad * 2, Look.dp(this, 4), pad * 2, 0);
        whole.addView(bar, bp);
        status = Look.text(this, "", 14, Look.GOLD, false);
        status.setGravity(Gravity.CENTER);
        status.setPadding(pad * 2, Look.dp(this, 4), pad * 2, Look.dp(this, 6));
        whole.addView(status);

        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER);
        go = Look.button(this, "", true);
        go.setOnClickListener(v -> press());
        LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, Look.dp(this, 46));
        size.setMargins(Look.dp(this, 8), 0, Look.dp(this, 8), 0);
        row.addView(go, size);
        close = Look.button(this, "", false);
        close.setOnClickListener(v -> leave());
        row.addView(close, new LinearLayout.LayoutParams(size));
        row.setPadding(0, 0, 0, Look.dp(this, 10));
        whole.addView(row);
        whole.setOnApplyWindowInsetsListener((v, insets) -> {
            v.setPadding(insets.getSystemWindowInsetLeft(), insets.getSystemWindowInsetTop(), insets.getSystemWindowInsetRight(),
                    insets.getSystemWindowInsetBottom());
            return insets;
        });
        setContentView(whole);
        go.requestFocus();
    }

    private LinearLayout panel(String head) {
        LinearLayout p = new LinearLayout(this);
        p.setOrientation(LinearLayout.VERTICAL);
        p.setBackground(Look.plate(this, Look.PANEL, 6));
        int pad = Look.dp(this, 12);
        p.setPadding(pad, Look.dp(this, 8), pad, Look.dp(this, 10));
        p.addView(Look.text(this, head, 13, Look.GOLD, true));
        return p;
    }

    private static String mb(long bytes) { return (bytes >> 20) + " MB"; }

    /**
     * Start over (tools: and Delete the tools): BuilderService.startOver on a thread of its own (thousands of files: not
     * on the main thread), never while a run or its thread is going; meanwhile no run starts (BuilderService.clearing)
     * and this screen's buttons wait. Then the screen is as before any build: Build, not Go on, and no stages.
     */
    private void clear(boolean tools) {
        if (BuilderService.busy()) return;
        BuilderService.clearing = true;
        show();
        final android.content.Context app = getApplicationContext();
        final String dest = folder != null ? folder.getAbsolutePath() : BuilderService.job.folder;
        new Thread(() -> {
            try {
                BuilderService.startOver(app, dest, tools);
            } finally {
                BuilderService.clearing = false;
                BuilderService.forget(app);  // (and the screen shown again, on the main thread)
            }
        }, "builder-clear").start();
    }

    private long free() {
        try {
            return new StatFs(AppHome.privateRoot(this).getAbsolutePath()).getAvailableBytes();
        } catch (Exception e) {
            return Long.MAX_VALUE;
        }
    }

    /** The space a run needs now: the tools still missing, the work folder (it shrinks to nothing after a run). */
    private long needed() {
        long work = BuilderService.work(this).exists() ? BuilderTools.sizeOf(BuilderService.work(this)) : 0;
        return BuilderTools.toInstall(this) + Math.max(0, (850L << 20) - work);
    }

    private void show() {
        BuilderService.Job j = BuilderService.job;
        boolean active = j.active();
        // what it uses
        SpannableStringBuilder s = new SpannableStringBuilder();
        line(s, tr("Carpeta: ", "Folder: ", "文件夹："), folder == null ? (tr("ninguna elegida", "none chosen", "未选择")) : folder.getAbsolutePath(), folder != null);
        line(s, tr("Juego: ", "Game: ", "游戏："), game == null ? (tr("no está (.3ds o .cci)", "missing (.3ds or .cci)", "缺少（.3ds 或 .cci）")) : game.getName(), game != null);
        if (Game.NEEDS_UPDATE)
            line(s, tr("Actualización: ", "Update: ", "更新："), update == null ? (tr("no está (.cia 1.3.0)", "missing (1.3.0 .cia)", "缺少（1.3.0 .cia）")) : update.getName(), update != null);
        line(s, tr("Crea: ", "Makes: ", "\u751f\u6210\uff1a"), Game.library(jpnGame) + tr(" (+ .id), en la carpeta", " (+ .id), in the folder", "\uff08\u542b .id \u6587\u4ef6\uff09\uff0c\u4f4d\u4e8e\u6b64\u6587\u4ef6\u5939"), true);
        summary.setText(s);
        modRow.setText(mods.size() < 2 ? (tr("Mods de código: ninguno en la carpeta (el de una sola pantalla va en mods/)", "Code mods: none in the folder (the single-screen mod goes in mods/)", "代码模组：文件夹中没有（单屏模组请放入 mods/）"))
                                       : (tr("Mods de código: ", "Code mods: ", "代码模组：")) + mods.get(mod).label);

        // the stages (once a build ran: before, the panel says what one needs)
        String interruptedRun = BuilderService.interrupted(this);
        boolean showStages = !j.status.equals("idle") || interruptedRun != null;
        rightTitle.setText(showStages ? (tr("CÓMO VA", "HOW IT GOES", "构建进度")) : (tr("QUÉ HACE FALTA", "WHAT IT NEEDS", "所需条件")));
        stagesBox.setVisibility(showStages ? View.VISIBLE : View.GONE);
        stagesBox.removeAllViews();
        int at = Arrays.asList(BuilderService.STAGES).indexOf(j.stage);
        boolean ran = !j.status.equals("idle");
        for (int i = 0; i < BuilderService.STAGES.length; i++) {
            String name = BuilderService.STAGES[i];
            String mark;
            int color;
            if (!ran) { mark = "·"; color = Look.TEXT; }
            else if (j.status.equals("done") || i < at) { mark = "✓"; color = Look.GOLD; }
            else if (i == at && active) { mark = "▶"; color = Look.GOLD; }
            else if (i == at && j.status.equals("failed")) { mark = "✗"; color = Look.ALERT; }
            else { mark = "·"; color = Look.TEXT; }
            TextView t = Look.text(this, mark + "  " + BuilderText.stage(name, es, zh)
                    + (name.equals("tools") && BuilderTools.toDownload(this) == 0 && (!ran || i < at) ? (tr(" (ya están)", " (already here)", "（已就绪）")) : ""),
                    13, color, i == at && active);
            t.setPadding(0, Look.dp(this, 3), 0, 0);
            stagesBox.addView(t);
        }

        // below: what it needs, or how it is going, or why it stopped
        long elapsed = System.currentTimeMillis() - j.started;
        String interrupted = BuilderService.interrupted(this);
        if (active) {
            detail.setTextColor(Look.TEXT);
            detail.setText((tr("Tiempo: ", "Time: ", "用时：")) + BuilderText.minutes(elapsed, es, zh) + eta(j)
                    + (tr("\nSigue aunque apagues la pantalla o uses otra app. Deja el teléfono cargando.", "\nIt goes on with the screen off or in another app. Keep the phone charging.", "\n熄屏或切换到其他应用时也会继续。请保持手机充电。")));
        } else if (j.status.equals("failed")) {
            detail.setTextColor(Look.ALERT);
            detail.setText(BuilderText.failure(j.errorStage, j.errorText, es, zh)
                    + (zh || j.errorText.isEmpty() ? "" : "\n\n" + tr("Detalle: ", "Details: ", "详细信息：") + j.errorText));
        } else if (j.status.equals("done")) {
            detail.setTextColor(Look.TEXT);
            detail.setText((tr("Listo en ", "Done in ", "已完成，用时 ")) + BuilderText.minutes(elapsed, es, zh) + ". " + (tr("La librería quedó en tu carpeta, junto al juego. Si cambias el mod de código, créala de nuevo.", "The library is in your folder, beside the game. If you change the code mod, build it again.", "代码库已放入游戏文件夹，与游戏文件并列。若更改代码模组，请重新生成。")));
        } else {
            long dl = BuilderTools.toDownload(this), need = needed(), free = free();
            StringBuilder t = new StringBuilder();
            if (interrupted != null) t.append(zh ? "• 上次构建已中断，重试时会从中断处继续。\n\n"
                    : es ? "• La última creación se interrumpió: sigue desde donde quedó.\n\n"
                    : "• The last build was interrupted: it goes on from where it stopped.\n\n");
            t.append(dl > 0 ? (zh ? "• 首次构建会下载约 " + mb(dl) + " 的工具：Python（python.org）和 Zig（PyPI），均为自由软件；不会下载游戏文件。\n"
                    : es ? "• La primera vez descarga las herramientas, unos " + mb(dl) + ": Python (python.org) y Zig (PyPI), "
                            + "software libre. Nunca descarga nada del juego.\n"
                    : "• The first time it downloads the tools, about " + mb(dl) + ": Python (python.org) and Zig (PyPI), "
                            + "free software. It never downloads anything of the game.\n")
                    : (zh ? "• 构建工具已在手机上。\n" : tr("• Las herramientas ya están en el teléfono.\n", "• The tools are already on the phone.\n", "• 构建工具已在手机上。\n")));
            t.append(zh ? "• 空间：构建期间需要 " + mb(need) + " 可用空间（当前 " + mb(free) + "）。完成后会删除临时文件，保留工具（" + mb(BuilderTools.INSTALLED_SIZE) + "）。\n"
                    : es ? "• Espacio: hacen falta " + mb(need) + " libres mientras se crea (hay " + mb(free) + "). Al terminar se "
                            + "borra lo temporal y quedan las herramientas (" + mb(BuilderTools.INSTALLED_SIZE) + ").\n"
                    : "• Space: it needs " + mb(need) + " free while it builds (there are " + mb(free) + "). When it ends the "
                            + "temporary files go and the tools stay (" + mb(BuilderTools.INSTALLED_SIZE) + ").\n");
            t.append(zh ? "• 耗时：视手机性能约需 15 分钟至 2 小时。熄屏时也会继续；若中断，可从上次进度继续。\n"
                    : es ? "• Tiempo: de 15 minutos a 2 horas según el teléfono. Sigue con la pantalla apagada y, si se corta, sigue "
                            + "desde donde quedó.\n"
                    : "• Time: 15 minutes to 2 hours depending on the phone. It goes on with the screen off and, if it is cut, it "
                            + "goes on from where it stopped.\n");
            t.append(zh ? "• 手机可能发热：请连接充电器；条件允许时取下保护壳。温度偏高时会降低速度，过热时会自动暂停，冷却后继续。"
                    : es ? "• El teléfono se calienta: déjalo cargando, sin funda si puedes. Caliente, va más despacio; muy caliente, "
                            + "se pausa solo hasta que se enfría."
                    : "• The phone gets warm: keep it charging, out of its case if you can. Warm, it goes slower; too hot, it "
                            + "pauses by itself until it cools down.");
            detail.setTextColor(Look.TEXT);
            detail.setText(t);
        }

        boolean clearing = BuilderService.clearing;
        int percent = j.status.equals("done") ? 100 : ran ? BuilderText.percent(j) : 0;
        bar.setIndeterminate(active && percent < 0);
        bar.setProgress(Math.max(0, percent));
        bar.setVisibility(ran ? View.VISIBLE : View.INVISIBLE);
        status.setTextColor(j.status.equals("failed") && !clearing ? Look.ALERT : Look.GOLD);
        status.setText(clearing ? (tr("Borrando…", "Deleting…", "正在删除…"))
                : active ? BuilderText.status(j, es, zh) + (percent >= 0 ? "  (" + percent + " %)" : "")
                : j.status.equals("failed") ? (tr("Se detuvo en: ", "Stopped at: ", "停止于：")) + BuilderText.stage(j.stage, es, zh)
                : j.status.equals("cancelled") ? (tr("Cancelada. Puedes seguir cuando quieras.", "Cancelled. You can go on whenever you like.", "已取消，可随时继续。"))
                : j.status.equals("done") ? (tr("El código del juego está listo.", "The game code is ready.", "游戏代码已就绪。"))
                : missing());

        boolean ready = folder != null && game != null && !mixedGames && (update != null || !Game.NEEDS_UPDATE);
        if (active) {
            go.setText(tr("Cancelar", "Cancel", "取消"));
            go.setEnabled(true);
        } else if (j.status.equals("done")) {
            go.setText(fromGame ? (tr("Reiniciar el juego", "Restart the game", "重新启动游戏")) : (tr("Jugar", "Play", "进入游戏")));
            go.setEnabled(true);
        } else {
            go.setText(j.status.equals("failed") || j.status.equals("cancelled") || interrupted != null
                    ? (tr("Seguir", "Go on", "继续")) : (tr("Crear", "Build", "生成")));
            go.setEnabled(ready);
        }
        if (clearing) go.setEnabled(false);
        close.setText(active ? (tr("Ocultar", "Hide", "隐藏")) : (tr("Volver", "Back", "返回")));
        boolean busy = BuilderService.busy();
        long used = busy ? 0 : BuilderTools.used(this);
        free.setText((tr("Borrar las herramientas (", "Delete the tools (", "删除工具（")) + mb(used) + ")");
        free.setVisibility(used > (1 << 20) ? View.VISIBLE : View.GONE);
        again.setVisibility(!busy && BuilderService.halfDone(this) ? View.VISIBLE : View.GONE);
    }

    private String tr(String spanish, String english, String chinese) { return zh ? chinese : es ? spanish : english; }

    private String eta(BuilderService.Job j) {
        if (!j.stage.equals("compile") || j.done < 3 || j.total <= j.done) return "";
        long spent = System.currentTimeMillis() - j.stageStarted;
        long left = spent * (j.total - j.done) / j.done;
        return (tr(" · quedan unos ", " · about ", " · 预计还需 ")) + BuilderText.minutes(left, es, zh) + (tr("", " left", ""));
    }

    private String missing() {
        if (mixedGames) return zh ? "\u540c\u4e00\u6587\u4ef6\u5939\u4e2d\u540c\u65f6\u653e\u6709\u7f8e\u7248\u548c\u65e5\u7248\u6e38\u620f\u6587\u4ef6\u3002\u8bf7\u5206\u5f00\u5b58\u653e\uff0c\u6bcf\u4e2a\u6587\u4ef6\u5939\u53ea\u4fdd\u7559\u4e00\u4e2a\u7248\u672c\u3002"
                : es ? "La carpeta contiene las versiones USA y Japon. Separalas y deja solo una por carpeta."
                : "Both USA and Japanese game files are in this folder. Separate them and keep only one version per folder.";
        if (folder == null) return tr("Primero elige la carpeta del juego.", "Choose the game's folder first.", "\u8bf7\u5148\u9009\u62e9\u6e38\u620f\u6587\u4ef6\u5939\u3002");
        if (game == null && !Game.NEEDS_UPDATE)
            return tr("En la carpeta falta el juego (.3ds o .cci).", "The game (.3ds or .cci) is missing from the folder.", "\u6e38\u620f\u6587\u4ef6\u5939\u4e2d\u7f3a\u5c11\u6e38\u620f\u6587\u4ef6\uff08.3ds \u6216 .cci\uff09\u3002");
        if (Game.NEEDS_UPDATE && (game == null || update == null))
            return tr("En la carpeta falta el juego o su actualizaci\u00f3n.", "The game or its update is missing from the folder.", "\u6e38\u620f\u6587\u4ef6\u5939\u4e2d\u7f3a\u5c11\u6e38\u620f\u6587\u4ef6\u6216\u66f4\u65b0\u6587\u4ef6\u3002");
        return tr("Toca Crear para empezar.", "Tap Build to start.", "\u70b9\u51fb\u201c\u751f\u6210\u201d\u5f00\u59cb\u6784\u5efa\u3002");
    }

    private void line(SpannableStringBuilder s, String label, String value, boolean ok) {
        int at = s.length();
        s.append(label);
        s.setSpan(new ForegroundColorSpan(Look.GOLD), at, s.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        at = s.length();
        s.append(value).append("\n");
        s.setSpan(new ForegroundColorSpan(ok ? Look.TEXT : Look.ALERT), at, s.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    }

    private void press() {
        BuilderService.Job j = BuilderService.job;
        if (BuilderService.clearing) return;
        if (j.active()) {
            Look.notice(this, tr("¿CANCELAR?", "CANCEL?", "要取消吗？"), tr("Lo ya hecho se guarda: la próxima vez sigue desde donde quedó.", "What is done is kept: the next time it goes on from where it stopped.", "已完成的部分会保留；下次将从中断处继续。"),
                    new Look.Choice(tr("Cancelar la creación", "Cancel the build", "取消构建"), true,
                            () -> startService(new Intent(this, BuilderService.class).setAction(BuilderService.ACTION_CANCEL))),  // (running: no foreground start needed)
                    new Look.Choice(tr("Seguir creando", "Keep building", "继续构建"), false, null));
            return;
        }
        if (j.status.equals("done")) {
            j.status = "idle";
            if (fromGame) {  // (the game holds the old library: the app starts again, as Import save does)
                startActivity(new Intent(this, PhoenixActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                        .putExtra(PhoenixActivity.EXTRA_PID, android.os.Process.myPid()));
                finish();
                return;
            }
            if (fromError) {  // (the game closed: it starts as from the app's icon, with the new library)
                Intent start = new Intent(this, GameFolderActivity.class);
                startActivity(start.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK));
                finish();
                return;
            }
            setResult(RESULT_OK);
            finish();
            return;
        }
        long need = needed(), free = free();
        if (free < need) {
            Look.notice(this, tr("FALTA ESPACIO", "NOT ENOUGH SPACE", "存储空间不足"), zh
                            ? "构建需要至少 " + mb(need) + " 可用空间，目前有 " + mb(free) + "。请清理空间后重试。"
                            : es ? "Hacen falta " + mb(need) + " libres en el teléfono y hay " + mb(free) + ". Libera espacio y vuelve a intentarlo."
                            : "It needs " + mb(need) + " free on the phone and there are " + mb(free) + ". Free some space and try again.",
                    new Look.Choice(tr("Entendido", "OK", "知道了"), true, null));
            return;
        }
        // (a game without an update: the game itself is what is built; as --game too, its geometry shaders go in)
        Intent run = new Intent(this, BuilderService.class)
                .putExtra(BuilderService.EXTRA_GAME, game.getAbsolutePath())
                .putExtra(BuilderService.EXTRA_UPDATE, (update != null ? update : game).getAbsolutePath())
                .putExtra(BuilderService.EXTRA_DEST, folder.getAbsolutePath());
        ModChoice m = mods.get(mod);
        if (m.flag != null) run.putExtra(BuilderService.EXTRA_MOD_FLAG, m.flag).putExtra(BuilderService.EXTRA_MOD, m.path);
        if (Build.VERSION.SDK_INT >= 26) startForegroundService(run);
        else startService(run);
    }

    private void leave() {
        if (BuilderService.job.status.equals("done") && !fromGame) setResult(RESULT_OK);
        finish();
    }

    @Override
    public void onBackPressed() { leave(); }
}
