#!/bin/sh
# Renders every screen to GIFs on your computer, no board needed.
#   tools/preview.sh [width] [height] [output folder] [message]
set -e
cd "$(dirname "$0")/.."
W=${1:-240} H=${2:-135} OUT=${3:-preview} MSG=${4:-"HI <3"}
mkdir -p "$OUT"
BIN=$(mktemp)
c++ -std=c++17 -Wall -Wextra -O1 -fsanitize=address,undefined tools/preview.cpp src/scene.cpp -o "$BIN"
i=0
for name in hangry fed sleepy happy face heart sparkles message clock; do
  "$BIN" "$W" "$H" $i 50 "$OUT/$i-$name.rgb" "$MSG"
  i=$((i + 1))
done
rm -f "$BIN"
uv run --no-project --with pillow python tools/make_gifs.py "$OUT" "$W" "$H"
echo "Wrote $OUT"
