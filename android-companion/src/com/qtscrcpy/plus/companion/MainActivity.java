package com.qtscrcpy.plus.companion;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.view.Window;
import android.widget.HorizontalScrollView;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

import java.util.Arrays;

public final class MainActivity extends Activity {

    // QtScrcpy Plus • by xDiego1st Signature Cyber Cyan & Neon Emerald Palette
    private static final int COL_BG = Color.rgb(11, 15, 23);
    private static final int COL_CARD = Color.rgb(19, 26, 40);
    private static final int COL_CARD_BORDER = Color.rgb(36, 50, 74);
    private static final int COL_TILE = Color.rgb(13, 19, 31);
    private static final int COL_TEXT = Color.rgb(241, 245, 249);
    private static final int COL_MUTED = Color.rgb(148, 163, 184);
    private static final int COL_CYAN = Color.rgb(56, 189, 248);
    private static final int COL_EMERALD = Color.rgb(52, 211, 153);
    private static final int COL_AMBER = Color.rgb(251, 191, 36);
    private static final int COL_CRIMSON = Color.rgb(244, 63, 94);
    private static final int COL_BLUE = Color.rgb(14, 165, 233);
    private static final int COL_TEAL = Color.rgb(16, 185, 129);

    private float d;
    private SharedPreferences prefs;
    private boolean isEn = false;

    private TextView connBadge;
    private TextView healthOverlay;
    private TextView healthNotif;
    private TextView healthPort;
    private TextView healthRecoil;

    private TextView metricService;
    private TextView metricDesktop;
    private TextView metricNodes;
    private TextView metricRecoil;

    private View permBanner;
    private TextView toggleServiceBtn;
    private TextView editLayoutBtn;
    private TextView syncNowBtn;

    private SeekBar layoutSeek;
    private TextView layoutOpacityLabel;
    private TextView badgeScaleLabel;
    private TextView cursorOpacityLabel;
    private TextView cursorScaleLabel;

    private TextView[] badgeStyleChips;
    private TextView[] cursorStyleChips;
    private LinearLayout profileStrip;
    private String lastRenderedProfilesKey = "";

    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Runnable statusPoller = new Runnable() {
        @Override
        public void run() {
            refreshUiState();
            handler.postDelayed(this, 650);
        }
    };

    private String t(String idText, String enText) {
        return isEn ? enText : idText;
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        this.d = getResources().getDisplayMetrics().density;
        this.prefs = getSharedPreferences(OverlayService.PREFS_NAME, MODE_PRIVATE);
        this.isEn = "en".equals(prefs.getString(OverlayService.KEY_LANG, "id"));

        Window win = getWindow();
        win.setStatusBarColor(COL_BG);
        win.setNavigationBarColor(COL_BG);

        buildUi();
        requestNotifPermissionIfNeeded();
    }

    @Override
    protected void onResume() {
        super.onResume();
        refreshUiState();
        handler.post(statusPoller);
    }

    @Override
    protected void onPause() {
        super.onPause();
        handler.removeCallbacks(statusPoller);
    }

