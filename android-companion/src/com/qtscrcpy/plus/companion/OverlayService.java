package com.qtscrcpy.plus.companion;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ServiceInfo;
import android.content.res.Configuration;
import android.graphics.Color;
import android.graphics.PixelFormat;
import android.graphics.Point;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.provider.Settings;
import android.util.Base64;
import android.view.Display;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import android.view.WindowMetrics;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;

public final class OverlayService extends Service {

    public static final int SERVER_PORT = 27199;
    public static final String PREFS_NAME = "qtscrcpy_plus_prefs";
    public static final String KEY_LAYOUT_VISIBLE = "layout_visible";
    public static final String KEY_CURSOR_ENABLED = "cursor_enabled";
    public static final String KEY_LAYOUT_OPACITY = "layout_opacity";
    public static final String KEY_BADGE_SCALE = "badge_scale";
    public static final String KEY_BADGE_STYLE = "badge_style";
    public static final String KEY_SHOW_CAPTIONS = "show_captions";
    public static final String KEY_SNAP_GRID = "snap_grid";
    public static final String KEY_RECOIL_HUD = "recoil_hud_visible";
    public static final String KEY_CURSOR_OPACITY = "cursor_opacity";
    public static final String KEY_CURSOR_SCALE = "cursor_scale";
    public static final String KEY_CURSOR_STYLE = "cursor_style";
    public static final String KEY_FLOATING_BTN = "floating_edit_btn";
    public static final String KEY_FLOAT_X_RATIO = "float_btn_x_ratio";
    public static final String KEY_FLOAT_Y_RATIO = "float_btn_y_ratio";
    public static final String KEY_LANG = "ui_lang";

    public static final String ACTION_START = "com.qtscrcpy.plus.companion.START";
    public static final String ACTION_STOP = "com.qtscrcpy.plus.companion.STOP";
    public static final String ACTION_TOGGLE_LAYOUT = "com.qtscrcpy.plus.companion.TOGGLE_LAYOUT";
    public static final String ACTION_TOGGLE_EDIT = "com.qtscrcpy.plus.companion.TOGGLE_EDIT";
    public static final String ACTION_SET_EDIT = "com.qtscrcpy.plus.companion.SET_EDIT";
    public static final String ACTION_UPDATE_SETTINGS = "com.qtscrcpy.plus.companion.UPDATE_SETTINGS";
    public static final String ACTION_SWITCH_PROFILE = "com.qtscrcpy.plus.companion.SWITCH_PROFILE";
    public static final String ACTION_REQUEST_SYNC = "com.qtscrcpy.plus.companion.REQUEST_SYNC";

    private static final String CHANNEL_ID = "qtscrcpy_plus_companion_channel";
    private static final int NOTIF_ID = 2001;
    private static final String KEYMAP_FILENAME = "keymap.json";

    public static volatile boolean isRunning = false;
    public static volatile boolean desktopConnected = false;
    public static volatile boolean editModeActive = false;
    public static volatile int loadedNodesCount = 0;
    public static volatile String activeProfileName = "gameforpeace.json";
    public static volatile String[] availableProfiles = new String[0];
    public static volatile String lastSyncMessage = "";

    // Live No-Recoil Studio telemetry synced from Desktop
    public static volatile String recoilState = "STANDBY";
    public static volatile String recoilScope = "1x";
    public static volatile int recoilPullRate = 0;
    public static volatile String recoilPresetName = "default";

    private WindowManager windowManager;
    private DisplayManager displayManager;
    private OverlayView overlayView;
    private WindowManager.LayoutParams overlayParams;

    private View editToolbarView;
    private WindowManager.LayoutParams editToolbarParams;
    private TextView editInfoText;
    private TextView snapChipView;
    private LinearLayout nudgeRow;
    private View rebindBtnView;
    private View deleteBtnView;
    private LinearLayout keyPickerContainer;
    private LinearLayout keyPickerModeRow;
    private LinearLayout keyPickerCatStrip;
    private LinearLayout keyPickerKeysStrip;
    private TextView keyPickerHeaderLbl;
    private String selectedAddNodeMode = "CLICK"; // CLICK | DOUBLE | DRAG | SWITCH
    private int selectedKeyCategory = 0;
    private boolean keyPickerRebindMode = false;
    private boolean editBarAtBottom = false;

    private View floatingEditBtn;
    private WindowManager.LayoutParams floatingBtnParams;

    private KeymapParser.KeymapData backupBeforeEdit = null;
    private Handler mainHandler;

    private volatile ServerSocket serverSocket;
    private volatile boolean serverRunning = false;
    private Thread serverThread;
    private final Object writerLock = new Object();
    private BufferedWriter activeWriter = null;

    private final DisplayManager.DisplayListener displayListener = new DisplayManager.DisplayListener() {
        @Override public void onDisplayAdded(int displayId) {}
        @Override public void onDisplayRemoved(int displayId) {}
        @Override
        public void onDisplayChanged(int displayId) {
            if (displayId == Display.DEFAULT_DISPLAY) {
                mainHandler.post(OverlayService.this::updateOverlayBounds);
            }
        }
    };

