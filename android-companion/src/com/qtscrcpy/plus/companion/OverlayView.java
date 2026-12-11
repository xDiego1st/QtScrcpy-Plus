package com.qtscrcpy.plus.companion;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.DashPathEffect;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;

import java.util.ArrayDeque;
import java.util.Deque;

public final class OverlayView extends View {

    public static final int BADGE_STYLE_RING = 0;
    public static final int BADGE_STYLE_GLASS = 1;
    public static final int BADGE_STYLE_MINIMAL = 2;
    public static final int BADGE_STYLE_EMERALD = 3;

    public static final int CURSOR_ARROW_WHITE = 0;
    public static final int CURSOR_ARROW_CYAN = 1;
    public static final int CURSOR_CROSSHAIR = 2;
    public static final int CURSOR_DOT_NEON = 3;

    public interface EditListener {
        void onSelectionChanged(String title, float x, float y, boolean canDelete);
    }

    private enum DragKind {
        NONE, CLICK, WHEEL_CENTER, WHEEL_LEFT, WHEEL_RIGHT, WHEEL_UP, WHEEL_DOWN, DRAG_START, DRAG_END, AIM
    }

    private final float density;

    private final Paint badgeFillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint badgeEmeraldFillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint badgeEmeraldStrokePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint badgeGlassRimPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint badgeStrokePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint badgeSwitchStrokePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint badgeEyesStrokePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint selectedHaloPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint labelTextPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint captionTextPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint captionBgPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private final Paint wheelFillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint wheelStrokePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint wheelCrossPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint dragLinePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint aimPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private final Paint editBorderPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint guideLinePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint snapGridPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private final Paint cursorFillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint cursorStrokePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint cursorGlowPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path cursorPath = new Path();
    private final RectF tempRect = new RectF();

    // Tactical Recoil HUD Pill paints
    private final Paint recoilBgPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint recoilBorderPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint recoilDotPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint recoilTextPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private volatile KeymapParser.KeymapData keymapData = null;
    private volatile boolean layoutVisible = true;
    private volatile float layoutOpacity = 0.42f;
    private volatile float badgeScale = 1.0f;
    private volatile int badgeStyle = BADGE_STYLE_RING;
    private volatile boolean showCaptions = false;
    private volatile boolean snapGridEnabled = true;

    private volatile boolean cursorEnabled = true;
    private volatile boolean cursorActive = false;
    private volatile float cursorX = 0.5f;
    private volatile float cursorY = 0.5f;
    private volatile float cursorOpacity = 0.92f;
    private volatile float cursorScale = 1.0f;
    private volatile int cursorStyle = CURSOR_ARROW_CYAN;

    // Tactical Recoil HUD state synced from QtScrcpy Plus Desktop
    private volatile boolean recoilHudVisible = true;
    private volatile boolean desktopLinked = false;
    private volatile String recoilState = "STANDBY";
    private volatile String recoilScope = "1x";
    private volatile int recoilPullRate = 0;
    private volatile String recoilPreset = "default";

    private volatile boolean editMode = false;
    private EditListener editListener = null;

    // Undo history stack (UI thread only)
    private final Deque<KeymapParser.KeymapData> undoStack = new ArrayDeque<>();
    private static final int MAX_UNDO = 20;

    // Selection & drag state (UI thread only)
    private DragKind activeKind = DragKind.NONE;
    private KeymapParser.ClickNode selClick = null;
    private KeymapParser.SteerWheelNode selWheel = null;
    private KeymapParser.DragNode selDrag = null;
    private boolean isDraggingNow = false;
    private float guideX = -1f;
    private float guideY = -1f;

