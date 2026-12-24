#!/bin/bash
# Turns the game into a Mac app that runs without Unreal Engine, and zips it
# together with the instructions for whoever receives it. Runs on a Mac.
#   Tools/Release/make_mac_app.sh
# Set UE_ROOT if Unreal Engine is not in the usual place.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
PROJECT="$(cd "$HERE/../.." && pwd)"
UE_ROOT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
OUT="$PROJECT/Saved/Release"
BUILD="$OUT/Build"
NAME="Coastline Drift"
FOLDER="$OUT/$NAME"
APP="$FOLDER/$NAME.app"
ZIP="$OUT/CoastlineDrift-Mac.zip"
MIN_FREE_GB=15

fail() { echo "エラー: $*" >&2; exit 1; }

UAT="$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh"
[ -f "$UAT" ] || fail "Unreal Engineが見つかりません: $UE_ROOT"

# Without these the app would be made with plain boxes for cars, and no warning.
WANTED=$(sed -n 's/^VERSION = "\(.*\)"$/\1/p' "$PROJECT/Content/Python/carassets.py")
FOUND=$(cat "$PROJECT/Content/Generated/version.txt" 2>/dev/null || true)
[ -n "$WANTED" ] && [ "$FOUND" = "$WANTED" ] || fail "車と景色がまだ準備されていません。先にCarGame.uprojectをエディタで開き、「準備ができました」と出るまで待ってください。"

FREE_GB=$(($(df -Pk "$PROJECT" | awk 'NR==2 {print $4}') / 1048576))
[ "$FREE_GB" -ge "$MIN_FREE_GB" ] || fail "空き容量が${FREE_GB}GBしかありません。${MIN_FREE_GB}GB以上にしてから実行してください。"

rm -rf "$BUILD" "$FOLDER" "$ZIP" # only ever holds what this script made
mkdir -p "$BUILD" "$FOLDER"

echo "アプリを書き出します。初回は時間がかかります。"
bash "$UAT" BuildCookRun -project="$PROJECT/CarGame.uproject" -noP4 -utf8output -unattended \
	-platform=Mac -clientconfig=Shipping -specifiedarchitecture=arm64 \
	-build -cook -stage -pak -iostore -compressed -package -nodebuginfo \
	-archive -archivedirectory="$BUILD" \
	|| fail "書き出しに失敗しました。上の最初の「error」の行を確かめてください。"

APPS=$(find "$BUILD" -name '*.app' -prune -print)
[ -n "$APPS" ] || fail "書き出しは終わりましたが、アプリが見つかりません: $BUILD"
[ "$(echo "$APPS" | wc -l)" -eq 1 ] || fail "アプリが2つ以上あります: $APPS"
ditto "$APPS" "$APP"

EXECUTABLE="$APP/Contents/MacOS/$(plutil -extract CFBundleExecutable raw "$APP/Contents/Info.plist")"
lipo -archs "$EXECUTABLE" | grep -qw arm64 || fail "Apple Silicon用のアプリになっていません。"
if ! codesign --verify --deep --strict "$APP"; then
	echo "署名を付け直します。"
	codesign --force --deep --sign - "$APP"
	codesign --verify --deep --strict "$APP" || fail "アプリの署名が正しくありません。"
fi

cp "$HERE/はじめにお読みください.txt" "$FOLDER/"
# Plain zip can lose the signature and the permission to run.
ditto -c -k --sequesterRsrc --keepParent "$FOLDER" "$ZIP"

echo "アプリ: $APP"
echo "渡すファイル: $ZIP（$(du -h "$ZIP" | awk '{print $1}')）"