    @Override
    public void onCreate() {
        super.onCreate();
        mainHandler = new Handler(Looper.getMainLooper());
        windowManager = (WindowManager) getSystemService(Context.WINDOW_SERVICE);
        displayManager = (DisplayManager) getSystemService(Context.DISPLAY_SERVICE);
        createNotificationChannel();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        String action = intent != null ? intent.getAction() : ACTION_START;

        if (ACTION_STOP.equals(action)) {
            stopSelf();
            return START_NOT_STICKY;
        }

        if (!Settings.canDrawOverlays(this)) {
            stopSelf();
            return START_NOT_STICKY;
        }

        if (!isRunning) {
            Notification notification = buildNotification();
            if (Build.VERSION.SDK_INT >= 34) {
                startForeground(NOTIF_ID, notification, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
            } else {
                startForeground(NOTIF_ID, notification);
            }
            attachOverlay();
            loadSavedKeymap();
            applyPreferencesToView();
            if (displayManager != null) {
                displayManager.registerDisplayListener(displayListener, mainHandler);
            }
            startTcpServer();
            isRunning = true;
        }

        if (ACTION_TOGGLE_LAYOUT.equals(action) && overlayView != null) {
            SharedPreferences prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
            boolean next = !prefs.getBoolean(KEY_LAYOUT_VISIBLE, true);
            prefs.edit().putBoolean(KEY_LAYOUT_VISIBLE, next).apply();
            overlayView.setLayoutVisible(next);
        } else if (ACTION_TOGGLE_EDIT.equals(action)) {
            setEditMode(!editModeActive);
        } else if (ACTION_SET_EDIT.equals(action) && intent != null) {
            setEditMode(intent.getBooleanExtra("enabled", false));
        } else if (ACTION_UPDATE_SETTINGS.equals(action)) {
            applyPreferencesToView();
        } else if (ACTION_SWITCH_PROFILE.equals(action) && intent != null) {
            String profile = intent.getStringExtra("profile");
            if (profile != null && !profile.isEmpty()) {
                sendLineAsync("SWITCH_PROFILE " + profile);
            }
        } else if (ACTION_REQUEST_SYNC.equals(action)) {
            sendLineAsync("SYNC_REQ");
        } else {
            applyPreferencesToView();
        }

        return START_STICKY;
    }

    @Override
    public void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        updateOverlayBounds();
    }

    @Override
    public void onDestroy() {
        isRunning = false;
        desktopConnected = false;
        editModeActive = false;
        stopTcpServer();
        if (displayManager != null) {
            try { displayManager.unregisterDisplayListener(displayListener); } catch (Exception ignored) {}
        }
        detachEditToolbar();
        detachFloatingEditButton();
        detachOverlay();
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    private void attachOverlay() {
        if (overlayView != null) return;
        overlayView = new OverlayView(this);
        overlayView.setEditListener((title, x, y, canDelete) -> mainHandler.post(() -> {
            if (editInfoText != null) {
                if (x >= 0f && y >= 0f) {
                    editInfoText.setText(String.format("%s  •  x:%.3f y:%.3f", title, x, y));
                } else {
                    editInfoText.setText(title);
                }
            }
            if (nudgeRow != null) {
                nudgeRow.setVisibility((x >= 0f && y >= 0f) ? View.VISIBLE : View.GONE);
            }
            if (rebindBtnView != null) {
                rebindBtnView.setVisibility((overlayView != null && overlayView.canRebindSelected()) ? View.VISIBLE : View.GONE);
            }
            if (deleteBtnView != null) {
                deleteBtnView.setVisibility(canDelete ? View.VISIBLE : View.GONE);
            }
        }));

        Point size = getRealDisplaySize();
        overlayParams = new WindowManager.LayoutParams(
                size.x,
                size.y,
                WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
                makeOverlayFlags(false),
                PixelFormat.TRANSLUCENT
        );
        overlayParams.gravity = Gravity.TOP | Gravity.START;
        overlayParams.x = 0;
        overlayParams.y = 0;

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            overlayParams.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
            overlayParams.setFitInsetsTypes(0);
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            overlayParams.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        }

        windowManager.addView(overlayView, overlayParams);
    }

    private int makeOverlayFlags(boolean interactiveEdit) {
        int base = WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN
                | WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS;
        if (!interactiveEdit) {
            base |= WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE;
        }
        return base;
    }

    private void setEditMode(boolean enabled) {
        if (overlayView == null || overlayParams == null || windowManager == null) return;
        if (enabled == editModeActive) return;

        editModeActive = enabled;
        if (enabled) {
            KeymapParser.KeymapData current = overlayView.getKeymapData();
            backupBeforeEdit = current != null ? current.deepCopy() : null;
        }

        overlayParams.flags = makeOverlayFlags(enabled);
        try {
            windowManager.updateViewLayout(overlayView, overlayParams);
        } catch (Exception ignored) {}

        overlayView.setEditMode(enabled);
        if (enabled) {
            detachFloatingEditButton();
            attachEditToolbar();
        } else {
            detachEditToolbar();
            updateFloatingButtonVisibility();
        }
    }

