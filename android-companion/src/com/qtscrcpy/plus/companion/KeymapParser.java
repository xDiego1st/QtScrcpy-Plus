package com.qtscrcpy.plus.companion;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;

public final class KeymapParser {

    public static final class ClickNode {
        public float x;
        public float y;
        public String label;
        public final String comment;
        public String rawKey;
        public final boolean switchMap;
        public final boolean isSmallEyes;
        public final JSONObject posObj;
        public final JSONObject nodeObj;

        public ClickNode(
                float x, float y, String label, String comment, String rawKey,
                boolean switchMap, boolean isSmallEyes,
                JSONObject posObj, JSONObject nodeObj) {
            this.x = x;
            this.y = y;
            this.label = label;
            this.comment = comment != null ? comment : "";
            this.rawKey = rawKey != null ? rawKey : "";
            this.switchMap = switchMap;
            this.isSmallEyes = isSmallEyes;
            this.posObj = posObj;
            this.nodeObj = nodeObj;
        }

        public void rebindKey(String newRawKey) {
            if (newRawKey == null || newRawKey.isEmpty()) return;
            this.rawKey = newRawKey;
            this.label = formatKey(newRawKey);
            if (nodeObj != null) {
                try {
                    nodeObj.put("key", newRawKey);
                    if ("KMT_CLICK_TWICE".equals(nodeObj.optString("type", ""))) {
                        this.label = this.label + "x2";
                    }
                } catch (Exception ignored) {}
            }
        }

        public void syncToJson() {
            if (posObj != null) {
                try {
                    posObj.put("x", round4(x));
                    posObj.put("y", round4(y));
                } catch (Exception ignored) {}
            }
        }
    }

    public static final class DragNode {
        public float startX;
        public float startY;
        public float endX;
        public float endY;
        public String label;
        public String rawKey;
        public final String comment;
        public final JSONObject startObj;
        public final JSONObject endObj;
        public final JSONObject nodeObj;

        public DragNode(
                float startX, float startY, float endX, float endY,
                String label, String comment,
                JSONObject startObj, JSONObject endObj, JSONObject nodeObj) {
            this.startX = startX;
            this.startY = startY;
            this.endX = endX;
            this.endY = endY;
            this.label = label;
            this.rawKey = nodeObj != null ? nodeObj.optString("key", "") : "";
            this.comment = comment != null ? comment : "";
            this.startObj = startObj;
            this.endObj = endObj;
            this.nodeObj = nodeObj;
        }

        public void rebindKey(String newRawKey) {
            if (newRawKey == null || newRawKey.isEmpty()) return;
            this.rawKey = newRawKey;
            this.label = formatKey(newRawKey);
            if (nodeObj != null) {
                try {
                    nodeObj.put("key", newRawKey);
                } catch (Exception ignored) {}
            }
        }

        public void syncToJson() {
            try {
                if (startObj != null) {
                    startObj.put("x", round4(startX));
                    startObj.put("y", round4(startY));
                }
                if (endObj != null) {
                    endObj.put("x", round4(endX));
                    endObj.put("y", round4(endY));
                }
            } catch (Exception ignored) {}
        }
    }

    public static final class SteerWheelNode {
        public float centerX;
        public float centerY;
        public float leftOffset;
        public float rightOffset;
        public float upOffset;
        public float downOffset;
        public final String leftLabel;
        public final String rightLabel;
        public final String upLabel;
        public final String downLabel;
        public final String comment;
        public final JSONObject centerObj;
        public final JSONObject nodeObj;

        public SteerWheelNode(
                float centerX, float centerY,
                float leftOffset, float rightOffset, float upOffset, float downOffset,
                String leftLabel, String rightLabel, String upLabel, String downLabel,
                String comment, JSONObject centerObj, JSONObject nodeObj) {
            this.centerX = centerX;
            this.centerY = centerY;
            this.leftOffset = leftOffset;
            this.rightOffset = rightOffset;
            this.upOffset = upOffset;
            this.downOffset = downOffset;
            this.leftLabel = leftLabel;
            this.rightLabel = rightLabel;
            this.upLabel = upLabel;
            this.downLabel = downLabel;
            this.comment = comment != null ? comment : "Joystick";
            this.centerObj = centerObj;
            this.nodeObj = nodeObj;
        }

        public void syncToJson() {
            try {
                if (centerObj != null) {
                    centerObj.put("x", round4(centerX));
                    centerObj.put("y", round4(centerY));
                }
                if (nodeObj != null) {
                    nodeObj.put("leftOffset", round4(leftOffset));
                    nodeObj.put("rightOffset", round4(rightOffset));
                    nodeObj.put("upOffset", round4(upOffset));
                    nodeObj.put("downOffset", round4(downOffset));
                }
            } catch (Exception ignored) {}
        }
    }

