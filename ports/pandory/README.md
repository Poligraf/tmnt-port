# TMNT for the Pandory DX

Upstream release v1.1.4. RK3128 (4 x Cortex-A7), Mali-400, the device's own SDL 2.0.7, Linaro GCC 6.3.1 of
[pandorydx-toolchain](https://github.com/Poligraf/pandorydx-toolchain). The player's README is `README.txt`.

## Build

    git submodule update --init --recursive
    sh ports/pandory/build.sh               # --sdk /path/to/pandorydx-toolchain (default /opt/pandorydx)
    sh ports/pandory/package.sh             # dist folder: tmnt.zip (no ROM in it)

`build.sh` uses SDL 2.0.7's headers from `<sdk>/ports/.cache/sdl207/include` or `--sdl2-include <dir>`, else clones them.

## How it is put together

- Upstream's SDL 2 layer (`ports/sdl/sdl2_layer.h`, written for Anbernic's SDL 2.0.12) with what 2.0.7 lacks added.
  The link is against the device's `libSDL2`, so a missing function fails the build.
- `ports/pandory/pandory_scale.h`: whole-number picture sizes; `TMNT_SCALE=integer|fit|stretch|<n>`.
- Cabinet keys: `ports/sdl/controls.c` (TMNT) and `pandory_keys` in `ports/sdl/main.c` (TMNT Arcade).
- Frame skip (`TMNT_FRAMESKIP`), `TMNT_PROFILE` timing lines, audio opened with retries and `AUDIODEV=internal`.

## Tests (PC; the ROM set is linked, never copied; work folders outside the source tree)

    cc -std=gnu11 -Wall ports/pandory/test/scale_test.c -o /tmp/scale_test && /tmp/scale_test
    cc -std=gnu11 -O2 -no-pie -Iruntime/include -Iruntime/src ports/pandory/test/sound_check.c \
       -o /tmp/sound_check -Wl,--unresolved-symbols=ignore-all && /tmp/sound_check
    cmake -S . -B ../build/host -G Ninja -DTMNT_PANDORY=ON -DTMNT_PANDORY_TEST=ON \
       -DTMNT_SDL2_INCLUDE=/opt/pandorydx/ports/.cache/sdl207/include -DTMNT_BIN_DIR=$PWD/../build/host/bin \
       -DCMAKE_BUILD_TYPE=Release && cmake --build ../build/host --target tmnt_pandory_games
    python3 ports/pandory/test/buttons_test.py ../build/host/bin/pandory/tmnt /path/tmnt.zip ../build/buttons
    python3 ports/pandory/test/picture_test.py ../build/host/bin/pandory/tmnt /path/tmnt.zip ../build/picture