    private void attachEditToolbar() {
        if (editToolbarView != null) return;
        float d = getResources().getDisplayMetrics().density;

        LinearLayout container = new LinearLayout(this);
        container.setOrientation(LinearLayout.VERTICAL);
        container.setGravity(Gravity.CENTER_HORIZONTAL);
        container.setPadding(Math.round(10 * d), Math.round(8 * d), Math.round(10 * d), Math.round(8 * d));
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(Color.argb(238, 11, 16, 28));
        bg.setCornerRadius(14 * d);
        bg.setStroke(Math.round(1.3f * d), Color.argb(220, 56, 189, 248));
        container.setBackground(bg);

        LinearLayout topRow = new LinearLayout(this);
        topRow.setOrientation(LinearLayout.HORIZONTAL);
        topRow.setGravity(Gravity.CENTER_VERTICAL);

        editInfoText = new TextView(this);
        editInfoText.setText("QTSCRCPY+ EDIT • Geser tombol");
        editInfoText.setTextColor(Color.rgb(56, 189, 248));
        editInfoText.setTextSize(11.5f);
        editInfoText.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        editInfoText.setPadding(Math.round(4 * d), 0, Math.round(8 * d), 0);
        topRow.addView(editInfoText);

        topRow.addView(makeChip("↕", Color.rgb(38, 52, 74), d, v -> toggleToolbarPosition()));

        boolean snapOn = getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getBoolean(KEY_SNAP_GRID, true);
        snapChipView = makeChip(snapOn ? "⊞ Snap" : "⊞ Free",
                snapOn ? Color.rgb(14, 116, 144) : Color.rgb(51, 65, 85), d, v -> {
            SharedPreferences p = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
            boolean next = !p.getBoolean(KEY_SNAP_GRID, true);
            p.edit().putBoolean(KEY_SNAP_GRID, next).apply();
            if (overlayView != null) overlayView.setSnapGridEnabled(next);
            if (snapChipView != null) {
                snapChipView.setText(next ? "⊞ Snap" : "⊞ Free");
                GradientDrawable gd = new GradientDrawable();
                gd.setColor(next ? Color.rgb(14, 116, 144) : Color.rgb(51, 65, 85));
                gd.setCornerRadius(8 * d);
                snapChipView.setBackground(gd);
            }
        });
        topRow.addView(snapChipView);

        topRow.addView(makeChip("↶ Undo", Color.rgb(51, 65, 85), d, v -> {
            if (overlayView != null && !overlayView.undoLastEdit()) {
                Toast.makeText(this, "Belum ada perubahan untuk di-undo", Toast.LENGTH_SHORT).show();
            }
        }));

        topRow.addView(makeChip("+ Key", Color.rgb(14, 116, 144), d, v -> {
            if (keyPickerContainer != null) {
                if (keyPickerContainer.getVisibility() == View.VISIBLE && !keyPickerRebindMode) {
                    keyPickerContainer.setVisibility(View.GONE);
                } else {
                    openUniversalKeyPicker(false, d);
                }
            }
        }));
        topRow.addView(makeChip("Batal", Color.rgb(153, 27, 27), d, v -> cancelEditAndRestore()));
        topRow.addView(makeChip("✓ Simpan", Color.rgb(5, 150, 105), d, v -> saveEditAndSyncToDesktop()));
        container.addView(topRow);

        nudgeRow = new LinearLayout(this);
        nudgeRow.setOrientation(LinearLayout.HORIZONTAL);
        nudgeRow.setGravity(Gravity.CENTER_VERTICAL);
        nudgeRow.setPadding(0, Math.round(6 * d), 0, 0);
        nudgeRow.setVisibility(View.GONE);

        TextView nudgeLbl = new TextView(this);
        nudgeLbl.setText("Geser: ");
        nudgeLbl.setTextColor(Color.rgb(148, 163, 184));
        nudgeLbl.setTextSize(11f);
        nudgeRow.addView(nudgeLbl);

        float step = 0.004f;
        nudgeRow.addView(makeChip("◀", Color.rgb(30, 41, 59), d, v -> overlayView.nudgeSelected(-step, 0f)));
        nudgeRow.addView(makeChip("▲", Color.rgb(30, 41, 59), d, v -> overlayView.nudgeSelected(0f, -step)));
        nudgeRow.addView(makeChip("▼", Color.rgb(30, 41, 59), d, v -> overlayView.nudgeSelected(0f, step)));
        nudgeRow.addView(makeChip("▶", Color.rgb(30, 41, 59), d, v -> overlayView.nudgeSelected(step, 0f)));

        rebindBtnView = makeChip("⇄ Ganti Key", Color.rgb(124, 58, 237), d, v -> openUniversalKeyPicker(true, d));
        nudgeRow.addView(rebindBtnView);

        deleteBtnView = makeChip("Hapus", Color.rgb(185, 28, 28), d, v -> {
            if (overlayView != null && overlayView.deleteSelected()) {
                KeymapParser.KeymapData cur = overlayView.getKeymapData();
                loadedNodesCount = cur != null ? cur.totalCount() : 0;
            }
        });
        nudgeRow.addView(deleteBtnView);
        container.addView(nudgeRow);

        // Universal All-Keys & Mouse/Wheel Picker Drawer
        keyPickerContainer = new LinearLayout(this);
        keyPickerContainer.setOrientation(LinearLayout.VERTICAL);
        keyPickerContainer.setPadding(0, Math.round(7 * d), 0, 0);
        keyPickerContainer.setVisibility(View.GONE);

        // Row A: Action Mode + Live Desktop Key Capture
        HorizontalScrollView modeScroll = new HorizontalScrollView(this);
        modeScroll.setHorizontalScrollBarEnabled(false);
        keyPickerModeRow = new LinearLayout(this);
        keyPickerModeRow.setOrientation(LinearLayout.HORIZONTAL);
        keyPickerModeRow.setGravity(Gravity.CENTER_VERTICAL);
        modeScroll.addView(keyPickerModeRow);
        keyPickerContainer.addView(modeScroll);

        // Row B: Category Tabs (Mouse/Wheel, A-Z, 0-9, F1-F12, Mod/Nav, Simbol)
        HorizontalScrollView catScroll = new HorizontalScrollView(this);
        catScroll.setHorizontalScrollBarEnabled(false);
        catScroll.setPadding(0, Math.round(5 * d), 0, 0);
        keyPickerCatStrip = new LinearLayout(this);
        keyPickerCatStrip.setOrientation(LinearLayout.HORIZONTAL);
        catScroll.addView(keyPickerCatStrip);
        keyPickerContainer.addView(catScroll);

        // Row C: Keys in Active Category
        HorizontalScrollView keysScroll = new HorizontalScrollView(this);
        keysScroll.setHorizontalScrollBarEnabled(false);
        keysScroll.setPadding(0, Math.round(5 * d), 0, 0);
        keyPickerKeysStrip = new LinearLayout(this);
        keyPickerKeysStrip.setOrientation(LinearLayout.HORIZONTAL);
        keysScroll.addView(keyPickerKeysStrip);
        keyPickerContainer.addView(keysScroll);

        container.addView(keyPickerContainer);

        editToolbarView = container;
        editToolbarParams = new WindowManager.LayoutParams(
                WindowManager.LayoutParams.WRAP_CONTENT,
                WindowManager.LayoutParams.WRAP_CONTENT,
                WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN,
                PixelFormat.TRANSLUCENT
        );
        editToolbarParams.gravity = (editBarAtBottom ? Gravity.BOTTOM : Gravity.TOP) | Gravity.CENTER_HORIZONTAL;
        editToolbarParams.y = Math.round(14 * d);

        windowManager.addView(editToolbarView, editToolbarParams);
    }

    private void openUniversalKeyPicker(boolean rebindMode, float d) {
        if (keyPickerContainer == null) return;
        keyPickerRebindMode = rebindMode;
        keyPickerContainer.setVisibility(View.VISIBLE);
        rebuildKeyPickerUi(d);
    }