    public static final class KeymapData {
        public final JSONObject root;
        public final String switchKey;
        public final boolean hasAimAnchor;
        public float aimX;
        public float aimY;
        public final JSONObject aimPosObj;
        public final List<ClickNode> clickNodes;
        public final List<DragNode> dragNodes;
        public final List<SteerWheelNode> steerWheels;

        public KeymapData(
                JSONObject root,
                String switchKey,
                boolean hasAimAnchor,
                float aimX,
                float aimY,
                JSONObject aimPosObj,
                List<ClickNode> clickNodes,
                List<DragNode> dragNodes,
                List<SteerWheelNode> steerWheels) {
            this.root = root;
            this.switchKey = switchKey;
            this.hasAimAnchor = hasAimAnchor;
            this.aimX = aimX;
            this.aimY = aimY;
            this.aimPosObj = aimPosObj;
            this.clickNodes = clickNodes;
            this.dragNodes = dragNodes;
            this.steerWheels = steerWheels;
        }

        public int totalCount() {
            return clickNodes.size() + dragNodes.size() + steerWheels.size() + (hasAimAnchor ? 1 : 0);
        }

        public void syncAllToJson() {
            if (hasAimAnchor && aimPosObj != null) {
                try {
                    aimPosObj.put("x", round4(aimX));
                    aimPosObj.put("y", round4(aimY));
                } catch (Exception ignored) {}
            }
            for (ClickNode cn : clickNodes) cn.syncToJson();
            for (DragNode dn : dragNodes) dn.syncToJson();
            for (SteerWheelNode sw : steerWheels) sw.syncToJson();
        }

        public ClickNode addClickNode(String rawKey, String comment, float x, float y) {
            return addClickNodeWithMode("CLICK", rawKey, comment, x, y);
        }

        public ClickNode addClickNodeWithMode(String mode, String rawKey, String comment, float x, float y) {
            try {
                JSONArray nodes = root.optJSONArray("keyMapNodes");
                if (nodes == null) {
                    nodes = new JSONArray();
                    root.put("keyMapNodes", nodes);
                }
                JSONObject pos = new JSONObject();
                pos.put("x", round4(x));
                pos.put("y", round4(y));

                boolean isDouble = "DOUBLE".equals(mode);
                boolean isSwitch = "SWITCH".equals(mode);

                JSONObject obj = new JSONObject();
                obj.put("comment", comment);
                obj.put("type", isDouble ? "KMT_CLICK_TWICE" : "KMT_CLICK");
                obj.put("key", rawKey);
                obj.put("pos", pos);
                if (!isDouble) {
                    obj.put("switchMap", isSwitch);
                }

                nodes.put(obj);

                String lbl = formatKey(rawKey) + (isDouble ? "x2" : "");
                ClickNode cn = new ClickNode(
                        x, y, lbl, comment, rawKey, isSwitch, false, pos, obj
                );
                clickNodes.add(cn);
                return cn;
            } catch (Exception e) {
                return null;
            }
        }

        public DragNode addDragNode(String rawKey, String comment, float sx, float sy) {
            try {
                JSONArray nodes = root.optJSONArray("keyMapNodes");
                if (nodes == null) {
                    nodes = new JSONArray();
                    root.put("keyMapNodes", nodes);
                }
                float ex = sx;
                float ey = Math.max(0.06f, sy - 0.14f);
                JSONObject sp = new JSONObject();
                sp.put("x", round4(sx));
                sp.put("y", round4(sy));
                JSONObject ep = new JSONObject();
                ep.put("x", round4(ex));
                ep.put("y", round4(ey));

                JSONObject obj = new JSONObject();
                obj.put("comment", comment);
                obj.put("type", "KMT_DRAG");
                obj.put("key", rawKey);
                obj.put("startPos", sp);
                obj.put("endPos", ep);
                obj.put("dragSpeed", 1.0);
                nodes.put(obj);

                DragNode dn = new DragNode(sx, sy, ex, ey, formatKey(rawKey), comment, sp, ep, obj);
                dragNodes.add(dn);
                return dn;
            } catch (Exception e) {
                return null;
            }
        }

