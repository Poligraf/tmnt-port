#!/bin/sh
# Builds TMNT and TMNT Arcade for the Pandory DX. Run from anywhere:
#   sh ports/pandory/build.sh [--sdk /opt/pandorydx] [--sdl2-include <SDL 2.0.7's include folder>]
# Result: build/bin/pandory/
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SDK=/opt/pandorydx
INC=""
while [ $# -gt 0 ]; do
	case "$1" in
		--sdk) SDK=$2; shift 2 ;;
		--sdl2-include) INC=$2; shift 2 ;;
		*) echo "unknown option: $1" >&2; exit 2 ;;
	esac
done
[ -n "$INC" ] || INC="$SDK/ports/.cache/sdl207/include"
if [ ! -f "$INC/SDL.h" ]; then
	INC="$ROOT/build/downloads/sdl2/SDL2-2.0.7/include"
	[ -f "$INC/SDL.h" ] || git clone -q --depth 1 --branch release-2.0.7 https://github.com/libsdl-org/SDL \
		"$ROOT/build/downloads/sdl2/SDL2-2.0.7"
fi
[ -f "$ROOT/tools/core/CMakeLists.txt" ] || [ -n "$(ls "$ROOT/tools/core" 2>/dev/null)" ] ||
	git -C "$ROOT" submodule update --init --recursive
CCACHE=""
command -v ccache >/dev/null 2>&1 &&
	CCACHE="-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache"
cmake -S "$ROOT" -B "$ROOT/build/pandory" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$ROOT/ports/pandory/linaro_armhf.cmake" \
	-DTMNT_PANDORY=ON -DTMNT_PANDORY_SDK="$SDK" -DTMNT_SDL2_INCLUDE="$INC" -DTMNT_BIN_DIR="$ROOT/build/bin" \
	-DCMAKE_BUILD_TYPE=Release $CCACHE
cmake --build "$ROOT/build/pandory" --target tmnt_pandory_games