    public OverlayView(Context context) {
        super(context);
        this.density = context.getResources().getDisplayMetrics().density;

        badgeFillPaint.setStyle(Paint.Style.FILL);
        badgeFillPaint.setColor(Color.rgb(13, 20, 34));

        badgeEmeraldFillPaint.setStyle(Paint.Style.FILL);
        badgeEmeraldFillPaint.setColor(Color.rgb(6, 46, 36));

        badgeEmeraldStrokePaint.setStyle(Paint.Style.STROKE);
        badgeEmeraldStrokePaint.setStrokeWidth(1.8f * density);
        badgeEmeraldStrokePaint.setColor(Color.rgb(52, 211, 153));

        badgeGlassRimPaint.setStyle(Paint.Style.STROKE);
        badgeGlassRimPaint.setStrokeWidth(1.0f * density);
        badgeGlassRimPaint.setColor(Color.rgb(220, 240, 255));

        badgeStrokePaint.setStyle(Paint.Style.STROKE);
        badgeStrokePaint.setStrokeWidth(1.7f * density);
        badgeStrokePaint.setColor(Color.rgb(56, 189, 248)); // Cyber Cyan

        badgeSwitchStrokePaint.setStyle(Paint.Style.STROKE);
        badgeSwitchStrokePaint.setStrokeWidth(1.8f * density);
        badgeSwitchStrokePaint.setColor(Color.rgb(251, 191, 36)); // Tactical Amber

        badgeEyesStrokePaint.setStyle(Paint.Style.STROKE);
        badgeEyesStrokePaint.setStrokeWidth(1.7f * density);
        badgeEyesStrokePaint.setColor(Color.rgb(52, 211, 153)); // Neon Emerald

        selectedHaloPaint.setStyle(Paint.Style.STROKE);
        selectedHaloPaint.setStrokeWidth(2.6f * density);
        selectedHaloPaint.setColor(Color.rgb(250, 204, 21));

        labelTextPaint.setColor(Color.WHITE);
        labelTextPaint.setTextAlign(Paint.Align.CENTER);
        labelTextPaint.setTypeface(Typeface.create(Typeface.MONOSPACE, Typeface.BOLD));

        captionTextPaint.setColor(Color.rgb(226, 232, 240));
        captionTextPaint.setTextAlign(Paint.Align.CENTER);
        captionTextPaint.setTypeface(Typeface.create(Typeface.SANS_SERIF, Typeface.NORMAL));
        captionTextPaint.setTextSize(8.5f * density);

        captionBgPaint.setStyle(Paint.Style.FILL);
        captionBgPaint.setColor(Color.rgb(10, 14, 22));

        wheelFillPaint.setStyle(Paint.Style.FILL);
        wheelFillPaint.setColor(Color.rgb(14, 24, 38));

        wheelStrokePaint.setStyle(Paint.Style.STROKE);
        wheelStrokePaint.setStrokeWidth(1.5f * density);
        wheelStrokePaint.setColor(Color.rgb(56, 189, 248));

        wheelCrossPaint.setStyle(Paint.Style.STROKE);
        wheelCrossPaint.setStrokeWidth(1.0f * density);
        wheelCrossPaint.setColor(Color.rgb(148, 210, 255));

        dragLinePaint.setStyle(Paint.Style.STROKE);
        dragLinePaint.setStrokeWidth(2.0f * density);
        dragLinePaint.setColor(Color.rgb(251, 146, 60));

        aimPaint.setStyle(Paint.Style.STROKE);
        aimPaint.setStrokeWidth(1.4f * density);
        aimPaint.setColor(Color.rgb(244, 63, 94));

        editBorderPaint.setStyle(Paint.Style.STROKE);
        editBorderPaint.setStrokeWidth(2.5f * density);
        editBorderPaint.setColor(Color.argb(200, 56, 189, 248));
        editBorderPaint.setPathEffect(new DashPathEffect(new float[]{12f * density, 8f * density}, 0));

        guideLinePaint.setStyle(Paint.Style.STROKE);
        guideLinePaint.setStrokeWidth(1.1f * density);
        guideLinePaint.setColor(Color.argb(175, 52, 211, 153));
        guideLinePaint.setPathEffect(new DashPathEffect(new float[]{6f * density, 6f * density}, 0));

        snapGridPaint.setStyle(Paint.Style.STROKE);
        snapGridPaint.setStrokeWidth(0.75f * density);
        snapGridPaint.setColor(Color.argb(42, 56, 189, 248));

        cursorFillPaint.setStyle(Paint.Style.FILL);
        cursorStrokePaint.setStyle(Paint.Style.STROKE);
        cursorStrokePaint.setStrokeWidth(1.6f * density);
        cursorStrokePaint.setStrokeJoin(Paint.Join.ROUND);

        cursorGlowPaint.setStyle(Paint.Style.STROKE);
        cursorGlowPaint.setStrokeWidth(2.2f * density);

        recoilBgPaint.setStyle(Paint.Style.FILL);
        recoilBgPaint.setColor(Color.argb(205, 11, 16, 28));
        recoilBorderPaint.setStyle(Paint.Style.STROKE);
        recoilBorderPaint.setStrokeWidth(1.3f * density);
        recoilDotPaint.setStyle(Paint.Style.FILL);
        recoilTextPaint.setColor(Color.rgb(241, 245, 249));
        recoilTextPaint.setTextSize(10.5f * density);
        recoilTextPaint.setTypeface(Typeface.create(Typeface.MONOSPACE, Typeface.BOLD));
    }

    public void setEditListener(EditListener listener) {
        this.editListener = listener;
    }

    public void setKeymapData(KeymapParser.KeymapData data) {
        this.keymapData = data;
        clearSelection();
        postInvalidate();
    }

    public KeymapParser.KeymapData getKeymapData() {
        return this.keymapData;
    }

    public void setLayoutVisible(boolean visible) {
        this.layoutVisible = visible;
        postInvalidate();
    }

    public void setLayoutOpacity(float opacity) {
        this.layoutOpacity = clamp(opacity, 0f, 1f);
        postInvalidate();
    }

    public void setBadgeScale(float scale) {
        this.badgeScale = clamp(scale, 0.6f, 1.6f);
        postInvalidate();
    }

    public void setBadgeStyle(int style) {
        this.badgeStyle = style;
        postInvalidate();
    }

    public void setShowCaptions(boolean show) {
        this.showCaptions = show;
        postInvalidate();
    }

    public void setSnapGridEnabled(boolean enabled) {
        this.snapGridEnabled = enabled;
        postInvalidate();
    }

    public boolean isSnapGridEnabled() {
        return this.snapGridEnabled;
    }

    public void setCursorEnabled(boolean enabled) {
        this.cursorEnabled = enabled;
        postInvalidate();
    }

    public void setCursorOpacity(float opacity) {
        this.cursorOpacity = clamp(opacity, 0.05f, 1f);
        postInvalidate();
    }

