#!/bin/bash
# Copies what players need, and the code behind it, into a checkout of the public repository.
#   Web/publish.sh ../coastline-drift
set -euo pipefail
[ $# -eq 1 ] || { echo "Usage: $0 <folder>" >&2; exit 1; }
mkdir -p "$1"
TO="$(cd "$1" && pwd)"
cd "$(dirname "$0")/.."
# Never tidy up a folder that is not ours: it must be empty or hold an earlier copy.
if [ -e "$TO/CarGame.uproject" ] || { [ ! -e "$TO/index.html" ] && [ -n "$(ls -A "$TO" | grep -vxE '.git|README.md|LICENSE' || true)" ]; }; then
	echo "This folder holds something else: $TO" >&2
	exit 1
fi

Web/build.sh
rm -rf "$TO"/{Web,Source,Assets} # replaced below
mkdir -p "$TO/Source/CarGame/RaceCore" "$TO/Web"
cp build/web/index.html "$TO/"
cp Web/README.public.md "$TO/README.md"
cp Source/CarGame/RaceCore/{TrackModel,CarSim,RaceSim,CourseMesh}.{h,cpp} Source/CarGame/RaceCore/{DemoDriver,EngineSynth}.h "$TO/Source/CarGame/RaceCore/"
cp -R Assets "$TO/"
cp -R Web/{src,test} Web/{play.gif,record.cjs} Web/{bridge,synth}.cpp Web/{build.sh,build.mjs,page.html,package.json,package-lock.json} "$TO/Web/"
printf 'build/\nnode_modules/\n.DS_Store\n' > "$TO/.gitignore"
printf '*.sh text eol=lf\n*.gif binary\n*.jpg binary\n*.png binary\n*.glb binary\n' > "$TO/.gitattributes"

# Nothing personal goes out.
if grep -rInE --exclude=index.html --exclude=package-lock.json '[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+\.[A-Za-z]{2,}|/Users/|/home/|claude\.ai|ghp_|BEGIN [A-Z ]*PRIVATE KEY' "$TO" --exclude-dir=.git ||
	grep -oE '/Users/[a-z]+|/home/[a-z]+/|[A-Za-z0-9._%+-]+@gmail\.com|claude\.ai' "$TO/index.html"; then
	echo "Stopped: the lines above should not be public." >&2
	exit 1
fi
echo "Ready to commit: $TO"