    private void requestNotifPermissionIfNeeded() {
        if (Build.VERSION.SDK_INT >= 33) {
            if (checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                    != PackageManager.PERMISSION_GRANTED) {
                requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS}, 101);
            }
        }
    }

    private void buildUi() {
        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(COL_BG);
        scroll.setFillViewport(true);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(16);
        root.setPadding(pad, dp(40), pad, dp(28));
        scroll.addView(root);

        // === HERO BRAND CARD ===
        LinearLayout heroCard = new LinearLayout(this);
        heroCard.setOrientation(LinearLayout.VERTICAL);
        heroCard.setPadding(dp(16), dp(14), dp(16), dp(14));
        GradientDrawable heroBg = new GradientDrawable(
                GradientDrawable.Orientation.TL_BR,
                new int[]{Color.rgb(16, 25, 43), Color.rgb(12, 31, 40)}
        );
        heroBg.setCornerRadius(dp(18));
        heroBg.setStroke(dp(1), Color.argb(145, 56, 189, 248));
        heroCard.setBackground(heroBg);

        LinearLayout heroTop = new LinearLayout(this);
        heroTop.setOrientation(LinearLayout.HORIZONTAL);
        heroTop.setGravity(Gravity.CENTER_VERTICAL);

        ImageView iconView = new ImageView(this);
        iconView.setImageResource(R.mipmap.ic_launcher);
        LinearLayout.LayoutParams iconLp = new LinearLayout.LayoutParams(dp(46), dp(46));
        iconLp.rightMargin = dp(12);
        iconView.setLayoutParams(iconLp);
        heroTop.addView(iconView);

        LinearLayout titleBox = new LinearLayout(this);
        titleBox.setOrientation(LinearLayout.VERTICAL);
        titleBox.setLayoutParams(new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f));

        TextView title = new TextView(this);
        title.setText("QtScrcpy Plus");
        title.setTextSize(21f);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setTextColor(COL_TEXT);
        titleBox.addView(title);

        TextView sub = new TextView(this);
        sub.setText("Companion HUD • by xDiego1st • v1.0.0");
        sub.setTextSize(11.5f);
        sub.setTextColor(COL_CYAN);
        sub.setTypeface(Typeface.DEFAULT_BOLD);
        titleBox.addView(sub);
        heroTop.addView(titleBox);

        // Language switch pill (ID / EN)
        TextView langChip = new TextView(this);
        langChip.setText(isEn ? "EN" : "ID");
        langChip.setTextSize(11f);
        langChip.setTypeface(Typeface.DEFAULT_BOLD);
        langChip.setTextColor(COL_TEXT);
        langChip.setPadding(dp(10), dp(5), dp(10), dp(5));
        GradientDrawable langBg = new GradientDrawable();
        langBg.setColor(Color.rgb(22, 34, 54));
        langBg.setCornerRadius(dp(10));
        langBg.setStroke(dp(1), COL_CARD_BORDER);
        langChip.setBackground(langBg);
        langChip.setOnClickListener(v -> {
            isEn = !isEn;
            prefs.edit().putString(OverlayService.KEY_LANG, isEn ? "en" : "id").apply();
            lastRenderedProfilesKey = "";
            buildUi();
            refreshUiState();
        });
        heroTop.addView(langChip);
        heroCard.addView(heroTop);

        // Connection status badge + subtitle row
        LinearLayout heroBottom = new LinearLayout(this);
        heroBottom.setOrientation(LinearLayout.HORIZONTAL);
        heroBottom.setGravity(Gravity.CENTER_VERTICAL);
        heroBottom.setPadding(0, dp(10), 0, 0);

        TextView tagline = new TextView(this);
        tagline.setText(t("Keymap Transparan • Live Editor • Recoil HUD", "Transparent Keymap • Live Editor • Recoil HUD"));
        tagline.setTextSize(11.5f);
        tagline.setTextColor(COL_MUTED);
        tagline.setLayoutParams(new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f));
        heroBottom.addView(tagline);

        connBadge = new TextView(this);
        connBadge.setText("● Waiting");
        connBadge.setTextSize(11f);
        connBadge.setTypeface(Typeface.DEFAULT_BOLD);
        connBadge.setPadding(dp(10), dp(4), dp(10), dp(4));
        heroBottom.addView(connBadge);
        heroCard.addView(heroBottom);

        root.addView(heroCard);

        // === SYSTEM HEALTH STRIP ===
        LinearLayout healthRow = new LinearLayout(this);
        healthRow.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams hLp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        hLp.topMargin = dp(10);
        healthRow.setLayoutParams(hLp);

        healthOverlay = addHealthPill(healthRow, "Overlay", true);
        healthNotif = addHealthPill(healthRow, "Notif", true);
        healthPort = addHealthPill(healthRow, "TCP :27199", true);
        healthRecoil = addHealthPill(healthRow, "Recoil", false);
        root.addView(healthRow);

        // === PERMISSION BANNER (Hidden automatically when granted via ADB appops or Settings) ===
        permBanner = makeCard();
        LinearLayout permBox = (LinearLayout) permBanner;
        TextView permTitle = new TextView(this);
        permTitle.setText(t("Izin Overlay Diperlukan", "Overlay Permission Required"));
        permTitle.setTextColor(COL_AMBER);
        permTitle.setTypeface(Typeface.DEFAULT_BOLD);
        permTitle.setTextSize(14f);
        permBox.addView(permTitle);

        TextView permDesc = new TextView(this);
        permDesc.setText(t(
                "Aktifkan 'Display over other apps' (atau hubungkan ke QtScrcpy Plus Desktop agar izin diberikan otomatis via ADB).",
                "Enable 'Display over other apps' (or connect QtScrcpy Plus Desktop to auto-grant via ADB)."
        ));
        permDesc.setTextColor(COL_MUTED);
        permDesc.setTextSize(12f);
        permDesc.setPadding(0, dp(4), 0, dp(10));
        permBox.addView(permDesc);

        TextView permBtn = makePillButton(t("Buka Pengaturan Izin", "Open Permission Settings"), Color.rgb(180, 105, 16));
        permBtn.setOnClickListener(v -> startActivity(new Intent(
                Settings.ACTION_MANAGE_OVERLAY_PERMISSION,
                Uri.parse("package:" + getPackageName())
        )));
        permBox.addView(permBtn);
        root.addView(permBanner);

        // === LIVE TELEMETRY & QUICK ACTIONS CARD ===
        LinearLayout statusCard = makeCard();
        statusCard.addView(makeSectionHeader(t("STATUS EKOSISTEM REAL-TIME", "LIVE ECOSYSTEM TELEMETRY")));

        LinearLayout rowA = new LinearLayout(this);
        rowA.setOrientation(LinearLayout.HORIZONTAL);
        rowA.setPadding(0, dp(6), 0, 0);
        metricService = addMetricTile(rowA, "OVERLAY HUD", "OFF", true);
        metricDesktop = addMetricTile(rowA, "DESKTOP USB", "Waiting", false);
        statusCard.addView(rowA);

        LinearLayout rowB = new LinearLayout(this);
        rowB.setOrientation(LinearLayout.HORIZONTAL);
        rowB.setPadding(0, dp(8), 0, 0);
        metricNodes = addMetricTile(rowB, t("PROFIL & NODE", "PROFILE & NODES"), "0 nodes", true);
        metricRecoil = addMetricTile(rowB, "NO-RECOIL STUDIO", "STANDBY", false);
        statusCard.addView(rowB);

        LinearLayout actionRow = new LinearLayout(this);
        actionRow.setOrientation(LinearLayout.HORIZONTAL);
        actionRow.setPadding(0, dp(12), 0, 0);

        toggleServiceBtn = makePillButton(t("Aktifkan HUD", "Start HUD"), COL_BLUE);
        LinearLayout.LayoutParams b1Lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1.15f);
        b1Lp.rightMargin = dp(6);
        toggleServiceBtn.setLayoutParams(b1Lp);
        toggleServiceBtn.setOnClickListener(v -> toggleOverlayService());
        actionRow.addView(toggleServiceBtn);

        editLayoutBtn = makePillButton(t("✎ Edit Layar", "✎ Live Edit"), COL_TEAL);
        LinearLayout.LayoutParams b2Lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1.05f);
        b2Lp.rightMargin = dp(6);
        editLayoutBtn.setLayoutParams(b2Lp);
        editLayoutBtn.setOnClickListener(v -> enterLiveEditMode());
        actionRow.addView(editLayoutBtn);

        syncNowBtn = makePillButton("↻ Sync", Color.rgb(36, 50, 74));
        LinearLayout.LayoutParams b3Lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 0.72f);
        syncNowBtn.setLayoutParams(b3Lp);
        syncNowBtn.setOnClickListener(v -> {
            if (!OverlayService.isRunning) {
                Toast.makeText(this, t("Aktifkan HUD terlebih dahulu", "Start HUD first"), Toast.LENGTH_SHORT).show();
                return;
            }
            Intent sync = new Intent(this, OverlayService.class);
            sync.setAction(OverlayService.ACTION_REQUEST_SYNC);
            startService(sync);
            Toast.makeText(this, t("Sinkronisasi dikirim ke Desktop...", "Sync requested from Desktop..."), Toast.LENGTH_SHORT).show();
        });
        actionRow.addView(syncNowBtn);

        statusCard.addView(actionRow);
        root.addView(statusCard);

        // === KEYMAP HUD & RECOIL PILL CARD ===
        LinearLayout layoutCard = makeCard();
        layoutCard.addView(makeSectionHeader(t("TAMPILAN HUD KEYMAP & RECOIL", "KEYMAP & RECOIL HUD DISPLAY")));

        layoutCard.addView(makeSwitchRow(
                t("Tampilkan Layout Keymap Transparan", "Show Transparent Keymap HUD"),
                prefs.getBoolean(OverlayService.KEY_LAYOUT_VISIBLE, true), checked -> {
                    prefs.edit().putBoolean(OverlayService.KEY_LAYOUT_VISIBLE, checked).apply();
                    notifyServiceSettings();
                }));

        layoutCard.addView(makeSwitchRow(
                t("Tampilkan Tactical Recoil Pill di Layar HP", "Show Tactical Recoil Status Pill"),
                prefs.getBoolean(OverlayService.KEY_RECOIL_HUD, true), checked -> {
                    prefs.edit().putBoolean(OverlayService.KEY_RECOIL_HUD, checked).apply();
                    notifyServiceSettings();
                }));

        layoutCard.addView(makeSwitchRow(
                t("Tampilkan Label Fungsi Tombol", "Show Button Function Captions"),
                prefs.getBoolean(OverlayService.KEY_SHOW_CAPTIONS, false), checked -> {
                    prefs.edit().putBoolean(OverlayService.KEY_SHOW_CAPTIONS, checked).apply();
                    notifyServiceSettings();
                }));

        layoutCard.addView(makeSwitchRow(
                t("Snap-to-Grid Presisi di Live Editor", "Precision Snap-to-Grid in Live Editor"),
                prefs.getBoolean(OverlayService.KEY_SNAP_GRID, true), checked -> {
                    prefs.edit().putBoolean(OverlayService.KEY_SNAP_GRID, checked).apply();
                    notifyServiceSettings();
                }));

        layoutCard.addView(makeSwitchRow(
                t("Tombol '✎ Edit' Mengambang di Game", "Floating '✎ Edit' Pill Over Game"),
                prefs.getBoolean(OverlayService.KEY_FLOATING_BTN, true), checked -> {
                    prefs.edit().putBoolean(OverlayService.KEY_FLOATING_BTN, checked).apply();
                    notifyServiceSettings();
                }));

        layoutCard.addView(makeSubLabel(t("Preset Transparansi Cepat", "Quick Opacity Presets")));
        LinearLayout presetRow = new LinearLayout(this);
        presetRow.setOrientation(LinearLayout.HORIZONTAL);
        presetRow.setPadding(0, dp(4), 0, dp(8));
        int[] pcts = {20, 40, 70, 95};
        String[] presetNames = isEn
                ? new String[]{"Subtle 20%", "Normal 40%", "Clear 70%", "Edit 95%"}
                : new String[]{"Halus 20%", "Normal 40%", "Jelas 70%", "Edit 95%"};
        for (int i = 0; i < pcts.length; i++) {
            final int pct = pcts[i];
            TextView chip = makeChoiceChip(presetNames[i], false);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            if (i < pcts.length - 1) lp.rightMargin = dp(6);
            chip.setLayoutParams(lp);
            chip.setOnClickListener(v -> {
                prefs.edit().putFloat(OverlayService.KEY_LAYOUT_OPACITY, pct / 100f).apply();
                layoutSeek.setProgress(Math.max(0, pct - 5));
                layoutOpacityLabel.setText(t("Transparansi Layout: ", "Layout Opacity: ") + pct + "%");
                notifyServiceSettings();
            });
            presetRow.addView(chip);
        }
        layoutCard.addView(presetRow);

        int initLayoutPct = Math.round(prefs.getFloat(OverlayService.KEY_LAYOUT_OPACITY, 0.42f) * 100);
        layoutOpacityLabel = makeSubLabel(t("Transparansi Layout: ", "Layout Opacity: ") + initLayoutPct + "%");
        layoutCard.addView(layoutOpacityLabel);
        layoutSeek = new SeekBar(this);
        layoutSeek.setMax(95);
        layoutSeek.setProgress(Math.max(0, initLayoutPct - 5));
        layoutSeek.setOnSeekBarChangeListener(new SimpleSeek(p -> {
            int pct = p + 5;
            layoutOpacityLabel.setText(t("Transparansi Layout: ", "Layout Opacity: ") + pct + "%");
            prefs.edit().putFloat(OverlayService.KEY_LAYOUT_OPACITY, pct / 100f).apply();
            notifyServiceSettings();
        }));
        layoutCard.addView(layoutSeek);

        float initBadgeScale = prefs.getFloat(OverlayService.KEY_BADGE_SCALE, 1.0f);
        badgeScaleLabel = makeSubLabel(String.format(t("Ukuran Badge Tombol: %.1fx", "Badge Size Scale: %.1fx"), initBadgeScale));
        layoutCard.addView(badgeScaleLabel);
        SeekBar badgeScaleSeek = new SeekBar(this);
        badgeScaleSeek.setMax(10);
        badgeScaleSeek.setProgress(Math.round((initBadgeScale - 0.6f) * 10f));
        badgeScaleSeek.setOnSeekBarChangeListener(new SimpleSeek(p -> {
            float sc = 0.6f + (p / 10f);
            badgeScaleLabel.setText(String.format(t("Ukuran Badge Tombol: %.1fx", "Badge Size Scale: %.1fx"), sc));
            prefs.edit().putFloat(OverlayService.KEY_BADGE_SCALE, sc).apply();
            notifyServiceSettings();
        }));
        layoutCard.addView(badgeScaleSeek);

        layoutCard.addView(makeSubLabel(t("Gaya Visual Badge", "Badge Visual Theme")));
        LinearLayout badgeStyleRow = new LinearLayout(this);
        badgeStyleRow.setOrientation(LinearLayout.HORIZONTAL);
        badgeStyleRow.setPadding(0, dp(4), 0, 0);
        String[] bNames = {"Neon Ring", "Glass Pill", "Minimal", "Emerald"};
        int curBadgeStyle = prefs.getInt(OverlayService.KEY_BADGE_STYLE, OverlayView.BADGE_STYLE_RING);
        badgeStyleChips = new TextView[bNames.length];
        for (int i = 0; i < bNames.length; i++) {
            final int idx = i;
            TextView chip = makeChoiceChip(bNames[i], i == curBadgeStyle);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            if (i < bNames.length - 1) lp.rightMargin = dp(5);
            chip.setLayoutParams(lp);
            chip.setOnClickListener(v -> {
                prefs.edit().putInt(OverlayService.KEY_BADGE_STYLE, idx).apply();
                updateChipGroup(badgeStyleChips, idx);
                notifyServiceSettings();
            });
            badgeStyleChips[i] = chip;
            badgeStyleRow.addView(chip);
        }
        layoutCard.addView(badgeStyleRow);
        root.addView(layoutCard);

        // === USB CURSOR CARD ===
        LinearLayout cursorCard = makeCard();
        cursorCard.addView(makeSectionHeader(t("KURSOR MOUSE USB (AUTO-HIDE SAAT MODE ~)", "USB MOUSE CURSOR (AUTO-HIDE IN ~ FPS)")));

        cursorCard.addView(makeSwitchRow(
                t("Tampilkan Kursor Mouse di Layar HP", "Show Desktop Mouse Cursor on Phone"),
                prefs.getBoolean(OverlayService.KEY_CURSOR_ENABLED, true), checked -> {
                    prefs.edit().putBoolean(OverlayService.KEY_CURSOR_ENABLED, checked).apply();
                    notifyServiceSettings();
                }));

        cursorCard.addView(makeSubLabel(t("Gaya Kursor", "Cursor Style")));
        LinearLayout cursorStyleRow = new LinearLayout(this);
        cursorStyleRow.setOrientation(LinearLayout.HORIZONTAL);
        cursorStyleRow.setPadding(0, dp(4), 0, dp(6));
        String[] cNames = isEn
                ? new String[]{"White", "Cyan", "Cross", "Neon Dot"}
                : new String[]{"Putih", "Cyan", "Cross", "Neon Dot"};
        int curCursorStyle = prefs.getInt(OverlayService.KEY_CURSOR_STYLE, OverlayView.CURSOR_ARROW_CYAN);
        cursorStyleChips = new TextView[cNames.length];
        for (int i = 0; i < cNames.length; i++) {
            final int idx = i;
            TextView chip = makeChoiceChip(cNames[i], i == curCursorStyle);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            if (i < cNames.length - 1) lp.rightMargin = dp(5);
            chip.setLayoutParams(lp);
            chip.setOnClickListener(v -> {
                prefs.edit().putInt(OverlayService.KEY_CURSOR_STYLE, idx).apply();
                updateChipGroup(cursorStyleChips, idx);
                notifyServiceSettings();
            });
            cursorStyleChips[i] = chip;
            cursorStyleRow.addView(chip);
        }
        cursorCard.addView(cursorStyleRow);

        int initCursorPct = Math.round(prefs.getFloat(OverlayService.KEY_CURSOR_OPACITY, 0.92f) * 100);
        cursorOpacityLabel = makeSubLabel(t("Transparansi Kursor: ", "Cursor Opacity: ") + initCursorPct + "%");
        cursorCard.addView(cursorOpacityLabel);
        SeekBar cursorOpacitySeek = new SeekBar(this);
        cursorOpacitySeek.setMax(90);
        cursorOpacitySeek.setProgress(Math.max(0, initCursorPct - 10));
        cursorOpacitySeek.setOnSeekBarChangeListener(new SimpleSeek(p -> {
            int pct = p + 10;
            cursorOpacityLabel.setText(t("Transparansi Kursor: ", "Cursor Opacity: ") + pct + "%");
            prefs.edit().putFloat(OverlayService.KEY_CURSOR_OPACITY, pct / 100f).apply();
            notifyServiceSettings();
        }));
        cursorCard.addView(cursorOpacitySeek);

        float initScale = prefs.getFloat(OverlayService.KEY_CURSOR_SCALE, 1.0f);
        cursorScaleLabel = makeSubLabel(String.format(t("Ukuran Kursor: %.1fx", "Cursor Scale: %.1fx"), initScale));
        cursorCard.addView(cursorScaleLabel);
        SeekBar scaleSeek = new SeekBar(this);
        scaleSeek.setMax(20);
        scaleSeek.setProgress(Math.round((initScale - 0.5f) * 10f));
        scaleSeek.setOnSeekBarChangeListener(new SimpleSeek(p -> {
            float sc = 0.5f + (p / 10f);
            cursorScaleLabel.setText(String.format(t("Ukuran Kursor: %.1fx", "Cursor Scale: %.1fx"), sc));
            prefs.edit().putFloat(OverlayService.KEY_CURSOR_SCALE, sc).apply();
            notifyServiceSettings();
        }));
        cursorCard.addView(scaleSeek);
        root.addView(cursorCard);

        // === 2-WAY KEYMAP PROFILES CARD ===
        LinearLayout profileCard = makeCard();
        profileCard.addView(makeSectionHeader(t("PROFIL KEYMAP QTSCRCPY PLUS (SYNC 2-ARAH)", "QTSCRCPY PLUS KEYMAP PROFILES (2-WAY SYNC)")));

        TextView profHint = new TextView(this);
        profHint.setText(t(
                "Edit posisi tombol langsung di layar game, lalu tekan Simpan untuk otomatis menyinkronkan JSON & menerapkannya ke Desktop.",
                "Drag buttons directly over your game screen and tap Save to instantly sync JSON & auto-apply on Desktop."
        ));
        profHint.setTextColor(COL_MUTED);
        profHint.setTextSize(11.5f);
        profHint.setPadding(0, dp(2), 0, dp(10));
        profileCard.addView(profHint);

        HorizontalScrollView profScroll = new HorizontalScrollView(this);
        profScroll.setHorizontalScrollBarEnabled(false);
        profileStrip = new LinearLayout(this);
        profileStrip.setOrientation(LinearLayout.HORIZONTAL);
        profScroll.addView(profileStrip);
        profileCard.addView(profScroll);
        root.addView(profileCard);

        // === BRAND FOOTER ===
        TextView footer = new TextView(this);
        footer.setText("QtScrcpy Plus Ecosystem v1.0.0  •  Crafted by xDiego1st");
        footer.setTextColor(Color.rgb(100, 116, 139));
        footer.setTextSize(11f);
        footer.setGravity(Gravity.CENTER);
        footer.setPadding(0, dp(16), 0, dp(4));
        root.addView(footer);

        setContentView(scroll);
    }

    private void refreshUiState() {
        boolean hasOverlayPerm = Settings.canDrawOverlays(this);
        boolean hasNotifPerm = Build.VERSION.SDK_INT < 33 ||
                checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED;

        permBanner.setVisibility(hasOverlayPerm ? View.GONE : View.VISIBLE);

        styleHealthPill(healthOverlay, hasOverlayPerm ? "Overlay ✓" : "Overlay !", hasOverlayPerm);
        styleHealthPill(healthNotif, hasNotifPerm ? "Notif ✓" : "Notif !", hasNotifPerm);
        styleHealthPill(healthPort, OverlayService.isRunning ? "TCP :27199 ✓" : "TCP Idle", OverlayService.isRunning);
        boolean recoilActive = OverlayService.desktopConnected && !"STANDBY".equalsIgnoreCase(OverlayService.recoilState);
        styleHealthPill(healthRecoil, recoilActive ? "Recoil " + OverlayService.recoilScope : "Recoil Standby", recoilActive);

        boolean running = OverlayService.isRunning;
        boolean connected = OverlayService.desktopConnected;

        if (connected) {
            styleBadge(connBadge, t("● USB Terhubung", "● USB Synced"), Color.argb(48, 52, 211, 153), COL_EMERALD);
        } else if (running) {
            styleBadge(connBadge, t("● HUD Aktif", "● HUD Ready"), Color.argb(48, 56, 189, 248), COL_CYAN);
        } else {
            styleBadge(connBadge, t("● Nonaktif", "● Offline"), Color.argb(42, 148, 163, 184), COL_MUTED);
        }

        metricService.setText(running ? t("AKTIF", "ACTIVE") : t("MATI", "OFF"));
        metricService.setTextColor(running ? COL_EMERALD : COL_MUTED);

        metricDesktop.setText(connected ? t("TERSINKRON", "SYNCED") : t("MENUNGGU", "WAITING"));
        metricDesktop.setTextColor(connected ? COL_CYAN : COL_AMBER);

        String profShort = OverlayService.activeProfileName;
        if (profShort.endsWith(".json")) profShort = profShort.substring(0, profShort.length() - 5);
        metricNodes.setText(profShort + " (" + OverlayService.loadedNodesCount + ")");
        metricNodes.setTextColor(COL_TEXT);

        String recStr = OverlayService.recoilState + " • " + OverlayService.recoilScope;
        if (recoilActive) {
            recStr = OverlayService.recoilPresetName + " (" + OverlayService.recoilScope + ")";
        }
        metricRecoil.setText(recStr);
        if ("FIRING".equalsIgnoreCase(OverlayService.recoilState)) {
            metricRecoil.setTextColor(COL_CRIMSON);
        } else if ("ARMED".equalsIgnoreCase(OverlayService.recoilState)) {
            metricRecoil.setTextColor(COL_EMERALD);
        } else {
            metricRecoil.setTextColor(COL_MUTED);
        }

        if (running) {
            toggleServiceBtn.setText(t("■ Matikan HUD", "■ Stop HUD"));
            setPillColor(toggleServiceBtn, Color.rgb(185, 28, 48));
        } else {
            toggleServiceBtn.setText(t("▶ Aktifkan HUD", "▶ Start HUD"));
            setPillColor(toggleServiceBtn, COL_BLUE);
        }

        editLayoutBtn.setText(OverlayService.editModeActive
                ? t("✓ Sedang Edit...", "✓ Editing...")
                : t("✎ Edit Layar", "✎ Live Edit"));

        renderProfileChipsIfChanged();
    }

    private void renderProfileChipsIfChanged() {
        String[] profiles = OverlayService.availableProfiles;
        String active = OverlayService.activeProfileName;
        String key = active + "|" + Arrays.toString(profiles) + "|" + isEn;
        if (key.equals(lastRenderedProfilesKey)) return;
        lastRenderedProfilesKey = key;

        profileStrip.removeAllViews();
        if (profiles == null || profiles.length == 0) {
            TextView empty = new TextView(this);
            empty.setText(t("Hubungkan QtScrcpy Plus Desktop untuk memuat daftar profil...",
                    "Connect QtScrcpy Plus Desktop to sync profiles..."));
            empty.setTextColor(COL_MUTED);
            empty.setTextSize(12f);
            profileStrip.addView(empty);
            return;
        }

        for (String prof : profiles) {
            boolean isActive = prof.equals(active);
            String label = prof.endsWith(".json") ? prof.substring(0, prof.length() - 5) : prof;
            TextView chip = makeChoiceChip((isActive ? "✓ " : "") + label, isActive);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            lp.rightMargin = dp(8);
            chip.setLayoutParams(lp);
            chip.setPadding(dp(14), dp(8), dp(14), dp(8));
            chip.setOnClickListener(v -> {
                Intent sw = new Intent(this, OverlayService.class);
                sw.setAction(OverlayService.ACTION_SWITCH_PROFILE);
                sw.putExtra("profile", prof);
                startService(sw);
                Toast.makeText(this, t("Beralih ke profil: ", "Switching profile: ") + label, Toast.LENGTH_SHORT).show();
            });
            profileStrip.addView(chip);
        }
    }

    private void toggleOverlayService() {
        if (!Settings.canDrawOverlays(this)) {
            Toast.makeText(this, t("Izinkan 'Display over other apps' terlebih dahulu", "Grant overlay permission first"), Toast.LENGTH_SHORT).show();
            startActivity(new Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION, Uri.parse("package:" + getPackageName())));
            return;
        }
        Intent intent = new Intent(this, OverlayService.class);
        if (OverlayService.isRunning) {
            intent.setAction(OverlayService.ACTION_STOP);
            startService(intent);
        } else {
            intent.setAction(OverlayService.ACTION_START);
            startForegroundService(intent);
        }
        handler.postDelayed(this::refreshUiState, 220);
    }

    private void enterLiveEditMode() {
        if (!Settings.canDrawOverlays(this)) {
            Toast.makeText(this, t("Izin Overlay belum aktif", "Overlay permission not granted"), Toast.LENGTH_SHORT).show();
            return;
        }
        Intent intent = new Intent(this, OverlayService.class);
        intent.setAction(OverlayService.ACTION_SET_EDIT);
        intent.putExtra("enabled", true);
        if (!OverlayService.isRunning) {
            startForegroundService(intent);
        } else {
            startService(intent);
        }
        moveTaskToBack(true);
    }

    private void notifyServiceSettings() {
        if (!OverlayService.isRunning) return;
        Intent intent = new Intent(this, OverlayService.class);
        intent.setAction(OverlayService.ACTION_UPDATE_SETTINGS);
        startService(intent);
    }

    private LinearLayout makeCard() {
        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setPadding(dp(15), dp(14), dp(15), dp(14));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(12);
        card.setLayoutParams(lp);

        GradientDrawable gd = new GradientDrawable();
        gd.setColor(COL_CARD);
        gd.setCornerRadius(dp(15));
        gd.setStroke(dp(1), COL_CARD_BORDER);
        card.setBackground(gd);
        return card;
    }

    private TextView addHealthPill(LinearLayout row, String label, boolean addMargin) {
        TextView tv = new TextView(this);
        tv.setText(label);
        tv.setTextSize(10.5f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setGravity(Gravity.CENTER);
        tv.setPadding(dp(6), dp(5), dp(6), dp(5));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        if (addMargin) lp.rightMargin = dp(6);
        tv.setLayoutParams(lp);
        row.addView(tv);
        return tv;
    }

    private void styleHealthPill(TextView tv, String text, boolean ok) {
        tv.setText(text);
        tv.setTextColor(ok ? COL_EMERALD : COL_MUTED);
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(ok ? Color.argb(35, 52, 211, 153) : COL_TILE);
        gd.setCornerRadius(dp(9));
        gd.setStroke(dp(1), ok ? Color.argb(130, 52, 211, 153) : COL_CARD_BORDER);
        tv.setBackground(gd);
    }

    private TextView addMetricTile(LinearLayout row, String label, String initialVal, boolean rightMargin) {
        LinearLayout tile = new LinearLayout(this);
        tile.setOrientation(LinearLayout.VERTICAL);
        tile.setPadding(dp(12), dp(10), dp(12), dp(10));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        if (rightMargin) lp.rightMargin = dp(8);
        tile.setLayoutParams(lp);

        GradientDrawable gd = new GradientDrawable();
        gd.setColor(COL_TILE);
        gd.setCornerRadius(dp(11));
        gd.setStroke(dp(1), COL_CARD_BORDER);
        tile.setBackground(gd);

        TextView lbl = new TextView(this);
        lbl.setText(label);
        lbl.setTextColor(COL_MUTED);
        lbl.setTextSize(9.5f);
        lbl.setTypeface(Typeface.DEFAULT_BOLD);
        tile.addView(lbl);

        TextView val = new TextView(this);
        val.setText(initialVal);
        val.setTextColor(COL_TEXT);
        val.setTextSize(13.5f);
        val.setTypeface(Typeface.DEFAULT_BOLD);
        val.setSingleLine(true);
        val.setPadding(0, dp(3), 0, 0);
        tile.addView(val);

        row.addView(tile);
        return val;
    }

    private TextView makeSectionHeader(String text) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(COL_CYAN);
        tv.setTextSize(11f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setLetterSpacing(0.06f);
        tv.setPadding(0, 0, 0, dp(6));
        return tv;
    }

    private TextView makeSubLabel(String text) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(COL_MUTED);
        tv.setTextSize(12f);
        tv.setPadding(0, dp(6), 0, dp(2));
        return tv;
    }

    private Switch makeSwitchRow(String label, boolean checked, OnBoolChange listener) {
        Switch sw = new Switch(this);
        sw.setText(label);
        sw.setTextColor(COL_TEXT);
        sw.setTextSize(13.5f);
        sw.setChecked(checked);
        sw.setPadding(0, dp(7), 0, dp(7));
        sw.setOnCheckedChangeListener((b, isChecked) -> listener.onChange(isChecked));
        return sw;
    }

    private TextView makePillButton(String text, int color) {
        TextView btn = new TextView(this);
        btn.setText(text);
        btn.setTextColor(Color.WHITE);
        btn.setTextSize(12.5f);
        btn.setTypeface(Typeface.DEFAULT_BOLD);
        btn.setGravity(Gravity.CENTER);
        btn.setPadding(dp(10), dp(11), dp(10), dp(11));
        setPillColor(btn, color);
        return btn;
    }

    private void setPillColor(TextView view, int color) {
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(color);
        gd.setCornerRadius(dp(11));
        view.setBackground(gd);
    }

    private TextView makeChoiceChip(String label, boolean selected) {
        TextView tv = new TextView(this);
        tv.setText(label);
        tv.setTextSize(11.5f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setGravity(Gravity.CENTER);
        tv.setPadding(dp(7), dp(8), dp(7), dp(8));
        applyChipStyle(tv, selected);
        return tv;
    }

    private void applyChipStyle(TextView chip, boolean selected) {
        GradientDrawable gd = new GradientDrawable();
        gd.setCornerRadius(dp(10));
        if (selected) {
            gd.setColor(Color.argb(60, 56, 189, 248));
            gd.setStroke(dp(1), COL_CYAN);
            chip.setTextColor(COL_CYAN);
        } else {
            gd.setColor(COL_TILE);
            gd.setStroke(dp(1), COL_CARD_BORDER);
            chip.setTextColor(COL_MUTED);
        }
        chip.setBackground(gd);
    }

    private void updateChipGroup(TextView[] group, int selectedIndex) {
        for (int i = 0; i < group.length; i++) {
            applyChipStyle(group[i], i == selectedIndex);
        }
    }

    private void styleBadge(TextView tv, String text, int bg, int fg) {
        tv.setText(text);
        tv.setTextColor(fg);
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(bg);
        gd.setCornerRadius(dp(12));
        gd.setStroke(dp(1), fg);
        tv.setBackground(gd);
    }

    private int dp(int value) {
        return Math.round(value * d);
    }

    private interface OnBoolChange {
        void onChange(boolean checked);
    }

    private interface OnSeek {
        void onProgress(int p);
    }

    private static final class SimpleSeek implements SeekBar.OnSeekBarChangeListener {
        private final OnSeek cb;
        SimpleSeek(OnSeek cb) { this.cb = cb; }
        @Override public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
            if (fromUser) cb.onProgress(progress);
        }
        @Override public void onStartTrackingTouch(SeekBar seekBar) {}
        @Override public void onStopTrackingTouch(SeekBar seekBar) {}
    }
}
