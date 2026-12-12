#!/usr/bin/env python3
"""
QtScrcpy Plus • by xDiego1st — Unified Brand Icon & Banner Generator
Generates vector-rendered Cyber Cyan & Neon Emerald brand assets for:
  - macOS (.icns via iconutil)
  - Windows (.ico multi-size PNG-in-ICO)
  - Tray & UI Logo (logo.png)
  - README Hero Banner (docs/image/brand-banner.png)
  - Android Launcher Icons (mipmap-mdpi..xxxhdpi + adaptive mipmap-anydpi-v26)
"""

from __future__ import annotations

import math
import os
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

import AppKit
import Quartz


ROOT = Path(__file__).resolve().parent.parent
RES_DIR = ROOT / "QtScrcpy" / "res"
ANDROID_RES = ROOT / "android-companion" / "res"
DOCS_IMG = ROOT / "docs" / "image"
VERSION = (ROOT / "QtScrcpy" / "appversion").read_text(encoding="utf-8").strip()


def rgba(r: int, g: int, b: int, a: float = 1.0):
    return Quartz.CGColorCreateGenericRGB(r / 255.0, g / 255.0, b / 255.0, a)


def create_bitmap_context(w: int, h: int):
    cs = Quartz.CGColorSpaceCreateDeviceRGB()
    ctx = Quartz.CGBitmapContextCreate(
        None,
        w,
        h,
        8,
        w * 4,
        cs,
        Quartz.kCGImageAlphaPremultipliedLast,
    )
    Quartz.CGContextSetAllowsAntialiasing(ctx, True)
    Quartz.CGContextSetShouldAntialias(ctx, True)
    Quartz.CGContextSetInterpolationQuality(ctx, Quartz.kCGInterpolationHigh)
    return ctx, cs