        public boolean removeDragNode(DragNode target) {
            if (target == null) return false;
            boolean removed = dragNodes.remove(target);
            if (!removed) return false;
            try {
                JSONArray nodes = root.optJSONArray("keyMapNodes");
                if (nodes != null && target.nodeObj != null) {
                    JSONArray rebuilt = new JSONArray();
                    for (int i = 0; i < nodes.length(); i++) {
                        Object item = nodes.opt(i);
                        if (item != target.nodeObj) rebuilt.put(item);
                    }
                    root.put("keyMapNodes", rebuilt);
                }
            } catch (Exception ignored) {}
            return true;
        }

        public boolean removeClickNode(ClickNode target) {
            if (target == null || target.isSmallEyes) return false;
            boolean removed = clickNodes.remove(target);
            if (!removed) return false;
            try {
                JSONArray nodes = root.optJSONArray("keyMapNodes");
                if (nodes != null && target.nodeObj != null) {
                    JSONArray rebuilt = new JSONArray();
                    for (int i = 0; i < nodes.length(); i++) {
                        Object item = nodes.opt(i);
                        if (item != target.nodeObj) {
                            rebuilt.put(item);
                        }
                    }
                    root.put("keyMapNodes", rebuilt);
                }
            } catch (Exception ignored) {}
            return true;
        }

        public String toPrettyJson() {
            syncAllToJson();
            try {
                return root.toString(4);
            } catch (Exception e) {
                return root.toString();
            }
        }

        public KeymapData deepCopy() {
            try {
                return KeymapParser.parse(toPrettyJson());
            } catch (Exception e) {
                return this;
            }
        }
    }

    private KeymapParser() {}

    public static double round4(float val) {
        return Math.round(val * 10000.0) / 10000.0;
    }

    public static KeymapData parse(String jsonText) throws Exception {
        JSONObject root = new JSONObject(jsonText);
        String switchKey = formatKey(root.optString("switchKey", ""));

        List<ClickNode> clicks = new ArrayList<>();
        List<DragNode> drags = new ArrayList<>();
        List<SteerWheelNode> wheels = new ArrayList<>();

        boolean hasAim = false;
        float aimX = 0f;
        float aimY = 0f;
        JSONObject aimPosObj = null;

        JSONObject mouseMoveMap = root.optJSONObject("mouseMoveMap");
        if (mouseMoveMap != null) {
            JSONObject startPos = mouseMoveMap.optJSONObject("startPos");
            if (startPos != null) {
                hasAim = true;
                aimX = (float) startPos.optDouble("x", 0.5);
                aimY = (float) startPos.optDouble("y", 0.5);
                aimPosObj = startPos;
            }
            JSONObject smallEyes = mouseMoveMap.optJSONObject("smallEyes");
            if (smallEyes != null) {
                JSONObject pos = smallEyes.optJSONObject("pos");
                if (pos != null) {
                    String rk = smallEyes.optString("key", "Key_Alt");
                    clicks.add(new ClickNode(
                            (float) pos.optDouble("x", 0.5),
                            (float) pos.optDouble("y", 0.5),
                            formatKey(rk),
                            smallEyes.optString("comment", "Free Look"),
                            rk,
                            smallEyes.optBoolean("switchMap", false),
                            true,
                            pos,
                            smallEyes
                    ));
                }
            }
        }

        JSONArray nodes = root.optJSONArray("keyMapNodes");
        if (nodes != null) {
            for (int i = 0; i < nodes.length(); i++) {
                JSONObject node = nodes.optJSONObject(i);
                if (node == null) continue;
                String type = node.optString("type", "");
                String comment = node.optString("comment", "");
                if ("KMT_STEER_WHEEL".equals(type)) {
                    JSONObject center = node.optJSONObject("centerPos");
                    if (center != null) {
                        wheels.add(new SteerWheelNode(
                                (float) center.optDouble("x", 0.2),
                                (float) center.optDouble("y", 0.75),
                                (float) node.optDouble("leftOffset", 0.1),
                                (float) node.optDouble("rightOffset", 0.1),
                                (float) node.optDouble("upOffset", 0.1),
                                (float) node.optDouble("downOffset", 0.1),
                                formatKey(node.optString("leftKey", "A")),
                                formatKey(node.optString("rightKey", "D")),
                                formatKey(node.optString("upKey", "W")),
                                formatKey(node.optString("downKey", "S")),
                                comment.isEmpty() ? "Joystick" : comment,
                                center,
                                node
                        ));
                    }
                } else if ("KMT_CLICK".equals(type) || "KMT_CLICK_TWICE".equals(type)) {
                    JSONObject pos = node.optJSONObject("pos");
                    if (pos != null) {
                        String rk = node.optString("key", "?");
                        String lbl = formatKey(rk);
                        if ("KMT_CLICK_TWICE".equals(type)) {
                            lbl = lbl + "x2";
                        }
                        clicks.add(new ClickNode(
                                (float) pos.optDouble("x", 0.5),
                                (float) pos.optDouble("y", 0.5),
                                lbl,
                                comment,
                                rk,
                                node.optBoolean("switchMap", false),
                                false,
                                pos,
                                node
                        ));
                    }
                } else if ("KMT_CLICK_MULTI".equals(type)) {
                    String rk = node.optString("key", "?");
                    String lbl = formatKey(rk);
                    JSONArray subNodes = node.optJSONArray("clickNodes");
                    if (subNodes != null) {
                        for (int j = 0; j < subNodes.length(); j++) {
                            JSONObject sub = subNodes.optJSONObject(j);
                            if (sub == null) continue;
                            JSONObject pos = sub.optJSONObject("pos");
                            if (pos != null) {
                                clicks.add(new ClickNode(
                                        (float) pos.optDouble("x", 0.5),
                                        (float) pos.optDouble("y", 0.5),
                                        lbl + (j + 1),
                                        comment,
                                        rk,
                                        false,
                                        false,
                                        pos,
                                        node
                                ));
                            }
                        }
                    }
                } else if ("KMT_DRAG".equals(type)) {
                    JSONObject sp = node.optJSONObject("startPos");
                    JSONObject ep = node.optJSONObject("endPos");
                    if (sp != null && ep != null) {
                        drags.add(new DragNode(
                                (float) sp.optDouble("x", 0.5),
                                (float) sp.optDouble("y", 0.5),
                                (float) ep.optDouble("x", 0.5),
                                (float) ep.optDouble("y", 0.5),
                                formatKey(node.optString("key", "DRG")),
                                comment,
                                sp,
                                ep,
                                node
                        ));
                    }
                }
            }
        }

        return new KeymapData(root, switchKey, hasAim, aimX, aimY, aimPosObj, clicks, drags, wheels);
    }

