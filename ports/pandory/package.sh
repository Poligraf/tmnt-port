#!/bin/sh
# tmnt.zip for the card, from a finished build (build.sh). Usage: sh ports/pandory/package.sh [output folder]
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT=${1:-$ROOT/build/dist}
BIN=$ROOT/build/bin/pandory
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
G=$STAGE/tmnt/pandory/tmnt
S=$STAGE/tmnt/roms_pandory/scripts
mkdir -p "$G/licenses" "$S"
cp "$BIN/tmnt/TMNT" "$BIN/tmnt/TMNT Arcade" "$BIN/tmnt/font.bmp" "$BIN/tmnt/input_prompts.bmp" \
	"$BIN/tmnt/chevimanports.bmp" "$G/"
cp "$ROOT/ports/pandory/README.txt" "$G/"
cp "$ROOT/LICENSE" "$G/LICENSE.txt"
cp "$ROOT/docs/package/licenses/MAME.txt" "$G/licenses/"
cp "$ROOT/tools/core/konami/reference/ymfm/LICENSE" "$G/licenses/ymfm.txt"
cp "$ROOT/lan/LICENSE" "$G/licenses/arcade-lan.txt"
cp "$ROOT/ports/sdl/font/License.txt" "$G/licenses/Kenney-Mini.txt"
cp "$ROOT/ports/sdl/prompts/License.txt" "$G/licenses/Kenney-Input-Prompts.txt"
cp "$ROOT/ports/pandory/SDL2.txt" "$G/licenses/SDL2.txt"
cp "$ROOT/ports/pandory/tmnt.sh" "$ROOT/ports/pandory/tmnt_arcade.sh" "$S/"
chmod 755 "$G/TMNT" "$G/TMNT Arcade" "$S"/*.sh
rm -f "$OUT/tmnt.zip"
(cd "$STAGE" && zip -q -r -X "$OUT/tmnt.zip" tmnt)
echo "$OUT/tmnt.zip"