    private void applyPickedKey(String rawKey, String displayLabel) {
        if (overlayView == null || rawKey == null || rawKey.isEmpty()) return;
        KeymapParser.KeymapData cur = overlayView.getKeymapData();
        if (cur == null) return;

        if (keyPickerRebindMode && overlayView.canRebindSelected()) {
            if (overlayView.rebindSelected(rawKey)) {
                Toast.makeText(this, "Tombol diubah ke " + displayLabel, Toast.LENGTH_SHORT).show();
            }
        } else {
            overlayView.pushUndoSnapshot();
            if ("DRAG".equals(selectedAddNodeMode)) {
                KeymapParser.DragNode added = cur.addDragNode(rawKey, "Swipe " + displayLabel, 0.50f, 0.56f);
                if (added != null) {
                    loadedNodesCount = cur.totalCount();
                    overlayView.selectDragNode(added);
                }
            } else {
                KeymapParser.ClickNode added = cur.addClickNodeWithMode(
                        selectedAddNodeMode, rawKey, "Key " + displayLabel, 0.50f, 0.50f);
                if (added != null) {
                    loadedNodesCount = cur.totalCount();
                    overlayView.selectClickNode(added);
                }
            }
        }
        if (keyPickerContainer != null) {
            keyPickerContainer.setVisibility(View.GONE);
        }
        keyPickerRebindMode = false;
    }

    private void rebuildKeyPickerUi(float d) {
        if (keyPickerModeRow == null || keyPickerCatStrip == null || keyPickerKeysStrip == null) return;

        // 1. Rebuild Row A (Header/Mode + Live Desktop Capture)
        keyPickerModeRow.removeAllViews();
        keyPickerHeaderLbl = new TextView(this);
        keyPickerHeaderLbl.setText(keyPickerRebindMode ? "Ganti Tombol:" : "Aksi:");
        keyPickerHeaderLbl.setTextColor(Color.rgb(56, 189, 248));
        keyPickerHeaderLbl.setTextSize(11f);
        keyPickerHeaderLbl.setTypeface(Typeface.DEFAULT_BOLD);
        keyPickerHeaderLbl.setPadding(Math.round(4 * d), 0, Math.round(4 * d), 0);
        keyPickerModeRow.addView(keyPickerHeaderLbl);

        keyPickerModeRow.addView(makeChip("🎯 Tangkap PC/Mac", Color.rgb(16, 128, 96), d, v -> {
            if (desktopConnected) {
                sendLineAsync("CAPTURE_KEY_REQ");
                Toast.makeText(this, "Tekan tombol keyboard / mouse / scroll apa saja di PC/Mac!", Toast.LENGTH_LONG).show();
            } else {
                Toast.makeText(this, "Desktop QtScrcpy Plus belum tersambung", Toast.LENGTH_SHORT).show();
            }
        }));

        if (!keyPickerRebindMode) {
            String[][] modes = {
                    {"CLICK", "Tap"}, {"DOUBLE", "2× Tap"}, {"DRAG", "Swipe/Drag"}, {"SWITCH", "Toggle Kursor"}
            };
            for (String[] m : modes) {
                boolean active = m[0].equals(selectedAddNodeMode);
                keyPickerModeRow.addView(makeChip(m[1],
                        active ? Color.rgb(14, 116, 144) : Color.rgb(30, 41, 59), d, v -> {
                            selectedAddNodeMode = m[0];
                            rebuildKeyPickerUi(d);
                        }));
            }
        }

        // 2. Rebuild Row B (Categories)
        keyPickerCatStrip.removeAllViews();
        String[] cats = {"Mouse & Wheel", "Huruf A–Z", "Angka 0–9", "F1–F12", "Mod & Nav", "Simbol"};
        for (int i = 0; i < cats.length; i++) {
            final int idx = i;
            boolean active = (i == selectedKeyCategory);
            keyPickerCatStrip.addView(makeChip(cats[i],
                    active ? Color.rgb(37, 99, 235) : Color.rgb(22, 32, 50), d, v -> {
                        selectedKeyCategory = idx;
                        rebuildKeyPickerUi(d);
                    }));
        }

        // 3. Rebuild Row C (Full Key Catalog for active category)
        keyPickerKeysStrip.removeAllViews();
        String[][] items = getKeyCatalogForCategory(selectedKeyCategory);
        for (String[] pair : items) {
            keyPickerKeysStrip.addView(makeChip(pair[1], Color.rgb(24, 52, 86), d,
                    v -> applyPickedKey(pair[0], pair[1])));
        }
    }

