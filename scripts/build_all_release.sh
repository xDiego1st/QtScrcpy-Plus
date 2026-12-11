#!/usr/bin/env bash
set -euo pipefail

# ==============================================================================
# QtScrcpy Plus v1.0.0 • by xDiego1st — All-in-One Release Builder (macOS + APK)
# ==============================================================================

export PATH="/opt/homebrew/bin:/usr/local/bin:$HOME/Library/Android/sdk/build-tools/36.0.0:$HOME/Library/Android/sdk/platform-tools:$PATH"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
VERSION="$(tr -d '[:space:]' < "$ROOT_DIR/QtScrcpy/appversion")"
QT_PREFIX="${QT_PREFIX:-$(brew --prefix qt 2>/dev/null || echo /opt/homebrew/opt/qt)}"

BUILD_DIR="$ROOT_DIR/build_release_arm64"
STAGE_DIR="$ROOT_DIR/dist/stage_v${VERSION}"
DIST_DIR="$ROOT_DIR/dist/v${VERSION}"
APP_NAME="QtScrcpyPlus.app"

echo "=================================================================="
echo " Building QtScrcpy Plus v${VERSION} (macOS arm64 + Android APK)"
echo "=================================================================="

# 1. Regenerate unified brand assets
echo "[1/6] Generating unified brand icons & banner..."
python3 "$ROOT_DIR/scripts/generate_brand_icons.py"

# 2. Build & sign Android Companion APK
echo "[2/6] Building & signing QtScrcpy Plus Companion APK..."
bash "$ROOT_DIR/android-companion/build_companion_apk.sh"

# 3. Compile QtScrcpy Plus Desktop (Release arm64)
echo "[3/6] Compiling QtScrcpyPlus Desktop (Release arm64)..."
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" \
    -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build "$BUILD_DIR" --config Release -j"$(sysctl -n hw.ncpu)"

SRC_APP="$ROOT_DIR/output/arm64/Release/$APP_NAME"
if [[ ! -d "$SRC_APP" ]]; then
    echo "ERROR: Expected built bundle not found at $SRC_APP" >&2
    exit 1
fi

# 4. Stage bundle, deploy Qt6 frameworks, trim unused plugins & ad-hoc codesign
echo "[4/6] Deploying Qt6 frameworks & signing $APP_NAME..."
rm -rf "$STAGE_DIR" "$DIST_DIR"
mkdir -p "$STAGE_DIR" "$DIST_DIR"
cp -R "$SRC_APP" "$STAGE_DIR/$APP_NAME"

APP_PATH="$STAGE_DIR/$APP_NAME"
rm -f "$APP_PATH/Contents/libQtScrcpyCore.a"
rm -rf "$APP_PATH/Contents/MacOS/companion" "$APP_PATH/Contents/MacOS/config" "$APP_PATH/Contents/MacOS/keymap"

# Deploy Qt6 frameworks cleanly
macdeployqt "$APP_PATH" -verbose=1 || true

if [[ ! -f "$APP_PATH/Contents/Frameworks/QtCore.framework/QtCore" ]]; then
    echo "ERROR: Qt6 frameworks were not deployed into $APP_PATH" >&2
    exit 1
fi

# Copy keymap profiles, config & Companion APK into Contents/Resources per Apple bundle spec
mkdir -p "$APP_PATH/Contents/Resources/companion" "$APP_PATH/Contents/Resources/config"
cp -R "$ROOT_DIR/keymap" "$APP_PATH/Contents/Resources/"
cp -f "$ROOT_DIR/config/config.ini" "$APP_PATH/Contents/Resources/config/config.ini"
cp -f "$ROOT_DIR/android-companion/dist/QtScrcpy-Plus-Companion.apk" \
      "$APP_PATH/Contents/Resources/companion/QtScrcpy-Plus-Companion.apk"

# Trim unnecessary Qt plugins & frameworks (keep SVG & JPEG for QSS/screenshots)
rm -f "$APP_PATH/Contents/PlugIns/imageformats/libqgif.dylib" \
      "$APP_PATH/Contents/PlugIns/imageformats/libqicns.dylib" \
      "$APP_PATH/Contents/PlugIns/imageformats/libqico.dylib" \
      "$APP_PATH/Contents/PlugIns/imageformats/libqmacheif.dylib" \
      "$APP_PATH/Contents/PlugIns/imageformats/libqmacjp2.dylib" \
      "$APP_PATH/Contents/PlugIns/imageformats/libqtga.dylib" \
      "$APP_PATH/Contents/PlugIns/imageformats/libqtiff.dylib" \
      "$APP_PATH/Contents/PlugIns/imageformats/libqwbmp.dylib" \
      "$APP_PATH/Contents/PlugIns/imageformats/libqwebp.dylib" || true