    public static String formatKey(String raw) {
        if (raw == null || raw.isEmpty()) return "";
        switch (raw) {
            case "LeftButton": return "LMB";
            case "RightButton": return "RMB";
            case "MiddleButton": return "MMB";
            case "XButton1":
            case "BackButton": return "MB4";
            case "XButton2":
            case "ForwardButton": return "MB5";
            case "TaskButton":
            case "ExtraButton3": return "MB6";
            case "WheelUp":
            case "ScrollUp": return "WH▲";
            case "WheelDown":
            case "ScrollDown": return "WH▼";
            case "WheelLeft": return "WH◀";
            case "WheelRight": return "WH▶";
            case "Key_Space": return "SPC";
            case "Key_QuoteLeft": return "~";
            case "Key_Minus": return "-";
            case "Key_Equal": return "=";
            case "Key_Plus": return "+";
            case "Key_Asterisk": return "*";
            case "Key_BracketLeft": return "[";
            case "Key_BracketRight": return "]";
            case "Key_Backslash": return "\\";
            case "Key_Semicolon": return ";";
            case "Key_Apostrophe": return "'";
            case "Key_Comma": return ",";
            case "Key_Period": return ".";
            case "Key_Slash": return "/";
            case "Key_CapsLock": return "CAPS";
            case "Key_Tab": return "TAB";
            case "Key_Alt": return "ALT";
            case "Key_Shift": return "SHF";
            case "Key_Control": return "CTRL";
            case "Key_Meta": return "MCTR";
            case "Key_Escape": return "ESC";
            case "Key_Return":
            case "Key_Enter": return "ENT";
            case "Key_Backspace": return "BS";
            case "Key_Delete": return "DEL";
            case "Key_Insert": return "INS";
            case "Key_Home": return "HOME";
            case "Key_End": return "END";
            case "Key_PageUp": return "PGUP";
            case "Key_PageDown": return "PGDN";
            case "Key_Up": return "▲";
            case "Key_Down": return "▼";
            case "Key_Left": return "◀";
            case "Key_Right": return "▶";
            default:
                if (raw.startsWith("ExtraButton")) {
                    try {
                        int n = Integer.parseInt(raw.substring(11));
                        return "MB" + (n + 3);
                    } catch (Exception ignored) {}
                }
                if (raw.startsWith("Key_")) {
                    String s = raw.substring(4);
                    return s.length() > 4 ? s.substring(0, 4).toUpperCase() : s.toUpperCase();
                }
                return raw.length() > 4 ? raw.substring(0, 4).toUpperCase() : raw.toUpperCase();
        }
    }
}
