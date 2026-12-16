# TMNT for the Pandory DX

Ported from release 1.0.7 (the 1.0.6 port's patch, with the new SPECIAL control added).

Rockchip RK3128 (4 x Cortex-A7), Mali-400, the device's own SDL 2.0.7. Built with the Linaro GCC 6.3.1 of
[pandorydx-toolchain](https://github.com/Poligraf/pandorydx-toolchain) (hard-float, `-mcpu=cortex-a7 -mfpu=neon-vfpv4`).

## Build

```
git clone https://github.com/Poligraf/pandorydx-toolchain          # the compiler and the device's libraries
mkdir -p build/downloads/sdl2
curl -L https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/release-2.0.7 | tar xz -C build/downloads/sdl2
mv build/downloads/sdl2/SDL-release-2.0.7 build/downloads/sdl2/SDL2-2.0.7        # SDL 2.0.7's headers only

cmake -S . -B build/pandory -G Ninja -DCMAKE_TOOLCHAIN_FILE=ports/pandory/linaro_armhf.cmake \
      -DTMNT_PANDORY=ON -DTMNT_PANDORY_SDK=$PWD/pandorydx-toolchain -DCMAKE_BUILD_TYPE=Release
cmake --build build/pandory
```

`build/bin/pandory/` is the result: `TMNT.sh`, `TMNT Arcade.sh` and the folder `tmnt/` (both executables, `font.bmp`,
`input_prompts.bmp`). The games link against the device's `libSDL2-2.0.so.0` from `libraries_from_pandoradx`, so the
link fails if the games call an SDL function SDL 2.0.7 does not have.

## On the device

Copy the folder, put MAME's `tmnt.zip` (World 4 Players) in `tmnt/`, run `TMNT.sh`. The first start takes the assets
out of it (some seconds, into `tmnt/assets/`). What the game says is in `tmnt/tmnt.log`.

## Buttons (the cabinet's keys)

| | Player 1 | Player 2 |
|---|---|---|
| Move | arrows | PageUp, PageDown, Home, End |
| Attack / Jump | A / B | K / L |
| Special (attack and jump at once) | C | M |
| START | 1 | 2 |
| Select | I | 9 |

The other buttons (D to F, N to P) do nothing. **Select is never needed**: in TMNT, START pauses and JUMP goes back
in the menus; in TMNT Arcade, START is a coin too (the arcade game has no start button: a coin, then ATTACK). Select
is Escape's (back, pause) in TMNT and a coin in TMNT Arcade. In TMNT Arcade the service (test) key is F2, as 9 is Select. A game controller works as well; if SDL does not know
the device's buttons as one, `tmnt.log` has a line `Joystick N: <name>, GUID <guid>, no game controller`: write a
mapping for it (SDL_GameControllerDB's format) in `SDL_GAMECONTROLLERCONFIG` in the launcher. The MENU button that
leaves the game is the joystick's button 8 (`-DTMNT_PANDORY_MENU_BUTTON=n` when configuring changes it); Escape
leaves TMNT Arcade.

## Picture size and volume

The picture starts at 1x, the board's 320 x 224 centred, which costs the least per frame (where SDL falls back to
its software renderer, the CPU scales every frame: the log's `Renderer:` line says which one it is). Another size:
`export TMNT_SCALE=2` (or 3, 4; 0 is the whole screen) in the launcher, or `-DTMNT_PANDORY_SCALE=n` when configuring.
TMNT starts at volume 4 of OPTIONS' 0 to 10 (5 is the game's own level; the volume keys and OPTIONS change it and
`tmnt.ini` keeps it); TMNT Arcade, with no OPTIONS, is fixed at the same 4 (`-DTMNT_PANDORY_VOLUME=n`).

## Speed

First log from a Pandory DX (Cortex-A7 at the `performance` governor, opengles2 renderer): the video took about 7.5 ms
a frame, the sound board 2.5 to 5.5, the picture's upload and present 3.5 to 6, of the frame's 16.9 ms; near 59 fps
at rest, 50 to 55 when the sound is busiest. (The lines of 34 and 41 fps were pauses and menus inside the counted
frames; the timing now leaves them out.)

- `runtime/src/video.c` drew each pixel's tile from scratch (about 215,000 times a frame). It now reads each tile's
  row once, draws its 8 pixels from it without a branch each, and leaves a blank row alone; the sprites' cells work
  out their ROM place once. The pixels are the same: `ports/pandory/test/video_check.c` compares them with the first
  version's over random scroll, flip, bank, WIDE and tile data (`cc -std=gnu11 -O2 -Iruntime/include -Iruntime/src
  ports/pandory/test/video_check.c -o video_check && ./video_check`; 4 times as fast on a PC).
- **Sound**: the frames' sound hashes (FNV-1a, a 64-bit product a byte, slow on a 32-bit ARM) are left out unless
  `--sound-hashes` asks for them, the samples' buffers are kept from frame to frame, and the mix finds the sources'
  sample numbers by adding, not by three 64-bit divisions a sample. `ports/pandory/test/sound_check.c` compares the
  mix with the first version's over 20,000 random frames (the same samples; `cc -std=gnu11 -O2 -no-pie
  -Iruntime/include -Iruntime/src ports/pandory/test/sound_check.c -o sound_check
  -Wl,--unresolved-symbols=ignore-all && ./sound_check`).
- **Compiler**: every file is built with the Cortex-A7's own flags, `-mcpu=cortex-a7 -mfpu=neon-vfpv4
  -mfloat-abi=hard` (ARMv7-A, NEON and VFPv4 with fused multiply-add, hardware integer divide, hard-float ABI) and
  `-O3` (the project's own Release; under qemu 25 to 30 percent fewer instructions than `-O2` on the video, sprite and
  YM2151 code; ARM mode and unrolling did not help).
- **NEON**: besides what `-O3` vectorizes alone, a whole 8 pixel tile row (the commonest drawing) is unpacked and
  written with NEON intrinsics, always on. It was checked pixel for pixel against the first version on an emulated ARM.
- **Frame skip**: when a frame ends more than half a frame late, the next frame draws and shows no picture (the one
  before stays; never two in a row), so the game and its sound keep their speed and catch up where they would run
  slow. `TMNT_FRAMESKIP=0` turns it off.
- The launchers set `TMNT_PROFILE=1`: `tmnt.log` gets a line about every 2 seconds, e.g. `profile: 59.2 fps | game 7.1
  (video 7.0) sound 3.0 mix 0.0 picture 4.7 (prep 0.6 upload 1.5 present 2.6) | wait 1.9 ms a frame | 3 of 120
  pictures skipped`. `wait` is what is left of the 16.9 ms; `prep` is the copy and overlays, `upload` the texture's,
  `present` SDL's own.

## What differs from the newer-SDL builds

`ports/sdl2/sdl_compat.h`: SDL 2.0.7 has no `SDL_SetTextureScaleMode` (a texture's filter is the hint of its
creation, so the BILINEAR option makes the frame's texture again), no `SDL_PIXELFORMAT_XRGB8888` (`RGB888`, the same
format), `SDL_GameControllerHasButton` nor `SDL_CONTROLLER_BUTTON_MISC1`. With a newer SDL2 none of it is used.