rm -rf "$APP_PATH/Contents/PlugIns/virtualkeyboard" \
       "$APP_PATH/Contents/PlugIns/printsupport" \
       "$APP_PATH/Contents/PlugIns/platforminputcontexts" \
       "$APP_PATH/Contents/PlugIns/bearer" \
       "$APP_PATH/Contents/Frameworks/QtVirtualKeyboard.framework" \
       "$APP_PATH/Contents/Frameworks/QtQml.framework" \
       "$APP_PATH/Contents/Frameworks/QtQuick.framework" || true

# Clean any dangling symlinks before strict codesign
while IFS= read -r -d '' link; do
    if [[ ! -e "$link" ]]; then
        rm -f "$link"
    fi
done < <(find "$APP_PATH" -type l -print0)

# Remove any Homebrew/dev LC_RPATH entries so the bundle strictly loads only its own Frameworks
MAIN_BIN="$APP_PATH/Contents/MacOS/QtScrcpyPlus"
for rp in $(otool -l "$MAIN_BIN" | awk '/cmd LC_RPATH/{f=1} f && /path /{print $2; f=0}'); do
    if [[ "$rp" == /opt/homebrew* || "$rp" == /usr/local* ]]; then
        install_name_tool -delete_rpath "$rp" "$MAIN_BIN" 2>/dev/null || true
    fi
done
# Rewrite any leftover /opt/homebrew Qt framework refs inside bundled PlugIns
while IFS= read -r -d '' dylib; do
    for dep in $(otool -L "$dylib" | awk 'NR>1{print $1}'); do
        if [[ "$dep" == /opt/homebrew/*/Qt*.framework/* ]]; then
            fw_rel="${dep#*/lib/}"
            install_name_tool -change "$dep" "@executable_path/../Frameworks/$fw_rel" "$dylib" 2>/dev/null || true
        fi
    done
done < <(find "$APP_PATH/Contents/PlugIns" -name '*.dylib' -print0)

# Ad-hoc sign all auxiliary Mach-O binaries (dylibs, plugins, adb) excluding main CFBundleExecutable
while IFS= read -r -d '' binary; do
    if [[ "$binary" == "$MAIN_BIN" ]]; then
        continue
    fi
    if file -b "$binary" | grep -q '^Mach-O'; then
        codesign --force --sign - --timestamp=none "$binary"
    fi
done < <(find "$APP_PATH/Contents" -type f -print0)

if [[ -d "$APP_PATH/Contents/Frameworks" ]]; then
    while IFS= read -r -d '' framework; do
        codesign --force --sign - --timestamp=none --deep "$framework"
    done < <(find "$APP_PATH/Contents/Frameworks" -type d -name '*.framework' -print0)
fi

# Strip extended attributes & seal outer bundle (which signs CFBundleExecutable + Resources)
xattr -cr "$APP_PATH" || true
codesign --force --sign - --timestamp=none --deep "$APP_PATH"
codesign --verify --deep --strict --verbose=2 "$APP_PATH"

# 5. Package DMG, ZIP, and Android Companion APKs
echo "[5/6] Creating DMG, ZIP, and Companion APK release assets..."

ZIP_OUT="$DIST_DIR/QtScrcpy-Plus-v${VERSION}-macOS-arm64.zip"
ditto -c -k --sequesterRsrc --keepParent "$APP_PATH" "$ZIP_OUT"

DMG_ROOT="$STAGE_DIR/dmg_root"
mkdir -p "$DMG_ROOT"
cp -R "$APP_PATH" "$DMG_ROOT/$APP_NAME"
ln -s /Applications "$DMG_ROOT/Applications"

DMG_OUT="$DIST_DIR/QtScrcpy-Plus-v${VERSION}-macOS-arm64.dmg"
hdiutil create \
    -volname "QtScrcpy Plus v${VERSION}" \
    -srcfolder "$DMG_ROOT" \
    -ov -format UDZO \
    "$DMG_OUT"

cp -f "$ROOT_DIR/android-companion/dist/QtScrcpy-Plus-Companion.apk" \
      "$DIST_DIR/QtScrcpy-Plus-Companion.apk"
cp -f "$ROOT_DIR/android-companion/dist/QtScrcpy-Plus-Companion.apk" \
      "$DIST_DIR/QtScrcpy-Plus-Companion-v${VERSION}.apk"

# 6. Generate SHA256SUMS.txt
echo "[6/6] Computing SHA-256 checksums..."
(
    cd "$DIST_DIR"
    shasum -a 256 \
        "QtScrcpy-Plus-v${VERSION}-macOS-arm64.dmg" \
        "QtScrcpy-Plus-v${VERSION}-macOS-arm64.zip" \
        "QtScrcpy-Plus-Companion.apk" \
        "QtScrcpy-Plus-Companion-v${VERSION}.apk" \
        > SHA256SUMS.txt
)

echo "=================================================================="
echo " Release v${VERSION} artifacts ready in: $DIST_DIR"
echo "=================================================================="
ls -lh "$DIST_DIR"
cat "$DIST_DIR/SHA256SUMS.txt"