    private static String[][] getKeyCatalogForCategory(int cat) {
        switch (cat) {
            case 0: // Mouse & Scroll Wheel
                return new String[][]{
                        {"LeftButton", "LMB"}, {"RightButton", "RMB"}, {"MiddleButton", "MMB"},
                        {"XButton1", "MB4"}, {"XButton2", "MB5"},
                        {"ExtraButton3", "MB6"}, {"ExtraButton4", "MB7"}, {"ExtraButton5", "MB8"},
                        {"ExtraButton6", "MB9"}, {"ExtraButton7", "MB10"}, {"ExtraButton8", "MB11"},
                        {"ExtraButton9", "MB12"},
                        {"WheelUp", "WH▲"}, {"WheelDown", "WH▼"}, {"WheelLeft", "WH◀"}, {"WheelRight", "WH▶"}
                };
            case 1: // Full A-Z Alphabet
                String[][] az = new String[26][2];
                for (int i = 0; i < 26; i++) {
                    char c = (char) ('A' + i);
                    az[i][0] = "Key_" + c;
                    az[i][1] = String.valueOf(c);
                }
                return az;
            case 2: // Numbers 0-9 + Numpad math
                return new String[][]{
                        {"Key_1", "1"}, {"Key_2", "2"}, {"Key_3", "3"}, {"Key_4", "4"}, {"Key_5", "5"},
                        {"Key_6", "6"}, {"Key_7", "7"}, {"Key_8", "8"}, {"Key_9", "9"}, {"Key_0", "0"},
                        {"Key_Plus", "+"}, {"Key_Asterisk", "*"}
                };
            case 3: // Function Keys F1-F12
                String[][] fn = new String[12][2];
                for (int i = 0; i < 12; i++) {
                    fn[i][0] = "Key_F" + (i + 1);
                    fn[i][1] = "F" + (i + 1);
                }
                return fn;
            case 4: // Modifiers & Navigation
                return new String[][]{
                        {"Key_Space", "SPC"}, {"Key_Tab", "TAB"}, {"Key_CapsLock", "CAPS"},
                        {"Key_Shift", "SHF"}, {"Key_Control", "CTRL"}, {"Key_Meta", "MCTR"}, {"Key_Alt", "ALT"},
                        {"Key_Escape", "ESC"}, {"Key_Return", "ENT"}, {"Key_Backspace", "BS"},
                        {"Key_Delete", "DEL"}, {"Key_Insert", "INS"},
                        {"Key_Home", "HOME"}, {"Key_End", "END"}, {"Key_PageUp", "PGUP"}, {"Key_PageDown", "PGDN"},
                        {"Key_Up", "▲"}, {"Key_Down", "▼"}, {"Key_Left", "◀"}, {"Key_Right", "▶"}
                };
            default: // Symbols & Punctuation
                return new String[][]{
                        {"Key_QuoteLeft", "~"}, {"Key_Minus", "-"}, {"Key_Equal", "="},
                        {"Key_BracketLeft", "["}, {"Key_BracketRight", "]"}, {"Key_Backslash", "\\"},
                        {"Key_Semicolon", ";"}, {"Key_Apostrophe", "'"}, {"Key_Comma", ","},
                        {"Key_Period", "."}, {"Key_Slash", "/"}
                };
        }
    }

    private void toggleToolbarPosition() {
        if (editToolbarView == null || editToolbarParams == null) return;
        editBarAtBottom = !editBarAtBottom;
        editToolbarParams.gravity = (editBarAtBottom ? Gravity.BOTTOM : Gravity.TOP) | Gravity.CENTER_HORIZONTAL;
        try {
            windowManager.updateViewLayout(editToolbarView, editToolbarParams);
        } catch (Exception ignored) {}
    }

    private void cancelEditAndRestore() {
        if (backupBeforeEdit != null && overlayView != null) {
            overlayView.setKeymapData(backupBeforeEdit);
            loadedNodesCount = backupBeforeEdit.totalCount();
        }
        backupBeforeEdit = null;
        setEditMode(false);
        Toast.makeText(this, "Edit dibatalkan", Toast.LENGTH_SHORT).show();
    }

    private void saveEditAndSyncToDesktop() {
        KeymapParser.KeymapData cur = overlayView != null ? overlayView.getKeymapData() : null;
        if (cur == null) {
            setEditMode(false);
            return;
        }
        String prettyJson = cur.toPrettyJson();
        saveKeymapFile(prettyJson);
        loadedNodesCount = cur.totalCount();
        backupBeforeEdit = null;
        setEditMode(false);

        if (desktopConnected) {
            String b64 = Base64.encodeToString(prettyJson.getBytes(StandardCharsets.UTF_8), Base64.NO_WRAP);
            sendLineAsync("SAVE_B64 " + b64);
        } else {
            Toast.makeText(this, "Tersimpan lokal di HP (Desktop belum tersambung)", Toast.LENGTH_SHORT).show();
        }
    }

    private void detachEditToolbar() {
        if (editToolbarView != null && windowManager != null) {
            try { windowManager.removeView(editToolbarView); } catch (Exception ignored) {}
        }
        editToolbarView = null;
        editToolbarParams = null;
        editInfoText = null;
        snapChipView = null;
        nudgeRow = null;
        rebindBtnView = null;
        deleteBtnView = null;
        keyPickerContainer = null;
        keyPickerModeRow = null;
        keyPickerCatStrip = null;
        keyPickerKeysStrip = null;
        keyPickerHeaderLbl = null;
        keyPickerRebindMode = false;
    }

