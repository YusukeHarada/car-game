#!/bin/bash
# Films the trailer in the real game and turns it into a video. Runs on a Mac.
#   Tools/Trailer/make_trailer.sh preview   one picture per shot, to check the look
#   Tools/Trailer/make_trailer.sh           the whole film
#   Tools/Trailer/make_trailer.sh edit      only redo the video from the last filming
# Set UE_ROOT if Unreal Engine is not in the usual place.
set -euo pipefail

MODE="${1:-film}"
HERE="$(cd "$(dirname "$0")" && pwd)"
PROJECT="$(cd "$HERE/../.." && pwd)"
UE_ROOT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
EDITOR="$UE_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
OUT="$PROJECT/Saved/Trailer"
FRAMES="$OUT/Frames"
VIDEO="$OUT/coastline-drift-trailer.mp4"
NUM_FRAMES=900
NUM_SHOTS=14
MIN_FREE_GB=15

fail() { echo "エラー: $*" >&2; exit 1; }
count() { find "$1" -name '*.jpg' 2>/dev/null | wc -l | tr -d ' '; }
size_of() { ffprobe -v error -select_streams v -show_entries stream=width,height -of csv=p=0:s=x "$1"; }

case "$MODE" in film|preview|edit) ;; *) fail "使い方: $0 [preview|edit]" ;; esac
command -v ffmpeg >/dev/null && command -v ffprobe >/dev/null || fail "ffmpegがありません。brew install ffmpeg で入れてください。"

if [ "$MODE" != edit ]; then
	[ -x "$EDITOR" ] || fail "Unreal Engineが見つかりません: $UE_ROOT"
	[ -f "$PROJECT/Content/Generated/version.txt" ] || fail "車と景色がまだ準備されていません。先にCarGame.uprojectを一度エディタで開いてください。"
	FREE_GB=$(($(df -Pk "$PROJECT" | awk 'NR==2 {print $4}') / 1048576))
	[ "$FREE_GB" -ge "$MIN_FREE_GB" ] || fail "空き容量が${FREE_GB}GBしかありません。${MIN_FREE_GB}GB以上にしてから実行してください。"

	"$UE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" CarGameEditor Mac Development -project="$PROJECT/CarGame.uproject"

	ARGS=(-game -Trailer -windowed -ResX=1920 -ResY=1080 -ForceRes -nosound -nosplash -unattended)
	WANTED=$NUM_FRAMES
	if [ "$MODE" = preview ]; then
		ARGS+=(-TrailerPreview)
		FRAMES="$OUT/Preview"
		WANTED=$NUM_SHOTS
	fi
	rm -rf "$FRAMES" # only ever holds pictures from an earlier filming
	echo "撮影を始めます。終わるとゲームは自動で閉じます。窓は隠さず、最小化もしないでください。"
	caffeinate -dis "$EDITOR" "$PROJECT/CarGame.uproject" "${ARGS[@]}" || echo "注意: ゲームが異常終了しました。撮れた枚数を確かめます。" >&2
	GOT=$(count "$FRAMES")
	[ "$GOT" -eq "$WANTED" ] || fail "${WANTED}枚のうち${GOT}枚しか撮れませんでした。ログ: ~/Library/Logs/Unreal Engine/CarGameEditor/CarGame.log の「Trailer:」の行"
fi

if [ "$MODE" = preview ]; then
	SHEET="$OUT/preview.jpg"
	ffmpeg -v error -y -framerate 1 -i "$FRAMES/%02d.jpg" -vf "scale=640:-2,tile=3x5:padding=6" -frames:v 1 -q:v 3 "$SHEET"
	echo "試し撮りの大きさ: $(size_of "$FRAMES/00.jpg")"
	echo "一覧: $SHEET"
	exit 0
fi

[ "$(count "$FRAMES")" -eq "$NUM_FRAMES" ] && [ -f "$FRAMES/engine.wav" ] || fail "撮影した画像がそろっていません。引数なしで撮り直してください。"
echo "画像の大きさ: $(size_of "$FRAMES/0000.jpg")"

# Pictures come from the game; only the caption, title, fades and music are added.
ffmpeg -v error -y \
	-framerate 30 -i "$FRAMES/%04d.jpg" \
	-loop 1 -framerate 30 -t 30 -i "$HERE/caption.png" \
	-loop 1 -framerate 30 -t 30 -i "$HERE/title.png" \
	-i "$HERE/music.m4a" -i "$FRAMES/engine.wav" \
	-filter_complex "
		[0:v]scale=1920:1080:force_original_aspect_ratio=increase:flags=lanczos:in_range=full:out_range=tv,crop=1920:1080,setsar=1,format=yuv420p[game];
		[1:v]format=rgba,fade=in:st=0.2:d=0.3:alpha=1,fade=out:st=3.3:d=0.4:alpha=1[caption];
		[2:v]format=rgba,fade=in:st=26.8:d=0.3:alpha=1[title];
		[game][caption]overlay[a];[a][title]overlay,fade=in:st=0:d=0.25,fade=out:st=29.4:d=0.6,format=yuv420p[v];
		[3:a]aresample=48000[music];[4:a]aresample=48000,pan=stereo|c0=c0|c1=c0,volume=-8dB[engine];
		[music][engine]amix=inputs=2:duration=first:normalize=0,alimiter=limit=0.9:level=0,afade=out:st=29.4:d=0.6[s]" \
	-map "[v]" -map "[s]" -frames:v "$NUM_FRAMES" -t 30 \
	-c:v libx264 -preset slow -crf 17 -color_range tv -c:a aac -b:a 256k -movflags +faststart "$VIDEO"

MADE=$(ffprobe -v error -count_frames -select_streams v -show_entries stream=nb_read_frames -of csv=p=0 "$VIDEO" | tr -d ',')
[ "$MADE" -eq "$NUM_FRAMES" ] || fail "動画のコマ数が${MADE}です（正しくは${NUM_FRAMES}）。"
echo "完成: $VIDEO"
echo "撮影した画像は消してもかまいません: $FRAMES"