def save_ctx_png(ctx, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    img = Quartz.CGBitmapContextCreateImage(ctx)
    rep = AppKit.NSBitmapImageRep.alloc().initWithCGImage_(img)
    data = rep.representationUsingType_properties_(AppKit.NSBitmapImageFileTypePNG, {})
    data.writeToFile_atomically_(str(path), True)


def rounded_rect_path(x: float, y: float, w: float, h: float, r: float):
    path = Quartz.CGPathCreateMutable()
    r = min(r, w / 2.0, h / 2.0)
    Quartz.CGPathMoveToPoint(path, None, x + r, y)
    Quartz.CGPathAddLineToPoint(path, None, x + w - r, y)
    Quartz.CGPathAddArcToPoint(path, None, x + w, y, x + w, y + r, r)
    Quartz.CGPathAddLineToPoint(path, None, x + w, y + h - r)
    Quartz.CGPathAddArcToPoint(path, None, x + w, y + h, x + w - r, y + h, r)
    Quartz.CGPathAddLineToPoint(path, None, x + r, y + h)
    Quartz.CGPathAddArcToPoint(path, None, x, y + h, x, y + h - r, r)
    Quartz.CGPathAddLineToPoint(path, None, x, y + r)
    Quartz.CGPathAddArcToPoint(path, None, x, y, x + r, y, r)
    Quartz.CGPathCloseSubpath(path)
    return path


def draw_emblem_core(ctx, cs, cx: float, cy: float, s: float) -> None:
    """Draw the geometric QtScrcpy Plus core emblem (phone viewport + tactical crosshair + plus)."""
    # Subtle cyber radial glow behind emblem
    glow_colors = [rgba(56, 189, 248, 0.34), rgba(52, 211, 153, 0.14), rgba(11, 15, 23, 0.0)]
    glow = Quartz.CGGradientCreateWithColors(cs, glow_colors, [0.0, 0.48, 1.0])
    Quartz.CGContextDrawRadialGradient(
        ctx, glow, (cx, cy), s * 0.04, (cx, cy), s * 0.46, 0
    )

    # Subtle diagonal tactical grid rings
    Quartz.CGContextSaveGState(ctx)
    Quartz.CGContextSetStrokeColorWithColor(ctx, rgba(56, 189, 248, 0.16))
    Quartz.CGContextSetLineWidth(ctx, s * 0.008)
    for mult in (0.34, 0.42):
        r = s * mult
        Quartz.CGContextStrokeEllipseInRect(ctx, Quartz.CGRectMake(cx - r, cy - r, r * 2, r * 2))
    Quartz.CGContextRestoreGState(ctx)

    # Phone chassis outer gradient border (landscape-tilted sleek tablet/phone silhouette)
    pw, ph = s * 0.56, s * 0.38
    px, py = cx - pw * 0.52, cy - ph * 0.50
    pr = s * 0.075

    # Phone body fill
    Quartz.CGContextSaveGState(ctx)
    phone_path = rounded_rect_path(px, py, pw, ph, pr)
    Quartz.CGContextAddPath(ctx, phone_path)
    Quartz.CGContextClip(ctx)
    body_grad = Quartz.CGGradientCreateWithColors(
        cs, [rgba(15, 23, 42, 0.96), rgba(19, 36, 61, 0.96)], [0.0, 1.0]
    )
    Quartz.CGContextDrawLinearGradient(ctx, body_grad, (px, py + ph), (px + pw, py), 0)
    Quartz.CGContextRestoreGState(ctx)

    # Phone cyan-to-emerald neon rim
    Quartz.CGContextSaveGState(ctx)
    Quartz.CGContextSetShadowWithColor(ctx, (0, 0), s * 0.035, rgba(56, 189, 248, 0.55))
    Quartz.CGContextAddPath(ctx, phone_path)
    Quartz.CGContextSetLineWidth(ctx, s * 0.026)
    Quartz.CGContextReplacePathWithStrokedPath(ctx)
    Quartz.CGContextClip(ctx)
    rim_grad = Quartz.CGGradientCreateWithColors(
        cs, [rgba(56, 189, 248, 1.0), rgba(52, 211, 153, 1.0)], [0.0, 1.0]
    )
    Quartz.CGContextDrawLinearGradient(ctx, rim_grad, (px, py + ph), (px + pw, py), 0)
    Quartz.CGContextRestoreGState(ctx)

    # Precision crosshair / play reticle inside phone viewport
    rcx = px + pw * 0.46
    rcy = py + ph * 0.50
    rr = s * 0.105

    Quartz.CGContextSaveGState(ctx)
    Quartz.CGContextSetShadowWithColor(ctx, (0, 0), s * 0.02, rgba(56, 189, 248, 0.7))
    Quartz.CGContextSetStrokeColorWithColor(ctx, rgba(56, 189, 248, 0.95))
    Quartz.CGContextSetLineWidth(ctx, s * 0.018)
    Quartz.CGContextStrokeEllipseInRect(ctx, Quartz.CGRectMake(rcx - rr, rcy - rr, rr * 2, rr * 2))

    # 4 crosshair ticks
    tick_in = rr * 0.65
    tick_out = rr * 1.38
    Quartz.CGContextSetLineCap(ctx, Quartz.kCGLineCapRound)
    for angle_deg in (0, 90, 180, 270):
        rad = math.radians(angle_deg)
        x1, y1 = rcx + math.cos(rad) * tick_in, rcy + math.sin(rad) * tick_in
        x2, y2 = rcx + math.cos(rad) * tick_out, rcy + math.sin(rad) * tick_out
        Quartz.CGContextMoveToPoint(ctx, x1, y1)
        Quartz.CGContextAddLineToPoint(ctx, x2, y2)
        Quartz.CGContextStrokePath(ctx)

    # Center precision emerald dot
    dot_r = s * 0.025
    Quartz.CGContextSetFillColorWithColor(ctx, rgba(52, 211, 153, 1.0))
    Quartz.CGContextFillEllipseInRect(ctx, Quartz.CGRectMake(rcx - dot_r, rcy - dot_r, dot_r * 2, dot_r * 2))
    Quartz.CGContextRestoreGState(ctx)

    # Right-side mini signal bars inside phone screen (low-latency telemetry aesthetic)
    bar_x = px + pw * 0.76
    bar_w = s * 0.020
    for idx, bh_mult in enumerate((0.055, 0.095, 0.135)):
        bh = s * bh_mult
        bx = bar_x + idx * (bar_w * 1.65)
        by = rcy - bh * 0.5
        bp = rounded_rect_path(bx, by, bar_w, bh, bar_w * 0.5)
        Quartz.CGContextAddPath(ctx, bp)
        col = rgba(52, 211, 153, 0.92) if idx == 2 else rgba(56, 189, 248, 0.55 + idx * 0.18)
        Quartz.CGContextSetFillColorWithColor(ctx, col)
        Quartz.CGContextFillPath(ctx)

    # Floating Neon Emerald "+" Plus Badge at upper-right corner of phone
    badge_r = s * 0.135
    bcx = px + pw - s * 0.01
    bcy = py + ph - s * 0.01

    Quartz.CGContextSaveGState(ctx)
    Quartz.CGContextSetShadowWithColor(ctx, (0, -s * 0.015), s * 0.04, rgba(52, 211, 153, 0.65))
    badge_rect = Quartz.CGRectMake(bcx - badge_r, bcy - badge_r, badge_r * 2, badge_r * 2)
    Quartz.CGContextAddEllipseInRect(ctx, badge_rect)
    Quartz.CGContextClip(ctx)
    plus_bg = Quartz.CGGradientCreateWithColors(
        cs, [rgba(52, 211, 153, 1.0), rgba(14, 165, 233, 1.0)], [0.0, 1.0]
    )
    Quartz.CGContextDrawLinearGradient(
        ctx, plus_bg, (bcx - badge_r, bcy + badge_r), (bcx + badge_r, bcy - badge_r), 0
    )
    Quartz.CGContextRestoreGState(ctx)

    # Crisp dark obsidian border ring around badge
    Quartz.CGContextSetStrokeColorWithColor(ctx, rgba(11, 15, 23, 0.95))
    Quartz.CGContextSetLineWidth(ctx, s * 0.018)
    Quartz.CGContextStrokeEllipseInRect(ctx, badge_rect)

    # Crisp white "+" symbol inside badge
    arm = badge_r * 0.48
    thick = badge_r * 0.25
    Quartz.CGContextSetFillColorWithColor(ctx, rgba(6, 14, 24, 0.98))
    hp = rounded_rect_path(bcx - arm, bcy - thick * 0.5, arm * 2, thick, thick * 0.45)
    vp = rounded_rect_path(bcx - thick * 0.5, bcy - arm, thick, arm * 2, thick * 0.45)
    Quartz.CGContextAddPath(ctx, hp)
    Quartz.CGContextFillPath(ctx)
    Quartz.CGContextAddPath(ctx, vp)
    Quartz.CGContextFillPath(ctx)


def render_app_icon(size: int, round_mask: bool = False, foreground_only: bool = False):
    ctx, cs = create_bitmap_context(size, size)

    if not foreground_only:
        pad = size * (0.04 if round_mask else 0.065)
        bw = size - pad * 2
        if round_mask:
            clip_path = Quartz.CGPathCreateMutable()
            Quartz.CGPathAddEllipseInRect(clip_path, None, Quartz.CGRectMake(pad, pad, bw, bw))
        else:
            clip_path = rounded_rect_path(pad, pad, bw, bw, bw * 0.23)

        # Deep obsidian gradient backdrop
        Quartz.CGContextSaveGState(ctx)
        Quartz.CGContextAddPath(ctx, clip_path)
        Quartz.CGContextClip(ctx)
        bg_grad = Quartz.CGGradientCreateWithColors(
            cs,
            [rgba(11, 15, 25, 1.0), rgba(16, 25, 43, 1.0), rgba(10, 22, 34, 1.0)],
            [0.0, 0.55, 1.0],
        )
        Quartz.CGContextDrawLinearGradient(ctx, bg_grad, (0, size), (size, 0), 0)

        # Top highlight sheen
        sheen = Quartz.CGGradientCreateWithColors(
            cs, [rgba(56, 189, 248, 0.14), rgba(56, 189, 248, 0.0)], [0.0, 1.0]
        )
        Quartz.CGContextDrawRadialGradient(
            ctx, sheen, (size * 0.35, size * 0.85), 0, (size * 0.35, size * 0.85), size * 0.65, 0
        )
        Quartz.CGContextRestoreGState(ctx)

        # Crisp outer border stroke
        Quartz.CGContextAddPath(ctx, clip_path)
        Quartz.CGContextSetStrokeColorWithColor(ctx, rgba(56, 189, 248, 0.38))
        Quartz.CGContextSetLineWidth(ctx, max(1.0, size * 0.012))
        Quartz.CGContextStrokePath(ctx)

        draw_emblem_core(ctx, cs, size * 0.5, size * 0.5, size * 0.86)
    else:
        # Adaptive icon foreground: safe zone is inner 66%
        draw_emblem_core(ctx, cs, size * 0.5, size * 0.5, size * 0.66)

    return ctx


def write_ico_from_pngs(png_by_size: dict[int, bytes], out_path: Path) -> None:
    """Create a valid Windows .ico file containing PNG-compressed icon images."""
    sizes = sorted(png_by_size.keys())
    header = struct.pack("<HHH", 0, 1, len(sizes))
    entries = bytearray()
    offset = 6 + 16 * len(sizes)
    blobs = bytearray()

    for sz in sizes:
        blob = png_by_size[sz]
        dim = 0 if sz >= 256 else sz
        entries += struct.pack(
            "<BBBBHHII",
            dim, dim, 0, 0, 1, 32, len(blob), offset
        )
        offset += len(blob)
        blobs += blob

    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(header + entries + blobs)


def measure_text_ns(text: str, font_size: float, bold: bool) -> float:
    font = AppKit.NSFont.boldSystemFontOfSize_(font_size) if bold else AppKit.NSFont.systemFontOfSize_(font_size)
    ns_str = AppKit.NSString.stringWithString_(text)
    sz = ns_str.sizeWithAttributes_({AppKit.NSFontAttributeName: font})
    return float(sz.width)


def draw_text_ns(ctx, text: str, x: float, y: float, font_size: float, bold: bool, r: int, g: int, b: int, a: float = 1.0):
    ns_ctx = AppKit.NSGraphicsContext.graphicsContextWithCGContext_flipped_(ctx, False)
    AppKit.NSGraphicsContext.saveGraphicsState()
    AppKit.NSGraphicsContext.setCurrentContext_(ns_ctx)
    font = AppKit.NSFont.boldSystemFontOfSize_(font_size) if bold else AppKit.NSFont.systemFontOfSize_(font_size)
    color = AppKit.NSColor.colorWithCalibratedRed_green_blue_alpha_(r / 255.0, g / 255.0, b / 255.0, a)
    attrs = {
        AppKit.NSFontAttributeName: font,
        AppKit.NSForegroundColorAttributeName: color,
    }
    ns_str = AppKit.NSString.stringWithString_(text)
    ns_str.drawAtPoint_withAttributes_((x, y), attrs)
    AppKit.NSGraphicsContext.restoreGraphicsState()


def render_brand_banner(out_path: Path) -> None:
    w, h = 1280, 360
    ctx, cs = create_bitmap_context(w, h)

    # Background rounded dark card
    bg_path = rounded_rect_path(0, 0, w, h, 28)
    Quartz.CGContextSaveGState(ctx)
    Quartz.CGContextAddPath(ctx, bg_path)
    Quartz.CGContextClip(ctx)

    bg_grad = Quartz.CGGradientCreateWithColors(
        cs,
        [rgba(9, 13, 22, 1.0), rgba(15, 24, 42, 1.0), rgba(10, 26, 36, 1.0)],
        [0.0, 0.55, 1.0],
    )
    Quartz.CGContextDrawLinearGradient(ctx, bg_grad, (0, h), (w, 0), 0)

    # Ambient cyber glows
    g1 = Quartz.CGGradientCreateWithColors(cs, [rgba(56, 189, 248, 0.22), rgba(56, 189, 248, 0.0)], [0.0, 1.0])
    Quartz.CGContextDrawRadialGradient(ctx, g1, (200, 180), 0, (200, 180), 340, Quartz.kCGGradientDrawsBeforeStartLocation)

    g2 = Quartz.CGGradientCreateWithColors(cs, [rgba(52, 211, 153, 0.18), rgba(52, 211, 153, 0.0)], [0.0, 1.0])
    Quartz.CGContextDrawRadialGradient(ctx, g2, (1080, 290), 0, (1080, 290), 320, Quartz.kCGGradientDrawsBeforeStartLocation)

    # Subtle dot matrix pattern on right side
    Quartz.CGContextSetFillColorWithColor(ctx, rgba(148, 163, 184, 0.08))
    for gx in range(36, w, 32):
        for gy in range(28, h, 32):
            Quartz.CGContextFillEllipseInRect(ctx, Quartz.CGRectMake(gx, gy, 2.2, 2.2))

    # Left icon container
    icon_box = rounded_rect_path(78, 70, 220, 220, 50)
    Quartz.CGContextAddPath(ctx, icon_box)
    Quartz.CGContextSetFillColorWithColor(ctx, rgba(11, 16, 28, 0.92))
    Quartz.CGContextFillPath(ctx)
    Quartz.CGContextAddPath(ctx, icon_box)
    Quartz.CGContextSetStrokeColorWithColor(ctx, rgba(56, 189, 248, 0.45))
    Quartz.CGContextSetLineWidth(ctx, 2.5)
    Quartz.CGContextStrokePath(ctx)
    draw_emblem_core(ctx, cs, 188, 180, 200)

    # Version pill (auto-synced with QtScrcpy/appversion)
    ver_label = f"v{VERSION}  •  by xDiego1st"
    pill_w = measure_text_ns(ver_label, 15, True) + 44.0
    pill = rounded_rect_path(344, 246, pill_w, 34, 17)
    Quartz.CGContextAddPath(ctx, pill)
    Quartz.CGContextSetFillColorWithColor(ctx, rgba(20, 42, 66, 0.92))
    Quartz.CGContextFillPath(ctx)
    Quartz.CGContextAddPath(ctx, pill)
    Quartz.CGContextSetStrokeColorWithColor(ctx, rgba(56, 189, 248, 0.65))
    Quartz.CGContextSetLineWidth(ctx, 1.4)
    Quartz.CGContextStrokePath(ctx)
    draw_text_ns(ctx, ver_label, 344 + 22, 253, 15, True, 56, 189, 248)

    # Main Title
    draw_text_ns(ctx, "QtScrcpy Plus", 342, 168, 62, True, 241, 245, 249)
    draw_text_ns(
        ctx,
        "All-in-One Android Gaming Mirror, Hybrid Mouse Macro, 16:9 Keymap Radar & Control-Only Hub",
        345,
        130,
        18.5,
        False,
        148,
        163,
        184,
    )

    # Feature chips row (exact NSString width measurement so all 5 fit cleanly inside 1280px)
    chips = [
        ("⚡ Hybrid Mouse Macro", (56, 189, 248)),
        ("🎯 16:9 Keymap Radar", (52, 211, 153)),
        ("🎮 No-Video Control", (56, 189, 248)),
        ("🇮🇩/🇬🇧 Live ID & EN", (52, 211, 153)),
        ("🍎 VideoToolbox Metal", (56, 189, 248)),
    ]
    cx_pos = 345.0
    for label, (cr, cg, cb) in chips:
        tw = measure_text_ns(label, 12.8, True)
        cw = tw + 24.0
        cp = rounded_rect_path(cx_pos, 68, cw, 34, 17)
        Quartz.CGContextAddPath(ctx, cp)
        Quartz.CGContextSetFillColorWithColor(ctx, rgba(19, 28, 45, 0.95))
        Quartz.CGContextFillPath(ctx)
        Quartz.CGContextAddPath(ctx, cp)
        Quartz.CGContextSetStrokeColorWithColor(ctx, rgba(cr, cg, cb, 0.55))
        Quartz.CGContextSetLineWidth(ctx, 1.2)
        Quartz.CGContextStrokePath(ctx)
        draw_text_ns(ctx, label, cx_pos + 12.0, 76.5, 12.8, True, cr, cg, cb)
        cx_pos += cw + 10.0

    # Outer accent border
    Quartz.CGContextRestoreGState(ctx)
    Quartz.CGContextAddPath(ctx, rounded_rect_path(1.5, 1.5, w - 3, h - 3, 27))
    Quartz.CGContextSetStrokeColorWithColor(ctx, rgba(56, 189, 248, 0.35))
    Quartz.CGContextSetLineWidth(ctx, 2.5)
    Quartz.CGContextStrokePath(ctx)

    save_ctx_png(ctx, out_path)


def generate_all() -> None:
    print("[BrandIcons] Generating QtScrcpy Plus • by xDiego1st icons...")

    # 1. macOS .icns via iconutil
    with tempfile.TemporaryDirectory() as tmp:
        iconset = Path(tmp) / "QtScrcpyPlus.iconset"
        iconset.mkdir(parents=True, exist_ok=True)
        icns_specs = [
            (16, "icon_16x16.png"),
            (32, "icon_16x16@2x.png"),
            (32, "icon_32x32.png"),
            (64, "icon_32x32@2x.png"),
            (128, "icon_128x128.png"),
            (256, "icon_128x128@2x.png"),
            (256, "icon_256x256.png"),
            (512, "icon_256x256@2x.png"),
            (512, "icon_512x512.png"),
            (1024, "icon_512x512@2x.png"),
        ]
        for sz, fname in icns_specs:
            ctx = render_app_icon(sz)
            save_ctx_png(ctx, iconset / fname)

        icns_plus = RES_DIR / "QtScrcpyPlus.icns"
        subprocess.run(
            ["/usr/bin/iconutil", "-c", "icns", str(iconset), "-o", str(icns_plus)],
            check=True,
        )
        shutil.copy2(icns_plus, RES_DIR / "QtScrcpy.icns")

        # 2. Tray & UI logo.png (256x256)
        shutil.copy2(iconset / "icon_256x256.png", RES_DIR / "image" / "tray" / "logo.png")
        shutil.copy2(iconset / "icon_512x512.png", ROOT / "backup" / "logo.png")

        # 3. Windows .ico (16, 32, 48, 64, 128, 256)
        ico_pngs: dict[int, bytes] = {}
        for sz in (16, 32, 48, 64, 128, 256):
            p = Path(tmp) / f"ico_{sz}.png"
            ctx = render_app_icon(sz)
            save_ctx_png(ctx, p)
            ico_pngs[sz] = p.read_bytes()
        write_ico_from_pngs(ico_pngs, RES_DIR / "QtScrcpyPlus.ico")
        write_ico_from_pngs(ico_pngs, RES_DIR / "QtScrcpy.ico")

    # 4. README brand banner
    render_brand_banner(DOCS_IMG / "brand-banner.png")

    # 5. Android Launcher Icons (legacy densities + adaptive icon v26)
    android_densities = {
        "mipmap-mdpi": 48,
        "mipmap-hdpi": 72,
        "mipmap-xhdpi": 96,
        "mipmap-xxhdpi": 144,
        "mipmap-xxxhdpi": 192,
    }
    for folder, sz in android_densities.items():
        ctx_sq = render_app_icon(sz, round_mask=False)
        save_ctx_png(ctx_sq, ANDROID_RES / folder / "ic_launcher.png")
        ctx_rd = render_app_icon(sz, round_mask=True)
        save_ctx_png(ctx_rd, ANDROID_RES / folder / "ic_launcher_round.png")

    # Adaptive icon foreground (432px) + XML descriptors
    ctx_fg = render_app_icon(432, foreground_only=True)
    save_ctx_png(ctx_fg, ANDROID_RES / "drawable-xxxhdpi" / "ic_launcher_foreground.png")

    (ANDROID_RES / "drawable").mkdir(parents=True, exist_ok=True)
    (ANDROID_RES / "drawable" / "ic_launcher_background.xml").write_text(
        """<?xml version="1.0" encoding="utf-8"?>
<shape xmlns:android="http://schemas.android.com/apk/res/android"
    android:shape="rectangle">
    <gradient
        android:angle="315"
        android:startColor="#0B0F19"
        android:centerColor="#101B2E"
        android:endColor="#0A1B26" />
</shape>
""",
        encoding="utf-8",
    )

    (ANDROID_RES / "mipmap-anydpi-v26").mkdir(parents=True, exist_ok=True)
    adaptive_xml = """<?xml version="1.0" encoding="utf-8"?>
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@drawable/ic_launcher_background" />
    <foreground android:drawable="@drawable/ic_launcher_foreground" />
</adaptive-icon>
"""
    (ANDROID_RES / "mipmap-anydpi-v26" / "ic_launcher.xml").write_text(adaptive_xml, encoding="utf-8")
    (ANDROID_RES / "mipmap-anydpi-v26" / "ic_launcher_round.xml").write_text(adaptive_xml, encoding="utf-8")

    print("[BrandIcons] Done! All Desktop, Android, and README brand assets generated.")


if __name__ == "__main__":
    generate_all()