    private TextView makeChip(String text, int bgColor, float d, View.OnClickListener listener) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(Color.WHITE);
        tv.setTextSize(11f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setPadding(Math.round(9 * d), Math.round(5 * d), Math.round(9 * d), Math.round(5 * d));
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(bgColor);
        gd.setCornerRadius(8 * d);
        tv.setBackground(gd);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
        );
        lp.leftMargin = Math.round(4 * d);
        tv.setLayoutParams(lp);
        tv.setOnClickListener(listener);
        return tv;
    }

    private void detachOverlay() {
        if (overlayView != null && windowManager != null) {
            try { windowManager.removeView(overlayView); } catch (Exception ignored) {}
        }
        overlayView = null;
        overlayParams = null;
    }

    private void updateOverlayBounds() {
        if (overlayView == null || overlayParams == null || windowManager == null) return;
        Point size = getRealDisplaySize();
        if (overlayParams.width != size.x || overlayParams.height != size.y) {
            overlayParams.width = size.x;
            overlayParams.height = size.y;
            try { windowManager.updateViewLayout(overlayView, overlayParams); } catch (Exception ignored) {}
        }
        repositionFloatingButtonForDisplay(size);
    }

    private void updateFloatingButtonVisibility() {
        SharedPreferences prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
        boolean showBtn = prefs.getBoolean(KEY_FLOATING_BTN, true);
        if (showBtn && !editModeActive) {
            attachFloatingEditButton();
        } else {
            detachFloatingEditButton();
        }
    }

    private void attachFloatingEditButton() {
        if (floatingEditBtn != null || windowManager == null) return;
        float d = getResources().getDisplayMetrics().density;
        int btnW = Math.round(58 * d);
        int btnH = Math.round(30 * d);

        TextView pill = new TextView(this);
        pill.setText("✎ Edit");
        pill.setTextColor(Color.rgb(241, 245, 249));
        pill.setTextSize(11f);
        pill.setTypeface(Typeface.DEFAULT_BOLD);
        pill.setGravity(Gravity.CENTER);
        pill.setAlpha(0.65f);

        GradientDrawable bg = new GradientDrawable();
        bg.setColor(Color.argb(215, 11, 16, 28));
        bg.setCornerRadius(15 * d);
        bg.setStroke(Math.round(1.2f * d), Color.argb(220, 56, 189, 248));
        pill.setBackground(bg);

        Point size = getRealDisplaySize();
        SharedPreferences prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
        float rx = prefs.getFloat(KEY_FLOAT_X_RATIO, 0.04f);
        float ry = prefs.getFloat(KEY_FLOAT_Y_RATIO, 0.03f);

        floatingBtnParams = new WindowManager.LayoutParams(
                btnW,
                btnH,
                WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                        | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN,
                PixelFormat.TRANSLUCENT
        );
        floatingBtnParams.gravity = Gravity.TOP | Gravity.START;
        floatingBtnParams.x = clampInt(Math.round(rx * size.x), 0, Math.max(0, size.x - btnW));
        floatingBtnParams.y = clampInt(Math.round(ry * size.y), 0, Math.max(0, size.y - btnH));

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            floatingBtnParams.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
            floatingBtnParams.setFitInsetsTypes(0);
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            floatingBtnParams.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        }

        final float touchSlop = 10f * d;
        pill.setOnTouchListener(new View.OnTouchListener() {
            private float downRawX, downRawY;
            private int startX, startY;
            private boolean dragged;
            private boolean longPressFired;
            private final Runnable longPressTask = () -> {
                if (!dragged && floatingEditBtn != null) {
                    longPressFired = true;
                    SharedPreferences p = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
                    boolean next = !p.getBoolean(KEY_LAYOUT_VISIBLE, true);
                    p.edit().putBoolean(KEY_LAYOUT_VISIBLE, next).apply();
                    if (overlayView != null) overlayView.setLayoutVisible(next);
                    Toast.makeText(
                            OverlayService.this,
                            next ? "QtScrcpy+ HUD: ON" : "QtScrcpy+ HUD: OFF",
                            Toast.LENGTH_SHORT
                    ).show();
                }
            };

            @Override
            public boolean onTouch(View v, MotionEvent ev) {
                switch (ev.getActionMasked()) {
                    case MotionEvent.ACTION_DOWN:
                        downRawX = ev.getRawX();
                        downRawY = ev.getRawY();
                        startX = floatingBtnParams.x;
                        startY = floatingBtnParams.y;
                        dragged = false;
                        longPressFired = false;
                        v.setAlpha(0.96f);
                        mainHandler.postDelayed(longPressTask, 520);
                        return true;

                    case MotionEvent.ACTION_MOVE:
                        float dx = ev.getRawX() - downRawX;
                        float dy = ev.getRawY() - downRawY;
                        if (!dragged && (Math.abs(dx) > touchSlop || Math.abs(dy) > touchSlop)) {
                            dragged = true;
                            mainHandler.removeCallbacks(longPressTask);
                        }
                        if (dragged) {
                            Point curSz = getRealDisplaySize();
                            floatingBtnParams.x = clampInt(Math.round(startX + dx), 0, Math.max(0, curSz.x - btnW));
                            floatingBtnParams.y = clampInt(Math.round(startY + dy), 0, Math.max(0, curSz.y - btnH));
                            try { windowManager.updateViewLayout(floatingEditBtn, floatingBtnParams); } catch (Exception ignored) {}
                        }
                        return true;

                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL:
                        mainHandler.removeCallbacks(longPressTask);
                        v.setAlpha(0.65f);
                        if (dragged) {
                            Point curSz = getRealDisplaySize();
                            if (curSz.x > 0 && curSz.y > 0) {
                                getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit()
                                        .putFloat(KEY_FLOAT_X_RATIO, floatingBtnParams.x / (float) curSz.x)
                                        .putFloat(KEY_FLOAT_Y_RATIO, floatingBtnParams.y / (float) curSz.y)
                                        .apply();
                            }
                        } else if (!longPressFired && ev.getActionMasked() == MotionEvent.ACTION_UP) {
                            setEditMode(true);
                        }
                        return true;
                }
                return false;
            }
        });

        floatingEditBtn = pill;
        try {
            windowManager.addView(floatingEditBtn, floatingBtnParams);
        } catch (Exception ignored) {
            floatingEditBtn = null;
            floatingBtnParams = null;
        }
    }

    private void repositionFloatingButtonForDisplay(Point size) {
        if (floatingEditBtn == null || floatingBtnParams == null || windowManager == null) return;
        SharedPreferences prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
        float rx = prefs.getFloat(KEY_FLOAT_X_RATIO, 0.04f);
        float ry = prefs.getFloat(KEY_FLOAT_Y_RATIO, 0.03f);
        floatingBtnParams.x = clampInt(Math.round(rx * size.x), 0, Math.max(0, size.x - floatingBtnParams.width));
        floatingBtnParams.y = clampInt(Math.round(ry * size.y), 0, Math.max(0, size.y - floatingBtnParams.height));
        try { windowManager.updateViewLayout(floatingEditBtn, floatingBtnParams); } catch (Exception ignored) {}
    }

    private void detachFloatingEditButton() {
        if (floatingEditBtn != null && windowManager != null) {
            try { windowManager.removeView(floatingEditBtn); } catch (Exception ignored) {}
        }
        floatingEditBtn = null;
        floatingBtnParams = null;
    }

    private static int clampInt(int v, int min, int max) {
        return Math.max(min, Math.min(max, v));
    }

    public Point getRealDisplaySize() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowMetrics metrics = windowManager.getMaximumWindowMetrics();
            Rect bounds = metrics.getBounds();
            return new Point(bounds.width(), bounds.height());
        } else {
            Point p = new Point();
            Display d = windowManager.getDefaultDisplay();
            if (d != null) d.getRealSize(p);
            return p;
        }
    }

    private int getDisplayRotation() {
        Display d = displayManager != null ? displayManager.getDisplay(Display.DEFAULT_DISPLAY) : null;
        return d != null ? d.getRotation() : 0;
    }

    private void applyPreferencesToView() {
        if (overlayView == null) return;
        SharedPreferences prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
        overlayView.setLayoutVisible(prefs.getBoolean(KEY_LAYOUT_VISIBLE, true));
        overlayView.setCursorEnabled(prefs.getBoolean(KEY_CURSOR_ENABLED, true));
        overlayView.setLayoutOpacity(prefs.getFloat(KEY_LAYOUT_OPACITY, 0.42f));
        overlayView.setBadgeScale(prefs.getFloat(KEY_BADGE_SCALE, 1.0f));
        overlayView.setBadgeStyle(prefs.getInt(KEY_BADGE_STYLE, OverlayView.BADGE_STYLE_RING));
        overlayView.setShowCaptions(prefs.getBoolean(KEY_SHOW_CAPTIONS, false));
        overlayView.setSnapGridEnabled(prefs.getBoolean(KEY_SNAP_GRID, true));
        overlayView.setRecoilHudVisible(prefs.getBoolean(KEY_RECOIL_HUD, true));
        overlayView.setCursorOpacity(prefs.getFloat(KEY_CURSOR_OPACITY, 0.92f));
        overlayView.setCursorScale(prefs.getFloat(KEY_CURSOR_SCALE, 1.0f));
        overlayView.setCursorStyle(prefs.getInt(KEY_CURSOR_STYLE, OverlayView.CURSOR_ARROW_CYAN));
        overlayView.updateDesktopLink(desktopConnected);
        overlayView.updateRecoilTelemetry(recoilState, recoilScope, recoilPullRate, recoilPresetName);
        updateFloatingButtonVisibility();
    }

    private void loadSavedKeymap() {
        File file = new File(getFilesDir(), KEYMAP_FILENAME);
        if (!file.exists()) return;
        try (FileInputStream fis = new FileInputStream(file)) {
            byte[] bytes = new byte[(int) file.length()];
            int read = fis.read(bytes);
            if (read > 0) {
                String json = new String(bytes, 0, read, StandardCharsets.UTF_8);
                KeymapParser.KeymapData parsed = KeymapParser.parse(json);
                loadedNodesCount = parsed.totalCount();
                if (overlayView != null) overlayView.setKeymapData(parsed);
            }
        } catch (Exception ignored) {}
    }

    private void saveKeymapFile(String json) {
        try {
            File file = new File(getFilesDir(), KEYMAP_FILENAME);
            try (FileOutputStream fos = new FileOutputStream(file)) {
                fos.write(json.getBytes(StandardCharsets.UTF_8));
            }
        } catch (Exception ignored) {}
    }

    private void saveAndApplyKeymap(String json) {
        try {
            KeymapParser.KeymapData parsed = KeymapParser.parse(json);
            saveKeymapFile(json);
            loadedNodesCount = parsed.totalCount();
            if (overlayView != null && !editModeActive) {
                overlayView.setKeymapData(parsed);
            }
        } catch (Exception ignored) {}
    }

    private void sendLineAsync(String line) {
        new Thread(() -> sendLineSync(line), "OverlayTcpSend").start();
    }

    private void sendLineSync(String line) {
        synchronized (writerLock) {
            if (activeWriter == null) return;
            try {
                activeWriter.write(line + "\n");
                activeWriter.flush();
            } catch (Exception ignored) {}
        }
    }

    private void startTcpServer() {
        serverRunning = true;
        serverThread = new Thread(() -> {
            try {
                serverSocket = new ServerSocket(SERVER_PORT, 4, InetAddress.getByName("127.0.0.1"));
                while (serverRunning) {
                    Socket client = serverSocket.accept();
                    handleClient(client);
                }
            } catch (Exception ignored) {
            } finally {
                desktopConnected = false;
                if (overlayView != null) overlayView.updateDesktopLink(false);
            }
        }, "OverlayTcpServer");
        serverThread.setDaemon(true);
        serverThread.start();
    }

    private void stopTcpServer() {
        serverRunning = false;
        if (serverSocket != null) {
            try { serverSocket.close(); } catch (Exception ignored) {}
            serverSocket = null;
        }
    }

    private void handleClient(Socket socket) {
        desktopConnected = true;
        if (overlayView != null) overlayView.updateDesktopLink(true);
        try {
            socket.setTcpNoDelay(true);
            BufferedReader reader = new BufferedReader(
                    new InputStreamReader(socket.getInputStream(), StandardCharsets.UTF_8));
            BufferedWriter writer = new BufferedWriter(
                    new OutputStreamWriter(socket.getOutputStream(), StandardCharsets.UTF_8));
            synchronized (writerLock) {
                activeWriter = writer;
            }

            SharedPreferences prefs = getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
            String line;
            while (serverRunning && (line = reader.readLine()) != null) {
                if (line.isEmpty()) continue;
                if (line.startsWith("C ")) {
                    String[] parts = line.split(" ");
                    if (parts.length >= 4 && overlayView != null) {
                        float x = Float.parseFloat(parts[1]);
                        float y = Float.parseFloat(parts[2]);
                        boolean active = "1".equals(parts[3]);
                        overlayView.updateCursor(x, y, active);
                    }
                } else if (line.equals("P")) {
                    Point sz = getRealDisplaySize();
                    int rot = getDisplayRotation();
                    sendLineSync("PONG " + sz.x + " " + sz.y + " " + rot);
                } else if (line.startsWith("K ")) {
                    String b64 = line.substring(2).trim();
                    byte[] decoded = Base64.decode(b64, Base64.DEFAULT);
                    String json = new String(decoded, StandardCharsets.UTF_8);
                    saveAndApplyKeymap(json);
                    sendLineSync("OK KEYMAP " + loadedNodesCount);
                } else if (line.startsWith("R ")) {
                    // v3 Recoil Telemetry: R <STATE> <SCOPE> <PULL_Y_INT> <PRESET_B64>
                    String[] parts = line.split(" ", 5);
                    if (parts.length >= 5) {
                        recoilState = parts[1];
                        recoilScope = parts[2];
                        try { recoilPullRate = Integer.parseInt(parts[3]); } catch (Exception ignored) { recoilPullRate = 0; }
                        try {
                            byte[] dec = Base64.decode(parts[4].trim(), Base64.DEFAULT);
                            recoilPresetName = new String(dec, StandardCharsets.UTF_8);
                        } catch (Exception ignored) {
                            recoilPresetName = parts[4].trim();
                        }
                        if (overlayView != null) {
                            overlayView.updateRecoilTelemetry(recoilState, recoilScope, recoilPullRate, recoilPresetName);
                        }
                    }
                } else if (line.startsWith("PROFILES ")) {
                    String rest = line.substring(9).trim();
                    int sp = rest.indexOf(' ');
                    if (sp > 0) {
                        activeProfileName = rest.substring(0, sp).trim();
                        String csv = rest.substring(sp + 1).trim();
                        availableProfiles = csv.isEmpty() ? new String[0] : csv.split(",");
                    }
                } else if (line.startsWith("SAVED ")) {
                    String msg = line.substring(6).trim();
                    lastSyncMessage = msg;
                    final String toastText = "AUTO_APPLIED".equals(msg)
                            ? "QtScrcpy Plus: Tersimpan & langsung aktif!"
                            : "Tersimpan ke " + activeProfileName + " (" + msg + ")";
                    mainHandler.post(() -> Toast.makeText(OverlayService.this, toastText, Toast.LENGTH_SHORT).show());
                } else if (line.startsWith("E ")) {
                    boolean edit = "1".equals(line.substring(2).trim());
                    mainHandler.post(() -> setEditMode(edit));
                } else if (line.startsWith("O ")) {
                    float alpha = Float.parseFloat(line.substring(2).trim());
                    prefs.edit().putFloat(KEY_LAYOUT_OPACITY, alpha).apply();
                    if (overlayView != null) overlayView.setLayoutOpacity(alpha);
                } else if (line.startsWith("CO ")) {
                    float alpha = Float.parseFloat(line.substring(3).trim());
                    prefs.edit().putFloat(KEY_CURSOR_OPACITY, alpha).apply();
                    if (overlayView != null) overlayView.setCursorOpacity(alpha);
                } else if (line.startsWith("S ")) {
                    float scale = Float.parseFloat(line.substring(2).trim());
                    prefs.edit().putFloat(KEY_CURSOR_SCALE, scale).apply();
                    if (overlayView != null) overlayView.setCursorScale(scale);
                } else if (line.startsWith("BS ")) {
                    float scale = Float.parseFloat(line.substring(3).trim());
                    prefs.edit().putFloat(KEY_BADGE_SCALE, scale).apply();
                    if (overlayView != null) overlayView.setBadgeScale(scale);
                } else if (line.startsWith("L ")) {
                    boolean vis = "1".equals(line.substring(2).trim());
                    prefs.edit().putBoolean(KEY_LAYOUT_VISIBLE, vis).apply();
                    if (overlayView != null) overlayView.setLayoutVisible(vis);
                } else if (line.startsWith("CAPTURED_KEY ")) {
                    String rest = line.substring(13).trim();
                    int sp = rest.indexOf(' ');
                    final String rawKey = sp > 0 ? rest.substring(0, sp).trim() : rest;
                    final String lbl = sp > 0 ? rest.substring(sp + 1).trim() : KeymapParser.formatKey(rawKey);
                    mainHandler.post(() -> {
                        if (editModeActive && !rawKey.isEmpty()) {
                            applyPickedKey(rawKey, lbl);
                        }
                    });
                } else if (line.startsWith("V ")) {
                    boolean vis = "1".equals(line.substring(2).trim());
                    prefs.edit().putBoolean(KEY_CURSOR_ENABLED, vis).apply();
                    if (overlayView != null) overlayView.setCursorEnabled(vis);
                }
            }
        } catch (Exception ignored) {
        } finally {
            synchronized (writerLock) {
                activeWriter = null;
            }
            desktopConnected = false;
            recoilState = "STANDBY";
            if (overlayView != null) {
                overlayView.updateDesktopLink(false);
                overlayView.updateCursor(0.5f, 0.5f, false);
            }
            try { socket.close(); } catch (Exception ignored) {}
        }
    }

    private void createNotificationChannel() {
        NotificationChannel channel = new NotificationChannel(
                CHANNEL_ID,
                "QtScrcpy Plus Companion",
                NotificationManager.IMPORTANCE_LOW
        );
        channel.setDescription("Status HUD Keymap, Recoil Badge & USB Sync QtScrcpy Plus");
        NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
        if (nm != null) nm.createNotificationChannel(channel);
    }

    private Notification buildNotification() {
        Intent openIntent = new Intent(this, MainActivity.class);
        PendingIntent openPi = PendingIntent.getActivity(this, 0, openIntent, PendingIntent.FLAG_IMMUTABLE);

        Intent editIntent = new Intent(this, OverlayService.class);
        editIntent.setAction(ACTION_TOGGLE_EDIT);
        PendingIntent editPi = PendingIntent.getService(this, 1, editIntent, PendingIntent.FLAG_IMMUTABLE);

        Intent toggleIntent = new Intent(this, OverlayService.class);
        toggleIntent.setAction(ACTION_TOGGLE_LAYOUT);
        PendingIntent togglePi = PendingIntent.getService(this, 2, toggleIntent, PendingIntent.FLAG_IMMUTABLE);

        Intent stopIntent = new Intent(this, OverlayService.class);
        stopIntent.setAction(ACTION_STOP);
        PendingIntent stopPi = PendingIntent.getService(this, 3, stopIntent, PendingIntent.FLAG_IMMUTABLE);

        return new Notification.Builder(this, CHANNEL_ID)
                .setContentTitle("QtScrcpy Plus Companion • Aktif")
                .setContentText(activeProfileName + " • USB TCP :" + SERVER_PORT + " • by xDiego1st")
                .setSmallIcon(android.R.drawable.ic_menu_compass)
                .setOngoing(true)
                .setContentIntent(openPi)
                .addAction(new Notification.Action.Builder(null, "Edit HUD", editPi).build())
                .addAction(new Notification.Action.Builder(null, "HUD ON/OFF", togglePi).build())
                .addAction(new Notification.Action.Builder(null, "Stop", stopPi).build())
                .build();
    }
}
