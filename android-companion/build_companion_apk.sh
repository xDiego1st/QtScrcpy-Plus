#!/usr/bin/env bash
set -euo pipefail

# QtScrcpy Plus Companion (com.qtscrcpy.plus.companion) Deterministic APK Builder
# Builds cleanly with official Android SDK CLI tools (aapt2 + javac + d8 + zipalign + apksigner)

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
SDK_DIR="${ANDROID_HOME:-$HOME/Library/Android/sdk}"

BUILD_TOOLS_DIR="$(ls -d "$SDK_DIR/build-tools/"* 2>/dev/null | sort -V | tail -n 1 || true)"
PLATFORM_DIR="$(ls -d "$SDK_DIR/platforms/android-"* 2>/dev/null | grep -E 'android-[0-9]+$' | sort -V | tail -n 1 || true)"

if [[ -z "$BUILD_TOOLS_DIR" || -z "$PLATFORM_DIR" ]]; then
    echo "ERROR: Android SDK build-tools or platforms not found under $SDK_DIR" >&2
    exit 1
fi

AAPT2="$BUILD_TOOLS_DIR/aapt2"
D8="$BUILD_TOOLS_DIR/d8"
ZIPALIGN="$BUILD_TOOLS_DIR/zipalign"
APKSIGNER="$BUILD_TOOLS_DIR/apksigner"
ANDROID_JAR="$PLATFORM_DIR/android.jar"

BUILD_DIR="$SCRIPT_DIR/build"
DIST_DIR="$SCRIPT_DIR/dist"
GEN_DIR="$BUILD_DIR/gen"
OBJ_DIR="$BUILD_DIR/obj"
DEX_DIR="$BUILD_DIR/dex"
RES_ZIP="$BUILD_DIR/resources.zip"
UNALIGNED_APK="$BUILD_DIR/companion-unaligned.apk"
ALIGNED_APK="$BUILD_DIR/companion-aligned.apk"
FINAL_APK="$DIST_DIR/QtScrcpy-Plus-Companion.apk"
DESKTOP_BUNDLED_APK="$ROOT_DIR/QtScrcpy/companion/QtScrcpy-Plus-Companion.apk"

KEYSTORE_PATH="${ANDROID_KEYSTORE_PATH:-$HOME/.android/qtscrcpy_plus_release.jks}"
KEY_ALIAS="${ANDROID_KEY_ALIAS:-qtscrcpyplus}"
KEY_PASS="${ANDROID_KEY_PASS:-qtscrcpyplus2026}"

rm -rf "$BUILD_DIR"
mkdir -p "$GEN_DIR" "$OBJ_DIR" "$DEX_DIR" "$DIST_DIR" "$(dirname "$DESKTOP_BUNDLED_APK")"

if [[ ! -f "$KEYSTORE_PATH" ]]; then
    echo "[CompanionAPK] Generating local release signing keystore at $KEYSTORE_PATH (outside git)..."
    mkdir -p "$(dirname "$KEYSTORE_PATH")"
    keytool -genkeypair -v \
        -keystore "$KEYSTORE_PATH" \
        -storepass "$KEY_PASS" \
        -keypass "$KEY_PASS" \
        -alias "$KEY_ALIAS" \
        -keyalg RSA -keysize 2048 -validity 10000 \
        -dname "CN=QtScrcpy Plus, OU=xDiego1st, O=QtScrcpy Plus Studio, L=ID, C=ID" >/dev/null 2>&1
fi

echo "[CompanionAPK] Using Build-Tools: $(basename "$BUILD_TOOLS_DIR"), Platform: $(basename "$PLATFORM_DIR")"

# 1. Compile Android resources
"$AAPT2" compile --dir "$SCRIPT_DIR/res" -o "$RES_ZIP"

# 2. Link resources & generate R.java
"$AAPT2" link \
    -I "$ANDROID_JAR" \
    --manifest "$SCRIPT_DIR/AndroidManifest.xml" \
    --java "$GEN_DIR" \
    -o "$UNALIGNED_APK" \
    "$RES_ZIP"

# 3. Compile Java sources
JAVA_FILES=()
while IFS= read -r -d '' f; do
    JAVA_FILES+=("$f")
done < <(find "$SCRIPT_DIR/src" "$GEN_DIR" -name '*.java' -print0)

javac --release 11 \
    -classpath "$ANDROID_JAR" \
    -d "$OBJ_DIR" \
    "${JAVA_FILES[@]}"

# 4. Dex bytecode with d8
CLASS_FILES=()
while IFS= read -r -d '' f; do
    CLASS_FILES+=("$f")
done < <(find "$OBJ_DIR" -name '*.class' -print0)

"$D8" \
    --release \
    --min-api 26 \
    --lib "$ANDROID_JAR" \
    --output "$DEX_DIR" \
    "${CLASS_FILES[@]}"

# 5. Pack classes.dex into APK
(cd "$DEX_DIR" && zip -q -u "$UNALIGNED_APK" classes.dex)

# 6. Zipalign & sign with v1/v2/v3 APK Signature Scheme
"$ZIPALIGN" -f -p 4 "$UNALIGNED_APK" "$ALIGNED_APK"
"$APKSIGNER" sign \
    --ks "$KEYSTORE_PATH" \
    --ks-key-alias "$KEY_ALIAS" \
    --ks-pass "pass:$KEY_PASS" \
    --key-pass "pass:$KEY_PASS" \
    --out "$FINAL_APK" \
    "$ALIGNED_APK"

# 7. Verify signature & manifest
"$APKSIGNER" verify --verbose "$FINAL_APK" | head -n 6
"$AAPT2" dump badging "$FINAL_APK" | head -n 4

# 8. Copy into Desktop app bundle source directory
cp -f "$FINAL_APK" "$DESKTOP_BUNDLED_APK"
ls -lh "$FINAL_APK" "$DESKTOP_BUNDLED_APK"
echo "[CompanionAPK] SUCCESS: Built and verified $FINAL_APK"