    public void setCursorScale(float scale) {
        this.cursorScale = clamp(scale, 0.5f, 2.5f);
        postInvalidate();
    }

    public void setCursorStyle(int style) {
        this.cursorStyle = style;
        postInvalidate();
    }

    public void setRecoilHudVisible(boolean visible) {
        this.recoilHudVisible = visible;
        postInvalidate();
    }

    public void updateDesktopLink(boolean connected) {
        this.desktopLinked = connected;
        postInvalidate();
    }

    public void updateRecoilTelemetry(String state, String scope, int pullRate, String preset) {
        this.recoilState = state != null ? state : "STANDBY";
        this.recoilScope = scope != null ? scope : "1x";
        this.recoilPullRate = pullRate;
        this.recoilPreset = preset != null ? preset : "default";
        postInvalidate();
    }

    public void setEditMode(boolean enabled) {
        this.editMode = enabled;
        if (enabled) {
            undoStack.clear();
        } else {
            clearSelection();
            undoStack.clear();
        }
        postInvalidate();
    }

    public void pushUndoSnapshot() {
        KeymapParser.KeymapData cur = this.keymapData;
        if (cur == null) return;
        if (undoStack.size() >= MAX_UNDO) {
            undoStack.removeLast();
        }
        undoStack.push(cur.deepCopy());
    }

    public boolean undoLastEdit() {
        if (undoStack.isEmpty()) return false;
        KeymapParser.KeymapData prev = undoStack.pop();
        if (prev != null) {
            this.keymapData = prev;
            clearSelection();
            if (editListener != null) {
                editListener.onSelectionChanged("Undo berhasil (" + undoStack.size() + " sisa)", -1f, -1f, false);
            }
            invalidate();
            return true;
        }
        return false;
    }

    public void selectClickNode(KeymapParser.ClickNode node) {
        clearSelection();
        if (node != null) {
            activeKind = DragKind.CLICK;
            selClick = node;
            notifySelection();
            postInvalidate();
        }
    }

    public void selectDragNode(KeymapParser.DragNode node) {
        clearSelection();
        if (node != null) {
            activeKind = DragKind.DRAG_START;
            selDrag = node;
            notifySelection();
            postInvalidate();
        }
    }

    public boolean canRebindSelected() {
        return (activeKind == DragKind.CLICK && selClick != null)
                || ((activeKind == DragKind.DRAG_START || activeKind == DragKind.DRAG_END) && selDrag != null);
    }

    public boolean rebindSelected(String newRawKey) {
        if (newRawKey == null || newRawKey.isEmpty()) return false;
        if (activeKind == DragKind.CLICK && selClick != null) {
            pushUndoSnapshot();
            selClick.rebindKey(newRawKey);
            notifySelection();
            invalidate();
            return true;
        }
        if ((activeKind == DragKind.DRAG_START || activeKind == DragKind.DRAG_END) && selDrag != null) {
            pushUndoSnapshot();
            selDrag.rebindKey(newRawKey);
            notifySelection();
            invalidate();
            return true;
        }
        return false;
    }

    public void clearSelection() {
        activeKind = DragKind.NONE;
        selClick = null;
        selWheel = null;
        selDrag = null;
        isDraggingNow = false;
        guideX = -1f;
        guideY = -1f;
    }

    public void nudgeSelected(float dx, float dy) {
        KeymapParser.KeymapData data = this.keymapData;
        if (data == null || activeKind == DragKind.NONE) return;
        pushUndoSnapshot();
        switch (activeKind) {
            case CLICK:
                if (selClick != null) {
                    selClick.x = clamp(selClick.x + dx, 0.01f, 0.99f);
                    selClick.y = clamp(selClick.y + dy, 0.01f, 0.99f);
                    selClick.syncToJson();
                }
                break;
            case WHEEL_CENTER:
                if (selWheel != null) {
                    selWheel.centerX = clamp(selWheel.centerX + dx, 0.05f, 0.95f);
                    selWheel.centerY = clamp(selWheel.centerY + dy, 0.05f, 0.95f);
                    selWheel.syncToJson();
                }
                break;
            case WHEEL_LEFT:
                if (selWheel != null) {
                    selWheel.leftOffset = clamp(selWheel.leftOffset - dx, 0.03f, 0.35f);
                    selWheel.syncToJson();
                }
                break;
            case WHEEL_RIGHT:
                if (selWheel != null) {
                    selWheel.rightOffset = clamp(selWheel.rightOffset + dx, 0.03f, 0.35f);
                    selWheel.syncToJson();
                }
                break;
            case WHEEL_UP:
                if (selWheel != null) {
                    selWheel.upOffset = clamp(selWheel.upOffset - dy, 0.03f, 0.35f);
                    selWheel.syncToJson();
                }
                break;
            case WHEEL_DOWN:
                if (selWheel != null) {
                    selWheel.downOffset = clamp(selWheel.downOffset + dy, 0.03f, 0.35f);
                    selWheel.syncToJson();
                }
                break;
            case DRAG_START:
                if (selDrag != null) {
                    selDrag.startX = clamp(selDrag.startX + dx, 0.01f, 0.99f);
                    selDrag.startY = clamp(selDrag.startY + dy, 0.01f, 0.99f);
                    selDrag.syncToJson();
                }
                break;
            case DRAG_END:
                if (selDrag != null) {
                    selDrag.endX = clamp(selDrag.endX + dx, 0.01f, 0.99f);
                    selDrag.endY = clamp(selDrag.endY + dy, 0.01f, 0.99f);
                    selDrag.syncToJson();
                }
                break;
            case AIM:
                data.aimX = clamp(data.aimX + dx, 0.01f, 0.99f);
                data.aimY = clamp(data.aimY + dy, 0.01f, 0.99f);
                data.syncAllToJson();
                break;
            default:
                break;
        }
        notifySelection();
        invalidate();
    }

