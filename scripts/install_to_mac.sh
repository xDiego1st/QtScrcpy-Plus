#!/usr/bin/env bash
set -euo pipefail

# QtScrcpy Plus • Mandatory Clean MacBook Installer
# Always terminates running instances and deletes ALL previous QtScrcpy / QtScrcpyPlus
# app bundles in /Applications and ~/Applications before installing the new build.

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
VERSION="$(tr -d ' \t\r\n' < "$ROOT_DIR/QtScrcpy/appversion")"
SRC_APP="${1:-$ROOT_DIR/dist/stage_v${VERSION}/QtScrcpyPlus.app}"
DEST_APP="/Applications/QtScrcpyPlus.app"
LSREGISTER="/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister"

if [[ ! -d "$SRC_APP" ]]; then
    echo "ERROR: Source app bundle not found: $SRC_APP" >&2
    exit 1
fi

echo "=================================================================="
echo " Clean MacBook Install: QtScrcpy Plus v${VERSION}"
echo "=================================================================="

echo "[1/4] Stopping any running QtScrcpy / QtScrcpyPlus processes..."
osascript -e 'tell application "QtScrcpyPlus" to quit' 2>/dev/null || true
osascript -e 'tell application "QtScrcpy" to quit' 2>/dev/null || true
sleep 1
killall -TERM QtScrcpyPlus QtScrcpy 2>/dev/null || true
sleep 1
killall -9 QtScrcpyPlus QtScrcpy 2>/dev/null || true

echo "[2/4] Removing ALL previous QtScrcpy / QtScrcpyPlus versions..."
OLD_BUNDLES=(
    "/Applications/QtScrcpy.app"
    "/Applications/QtScrcpyPlus.app"
    "$HOME/Applications/QtScrcpy.app"
    "$HOME/Applications/QtScrcpyPlus.app"
)
for old in "${OLD_BUNDLES[@]}"; do
    if [[ -e "$old" ]]; then
        echo "  - Unregistering & deleting previous app: $old"
        "$LSREGISTER" -u "$old" 2>/dev/null || true
        rm -rf "$old"
    fi
done

# Catch any other variant names like QtScrcpy*.app in /Applications or ~/Applications
for dir in "/Applications" "$HOME/Applications"; do
    if [[ -d "$dir" ]]; then
        while IFS= read -r -d '' found; do
            echo "  - Unregistering & deleting previous app: $found"
            "$LSREGISTER" -u "$found" 2>/dev/null || true
            rm -rf "$found"
        done < <(find "$dir" -maxdepth 1 -iname "*scrcpy*.app" -print0 2>/dev/null)
    fi
done

echo "[3/4] Installing fresh $SRC_APP -> $DEST_APP via ditto..."
ditto "$SRC_APP" "$DEST_APP"
# Only strip quarantine xattr (NEVER xattr -cr, which strips com.apple.cs.* on scrcpy-server!)
xattr -dr com.apple.quarantine "$DEST_APP" 2>/dev/null || true

echo "[4/4] Verifying strict code signature & registering with LaunchServices..."
codesign --verify --deep --strict --verbose=2 "$DEST_APP"
"$LSREGISTER" -f "$DEST_APP" 2>/dev/null || true

echo "=== Installed Bundle Info ==="
/usr/libexec/PlistBuddy \
    -c "Print :CFBundleDisplayName" \
    -c "Print :CFBundleShortVersionString" \
    -c "Print :CFBundleIdentifier" \
    "$DEST_APP/Contents/Info.plist"

echo "=== Remaining *scrcpy*.app in /Applications and ~/Applications ==="
find /Applications "$HOME/Applications" -maxdepth 1 -iname "*scrcpy*.app" -ls 2>/dev/null || true
echo "SUCCESS: Installed $DEST_APP (all previous QtScrcpy versions removed)."