    public boolean deleteSelected() {
        KeymapParser.KeymapData data = this.keymapData;
        if (data == null) return false;
        if (activeKind == DragKind.CLICK && selClick != null && !selClick.isSmallEyes) {
            pushUndoSnapshot();
            boolean ok = data.removeClickNode(selClick);
            if (ok) {
                clearSelection();
                if (editListener != null) {
                    editListener.onSelectionChanged("Tombol dihapus", -1f, -1f, false);
                }
                invalidate();
            }
            return ok;
        }
        if ((activeKind == DragKind.DRAG_START || activeKind == DragKind.DRAG_END) && selDrag != null) {
            pushUndoSnapshot();
            boolean ok = data.removeDragNode(selDrag);
            if (ok) {
                clearSelection();
                if (editListener != null) {
                    editListener.onSelectionChanged("Drag dihapus", -1f, -1f, false);
                }
                invalidate();
            }
            return ok;
        }
        return false;
    }

    public void updateCursor(float x, float y, boolean active) {
        this.cursorX = clamp(x, 0f, 1f);
        this.cursorY = clamp(y, 0f, 1f);
        this.cursorActive = active;
        postInvalidateOnAnimation();
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        if (!editMode) return false;
        KeymapParser.KeymapData data = this.keymapData;
        int w = getWidth();
        int h = getHeight();
        if (data == null || w <= 0 || h <= 0) return false;

        float tx = event.getX();
        float ty = event.getY();
        float nx = clamp(tx / w, 0.015f, 0.985f);
        float ny = clamp(ty / h, 0.015f, 0.985f);
        if (snapGridEnabled) {
            nx = Math.round(nx * 100f) / 100f;
            ny = Math.round(ny * 100f) / 100f;
        }

        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                pickTarget(data, tx, ty, w, h);
                isDraggingNow = (activeKind != DragKind.NONE);
                if (isDraggingNow) {
                    pushUndoSnapshot();
                    guideX = tx;
                    guideY = ty;
                } else {
                    guideX = -1f;
                    guideY = -1f;
                }
                notifySelection();
                invalidate();
                return true;

            case MotionEvent.ACTION_MOVE:
                if (isDraggingNow) {
                    applyDrag(data, nx, ny);
                    guideX = nx * w;
                    guideY = ny * h;
                    notifySelection();
                    invalidate();
                }
                return true;

            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL:
                isDraggingNow = false;
                guideX = -1f;
                guideY = -1f;
                if (data != null) data.syncAllToJson();
                invalidate();
                return true;
        }
        return true;
    }

    private void pickTarget(KeymapParser.KeymapData data, float tx, float ty, int w, int h) {
        clearSelection();
        float hitRadius = 28f * density * badgeScale;
        float bestDist = hitRadius;

        for (int i = data.clickNodes.size() - 1; i >= 0; i--) {
            KeymapParser.ClickNode cn = data.clickNodes.get(i);
            float dist = hypot(tx - cn.x * w, ty - cn.y * h);
            if (dist < bestDist) {
                bestDist = dist;
                activeKind = DragKind.CLICK;
                selClick = cn;
                selWheel = null;
                selDrag = null;
            }
        }

        for (int i = 0; i < data.steerWheels.size(); i++) {
            KeymapParser.SteerWheelNode sw = data.steerWheels.get(i);
            float cx = sw.centerX * w;
            float cy = sw.centerY * h;

            float dL = hypot(tx - (cx - sw.leftOffset * w), ty - cy);
            if (dL < bestDist) {
                bestDist = dL;
                activeKind = DragKind.WHEEL_LEFT;
                selWheel = sw;
                selClick = null;
                selDrag = null;
            }
            float dR = hypot(tx - (cx + sw.rightOffset * w), ty - cy);
            if (dR < bestDist) {
                bestDist = dR;
                activeKind = DragKind.WHEEL_RIGHT;
                selWheel = sw;
                selClick = null;
                selDrag = null;
            }
            float dU = hypot(tx - cx, ty - (cy - sw.upOffset * h));
            if (dU < bestDist) {
                bestDist = dU;
                activeKind = DragKind.WHEEL_UP;
                selWheel = sw;
                selClick = null;
                selDrag = null;
            }
            float dD = hypot(tx - cx, ty - (cy + sw.downOffset * h));
            if (dD < bestDist) {
                bestDist = dD;
                activeKind = DragKind.WHEEL_DOWN;
                selWheel = sw;
                selClick = null;
                selDrag = null;
            }
            float dC = hypot(tx - cx, ty - cy);
            if (dC < Math.max(bestDist, 36f * density)) {
                if (activeKind == DragKind.NONE || dC < bestDist) {
                    bestDist = dC;
                    activeKind = DragKind.WHEEL_CENTER;
                    selWheel = sw;
                    selClick = null;
                    selDrag = null;
                }
            }
        }

        for (int i = 0; i < data.dragNodes.size(); i++) {
            KeymapParser.DragNode dn = data.dragNodes.get(i);
            float dS = hypot(tx - dn.startX * w, ty - dn.startY * h);
            if (dS < bestDist) {
                bestDist = dS;
                activeKind = DragKind.DRAG_START;
                selDrag = dn;
                selClick = null;
                selWheel = null;
            }
            float dE = hypot(tx - dn.endX * w, ty - dn.endY * h);
            if (dE < bestDist) {
                bestDist = dE;
                activeKind = DragKind.DRAG_END;
                selDrag = dn;
                selClick = null;
                selWheel = null;
            }
        }

        if (data.hasAimAnchor) {
            float dA = hypot(tx - data.aimX * w, ty - data.aimY * h);
            if (dA < bestDist) {
                activeKind = DragKind.AIM;
                selClick = null;
                selWheel = null;
                selDrag = null;
            }
        }
    }

    private void applyDrag(KeymapParser.KeymapData data, float nx, float ny) {
        switch (activeKind) {
            case CLICK:
                if (selClick != null) {
                    selClick.x = nx;
                    selClick.y = ny;
                }
                break;
            case WHEEL_CENTER:
                if (selWheel != null) {
                    selWheel.centerX = clamp(nx, 0.05f, 0.95f);
                    selWheel.centerY = clamp(ny, 0.05f, 0.95f);
                }
                break;
            case WHEEL_LEFT:
                if (selWheel != null) selWheel.leftOffset = clamp(selWheel.centerX - nx, 0.03f, 0.35f);
                break;
            case WHEEL_RIGHT:
                if (selWheel != null) selWheel.rightOffset = clamp(nx - selWheel.centerX, 0.03f, 0.35f);
                break;
            case WHEEL_UP:
                if (selWheel != null) selWheel.upOffset = clamp(selWheel.centerY - ny, 0.03f, 0.35f);
                break;
            case WHEEL_DOWN:
                if (selWheel != null) selWheel.downOffset = clamp(ny - selWheel.centerY, 0.03f, 0.35f);
                break;
            case DRAG_START:
                if (selDrag != null) {
                    selDrag.startX = nx;
                    selDrag.startY = ny;
                }
                break;
            case DRAG_END:
                if (selDrag != null) {
                    selDrag.endX = nx;
                    selDrag.endY = ny;
                }
                break;
            case AIM:
                data.aimX = nx;
                data.aimY = ny;
                break;
            default:
                break;
        }
    }

    private void notifySelection() {
        if (editListener == null) return;
        KeymapParser.KeymapData data = this.keymapData;
        if (data == null || activeKind == DragKind.NONE) {
            editListener.onSelectionChanged("Sentuh & geser tombol di layar", -1f, -1f, false);
            return;
        }
        switch (activeKind) {
            case CLICK:
                if (selClick != null) {
                    String name = selClick.comment.isEmpty()
                            ? selClick.label
                            : selClick.comment + " (" + selClick.label + ")";
                    editListener.onSelectionChanged(name, selClick.x, selClick.y, !selClick.isSmallEyes);
                }
                break;
            case WHEEL_CENTER:
                if (selWheel != null)
                    editListener.onSelectionChanged(selWheel.comment + " (Center)", selWheel.centerX, selWheel.centerY, false);
                break;
            case WHEEL_LEFT:
                if (selWheel != null)
                    editListener.onSelectionChanged("WASD Left", selWheel.leftOffset, selWheel.centerY, false);
                break;
            case WHEEL_RIGHT:
                if (selWheel != null)
                    editListener.onSelectionChanged("WASD Right", selWheel.rightOffset, selWheel.centerY, false);
                break;
            case WHEEL_UP:
                if (selWheel != null)
                    editListener.onSelectionChanged("WASD Up", selWheel.centerX, selWheel.upOffset, false);
                break;
            case WHEEL_DOWN:
                if (selWheel != null)
                    editListener.onSelectionChanged("WASD Down", selWheel.centerX, selWheel.downOffset, false);
                break;
            case DRAG_START:
                if (selDrag != null)
                    editListener.onSelectionChanged("Drag Start (" + selDrag.label + ")", selDrag.startX, selDrag.startY, true);
                break;
            case DRAG_END:
                if (selDrag != null)
                    editListener.onSelectionChanged("Drag End (" + selDrag.label + ")", selDrag.endX, selDrag.endY, true);
                break;
            case AIM:
                editListener.onSelectionChanged("Aim Anchor (360° Camera)", data.aimX, data.aimY, false);
                break;
            default:
                break;
        }
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        int w = getWidth();
        int h = getHeight();
        if (w <= 0 || h <= 0) return;

        if (editMode) {
            if (snapGridEnabled) {
                for (int gx = 1; gx < 10; gx++) {
                    float x = (w * gx) / 10f;
                    canvas.drawLine(x, 0, x, h, snapGridPaint);
                }
                for (int gy = 1; gy < 10; gy++) {
                    float y = (h * gy) / 10f;
                    canvas.drawLine(0, y, w, y, snapGridPaint);
                }
            }
            float m = 3f * density;
            canvas.drawRect(m, m, w - m, h - m, editBorderPaint);
            if (isDraggingNow && guideX >= 0 && guideY >= 0) {
                canvas.drawLine(0, guideY, w, guideY, guideLinePaint);
                canvas.drawLine(guideX, 0, guideX, h, guideLinePaint);
            }
        }

        KeymapParser.KeymapData data = this.keymapData;
        float effectiveOpacity = editMode ? Math.max(layoutOpacity, 0.84f) : layoutOpacity;
        if ((layoutVisible || editMode) && data != null && effectiveOpacity > 0.01f) {
            drawKeymap(canvas, data, w, h, effectiveOpacity);
        }

        if (!editMode && recoilHudVisible && desktopLinked && !"STANDBY".equalsIgnoreCase(recoilState)) {
            drawRecoilHudPill(canvas, w);
        }

        if (!editMode && cursorEnabled && cursorActive && cursorOpacity > 0.01f) {
            drawCursor(canvas, cursorX * w, cursorY * h, cursorOpacity, cursorScale);
        }
    }

    private void drawRecoilHudPill(Canvas canvas, int w) {
        String stateUpper = recoilState.toUpperCase();
        String shortPreset = recoilPreset.length() > 16 ? recoilPreset.substring(0, 15) + "…" : recoilPreset;
        String text = stateUpper + "  •  " + shortPreset + "  •  " + recoilScope;
        if (recoilPullRate > 0) {
            text += "  •  " + recoilPullRate + "px/s";
        }

        int accentColor;
        if ("FIRING".equals(stateUpper)) {
            accentColor = Color.rgb(244, 63, 94);
        } else if ("ARMED".equals(stateUpper)) {
            accentColor = Color.rgb(52, 211, 153);
        } else {
            accentColor = Color.rgb(56, 189, 248);
        }

        float textW = recoilTextPaint.measureText(text);
        float dotR = 3.8f * density;
        float padH = 12f * density;
        float pillW = textW + padH * 2 + dotR * 3.4f;
        float pillH = 24f * density;
        float left = (w - pillW) * 0.5f;
        float top = 8f * density;

        tempRect.set(left, top, left + pillW, top + pillH);
        recoilBorderPaint.setColor(accentColor);
        recoilDotPaint.setColor(accentColor);
        canvas.drawRoundRect(tempRect, pillH * 0.5f, pillH * 0.5f, recoilBgPaint);
        canvas.drawRoundRect(tempRect, pillH * 0.5f, pillH * 0.5f, recoilBorderPaint);

        float cy = top + pillH * 0.5f;
        canvas.drawCircle(left + padH + dotR * 0.5f, cy, dotR, recoilDotPaint);

        Paint.FontMetrics fm = recoilTextPaint.getFontMetrics();
        float ty = cy - (fm.ascent + fm.descent) * 0.5f;
        canvas.drawText(text, left + padH + dotR * 3.0f, ty, recoilTextPaint);
    }

    private void drawKeymap(Canvas canvas, KeymapParser.KeymapData data, int w, int h, float alpha) {
        labelTextPaint.setTextSize(10.5f * density * badgeScale);
        captionTextPaint.setTextSize(8.2f * density * Math.min(1.25f, badgeScale));

        int fillAlpha = badgeStyle == BADGE_STYLE_GLASS ? Math.round(115 * alpha) : Math.round(168 * alpha);
        int strokeAlpha = Math.round(240 * alpha);
        int textAlpha = Math.round(255 * alpha);

        badgeFillPaint.setAlpha(fillAlpha);
        badgeEmeraldFillPaint.setAlpha(Math.round(180 * alpha));
        badgeEmeraldStrokePaint.setAlpha(strokeAlpha);
        badgeGlassRimPaint.setAlpha(Math.round(115 * alpha));
        badgeStrokePaint.setAlpha(strokeAlpha);
        badgeSwitchStrokePaint.setAlpha(strokeAlpha);
        badgeEyesStrokePaint.setAlpha(strokeAlpha);
        labelTextPaint.setAlpha(textAlpha);
        captionTextPaint.setAlpha(Math.round(230 * alpha));
        captionBgPaint.setAlpha(Math.round(145 * alpha));

        wheelFillPaint.setAlpha(Math.round(80 * alpha));
        wheelStrokePaint.setAlpha(Math.round(205 * alpha));
        wheelCrossPaint.setAlpha(Math.round(115 * alpha));
        dragLinePaint.setAlpha(Math.round(215 * alpha));
        aimPaint.setAlpha(Math.round(185 * alpha));

        for (int i = 0; i < data.steerWheels.size(); i++) {
            KeymapParser.SteerWheelNode sw = data.steerWheels.get(i);
            float cx = sw.centerX * w;
            float cy = sw.centerY * h;
            float rx = Math.max(24f * density, ((sw.leftOffset + sw.rightOffset) * 0.5f) * w);
            float ry = Math.max(24f * density, ((sw.upOffset + sw.downOffset) * 0.5f) * h);

            tempRect.set(cx - rx, cy - ry, cx + rx, cy + ry);
            if (badgeStyle != BADGE_STYLE_MINIMAL) {
                canvas.drawOval(tempRect, wheelFillPaint);
            }
            canvas.drawOval(tempRect, badgeStyle == BADGE_STYLE_EMERALD ? badgeEmeraldStrokePaint : wheelStrokePaint);
            canvas.drawLine(cx - rx * 0.6f, cy, cx + rx * 0.6f, cy, wheelCrossPaint);
            canvas.drawLine(cx, cy - ry * 0.6f, cx, cy + ry * 0.6f, wheelCrossPaint);

            if (editMode && selWheel == sw && activeKind == DragKind.WHEEL_CENTER) {
                canvas.drawCircle(cx, cy, 18f * density * badgeScale, selectedHaloPaint);
            } else if (editMode) {
                canvas.drawCircle(cx, cy, 6f * density, wheelStrokePaint);
            }

            float rSmall = 12.5f * density * badgeScale;
            Paint dirStroke = badgeStyle == BADGE_STYLE_EMERALD ? badgeEmeraldStrokePaint : badgeStrokePaint;
            drawBadge(canvas, cx - sw.leftOffset * w, cy, sw.leftLabel, null, dirStroke, rSmall,
                    editMode && selWheel == sw && activeKind == DragKind.WHEEL_LEFT);
            drawBadge(canvas, cx + sw.rightOffset * w, cy, sw.rightLabel, null, dirStroke, rSmall,
                    editMode && selWheel == sw && activeKind == DragKind.WHEEL_RIGHT);
            drawBadge(canvas, cx, cy - sw.upOffset * h, sw.upLabel, null, dirStroke, rSmall,
                    editMode && selWheel == sw && activeKind == DragKind.WHEEL_UP);
            drawBadge(canvas, cx, cy + sw.downOffset * h, sw.downLabel, null, dirStroke, rSmall,
                    editMode && selWheel == sw && activeKind == DragKind.WHEEL_DOWN);
        }

        for (int i = 0; i < data.dragNodes.size(); i++) {
            KeymapParser.DragNode dn = data.dragNodes.get(i);
            float sx = dn.startX * w;
            float sy = dn.startY * h;
            float ex = dn.endX * w;
            float ey = dn.endY * h;
            canvas.drawLine(sx, sy, ex, ey, dragLinePaint);
            canvas.drawCircle(ex, ey, 5.5f * density * badgeScale, dragLinePaint);
            if (editMode && selDrag == dn && activeKind == DragKind.DRAG_END) {
                canvas.drawCircle(ex, ey, 14f * density * badgeScale, selectedHaloPaint);
            }
            drawBadge(canvas, sx, sy, dn.label, showCaptions ? dn.comment : null,
                    badgeSwitchStrokePaint, 14f * density * badgeScale,
                    editMode && selDrag == dn && activeKind == DragKind.DRAG_START);
        }

        if (data.hasAimAnchor) {
            float ax = data.aimX * w;
            float ay = data.aimY * h;
            float r = 10f * density * badgeScale;
            canvas.drawCircle(ax, ay, r, aimPaint);
            canvas.drawLine(ax - r * 1.45f, ay, ax + r * 1.45f, ay, aimPaint);
            canvas.drawLine(ax, ay - r * 1.45f, ax, ay + r * 1.45f, aimPaint);
            if (editMode && activeKind == DragKind.AIM) {
                canvas.drawCircle(ax, ay, r + 6f * density, selectedHaloPaint);
            }
        }

        for (int i = 0; i < data.clickNodes.size(); i++) {
            KeymapParser.ClickNode cn = data.clickNodes.get(i);
            Paint stroke = cn.isSmallEyes
                    ? badgeEyesStrokePaint
                    : (cn.switchMap
                        ? badgeSwitchStrokePaint
                        : (badgeStyle == BADGE_STYLE_EMERALD ? badgeEmeraldStrokePaint : badgeStrokePaint));
            float radius = (cn.label.length() >= 3 ? 16f : 14f) * density * badgeScale;
            boolean isSel = editMode && activeKind == DragKind.CLICK && selClick == cn;
            String caption = (showCaptions || (editMode && isSel)) ? cn.comment : null;
            drawBadge(canvas, cn.x * w, cn.y * h, cn.label, caption, stroke, radius, isSel);
        }
    }

    private void drawBadge(
            Canvas canvas, float cx, float cy,
            String label, String caption,
            Paint strokePaint, float radius, boolean selected) {

        if (badgeStyle == BADGE_STYLE_RING) {
            canvas.drawCircle(cx, cy, radius, badgeFillPaint);
            canvas.drawCircle(cx, cy, radius, strokePaint);
        } else if (badgeStyle == BADGE_STYLE_GLASS) {
            float rw = Math.max(radius * 1.15f, (label.length() * 4.5f + 10f) * density * badgeScale);
            float rh = radius * 0.92f;
            tempRect.set(cx - rw, cy - rh, cx + rw, cy + rh);
            canvas.drawRoundRect(tempRect, 9f * density, 9f * density, badgeFillPaint);
            canvas.drawRoundRect(tempRect, 9f * density, 9f * density, strokePaint);
            tempRect.inset(1.8f * density, 1.8f * density);
            canvas.drawRoundRect(tempRect, 7f * density, 7f * density, badgeGlassRimPaint);
        } else if (badgeStyle == BADGE_STYLE_EMERALD) {
            float rw = Math.max(radius * 1.12f, (label.length() * 4.6f + 10f) * density * badgeScale);
            float rh = radius * 0.90f;
            tempRect.set(cx - rw, cy - rh, cx + rw, cy + rh);
            canvas.drawRoundRect(tempRect, 6f * density, 6f * density, badgeEmeraldFillPaint);
            canvas.drawRoundRect(tempRect, 6f * density, 6f * density, strokePaint);
        } else {
            if (editMode) {
                canvas.drawCircle(cx, cy, radius, strokePaint);
            }
        }

        if (selected) {
            canvas.drawCircle(cx, cy, radius + 5f * density, selectedHaloPaint);
        }

        if (label != null && !label.isEmpty()) {
            Paint.FontMetrics fm = labelTextPaint.getFontMetrics();
            float textY = cy - (fm.ascent + fm.descent) * 0.5f;
            canvas.drawText(label, cx, textY, labelTextPaint);
        }

        if (caption != null && !caption.isEmpty()) {
            String shortCap = caption.length() > 14 ? caption.substring(0, 13) + "…" : caption;
            float tw = captionTextPaint.measureText(shortCap);
            float capY = cy + radius + 11f * density;
            tempRect.set(cx - tw * 0.5f - 4f * density, capY - 8.5f * density,
                    cx + tw * 0.5f + 4f * density, capY + 3f * density);
            canvas.drawRoundRect(tempRect, 4f * density, 4f * density, captionBgPaint);
            canvas.drawText(shortCap, cx, capY, captionTextPaint);
        }
    }

    private void drawCursor(Canvas canvas, float x, float y, float alpha, float scale) {
        float s = density * scale;
        int aFill = Math.round(255 * alpha);
        int aStroke = Math.round(240 * alpha);

        if (cursorStyle == CURSOR_ARROW_WHITE || cursorStyle == CURSOR_ARROW_CYAN) {
            cursorFillPaint.setColor(cursorStyle == CURSOR_ARROW_CYAN
                    ? Color.rgb(56, 189, 248) : Color.WHITE);
            cursorFillPaint.setAlpha(aFill);
            cursorStrokePaint.setColor(Color.rgb(10, 14, 20));
            cursorStrokePaint.setAlpha(aStroke);

            cursorPath.reset();
            cursorPath.moveTo(x, y);
            cursorPath.lineTo(x, y + 20f * s);
            cursorPath.lineTo(x + 5.2f * s, y + 15.2f * s);
            cursorPath.lineTo(x + 9.2f * s, y + 22.8f * s);
            cursorPath.lineTo(x + 12.2f * s, y + 21.3f * s);
            cursorPath.lineTo(x + 8.3f * s, y + 13.8f * s);
            cursorPath.lineTo(x + 14.8f * s, y + 13.8f * s);
            cursorPath.close();

            canvas.drawPath(cursorPath, cursorFillPaint);
            canvas.drawPath(cursorPath, cursorStrokePaint);
        } else if (cursorStyle == CURSOR_CROSSHAIR) {
            float arm = 9f * s;
            float gap = 3f * s;
            cursorStrokePaint.setColor(Color.rgb(10, 14, 20));
            cursorStrokePaint.setStrokeWidth(3.0f * density);
            cursorStrokePaint.setAlpha(Math.round(180 * alpha));
            drawCrossLines(canvas, x, y, gap, arm, cursorStrokePaint);

            cursorGlowPaint.setColor(Color.rgb(52, 211, 153));
            cursorGlowPaint.setStrokeWidth(1.6f * density);
            cursorGlowPaint.setAlpha(aFill);
            drawCrossLines(canvas, x, y, gap, arm, cursorGlowPaint);

            cursorFillPaint.setColor(Color.WHITE);
            cursorFillPaint.setAlpha(aFill);
            canvas.drawCircle(x, y, 1.8f * s, cursorFillPaint);
            cursorStrokePaint.setStrokeWidth(1.6f * density);
        } else {
            cursorGlowPaint.setColor(Color.rgb(56, 189, 248));
            cursorGlowPaint.setStrokeWidth(2.0f * density);
            cursorGlowPaint.setAlpha(Math.round(185 * alpha));
            canvas.drawCircle(x, y, 8.5f * s, cursorGlowPaint);

            cursorStrokePaint.setColor(Color.rgb(10, 14, 20));
            cursorStrokePaint.setAlpha(aStroke);
            canvas.drawCircle(x, y, 3.6f * s, cursorStrokePaint);

            cursorFillPaint.setColor(Color.rgb(52, 211, 153));
            cursorFillPaint.setAlpha(aFill);
            canvas.drawCircle(x, y, 3.0f * s, cursorFillPaint);
        }
    }

    private static void drawCrossLines(Canvas canvas, float x, float y, float gap, float arm, Paint p) {
        canvas.drawLine(x - arm, y, x - gap, y, p);
        canvas.drawLine(x + gap, y, x + arm, y, p);
        canvas.drawLine(x, y - arm, x, y - gap, p);
        canvas.drawLine(x, y + gap, x, y + arm, p);
    }

    private static float hypot(float dx, float dy) {
        return (float) Math.sqrt(dx * dx + dy * dy);
    }

    private static float clamp(float val, float min, float max) {
        return Math.max(min, Math.min(max, val));
    }
}
