#!/usr/bin/env python3
"""The picture at each screen size, in the PC test build: the display line, the borders, and in integer mode every one
of the game's pixels an exact n x n block (one frame of the game read back from the renderer).

    python3 ports/pandory/test/picture_test.py <host build's bin/pandory/tmnt> <tmnt.zip> <work folder>

Needs Pillow."""
import os
import re
import shutil
import subprocess
import sys

from PIL import Image

BIN, ROM, WORK = (os.path.abspath(a) for a in sys.argv[1:4])
HEIGHT = 224
failed = 0
for program in ("TMNT", "TMNT Arcade"):
    for width, height, factor in ((640, 480, 2), (1280, 720, 3), (1024, 600, 2), (384, 224, 1)):
        work = os.path.join(WORK, f"{program.replace(' ', '_')}_{width}x{height}")
        shutil.rmtree(work, ignore_errors=True)
        os.makedirs(work)
        for entry in os.listdir(BIN):
            shutil.copy(os.path.join(BIN, entry), work)
        os.symlink(ROM, os.path.join(work, "tmnt.zip"))
        # TMNT: START past the intro to the menu (its still title); TMNT Arcade: its attract mode
        with open(os.path.join(work, "script"), "w") as out:
            out.write("200 30 d\n208 30 u\n" if program == "TMNT" else "")
            out.write("600 shot shot.bmp\n606 end\n")
        env = dict(os.environ, TMNT_TEST_SCRIPT="script", TMNT_TEST_SIZE=f"{width}x{height}",
                   SDL_VIDEODRIVER="offscreen", SDL_RENDER_DRIVER="software", SDL_AUDIODRIVER="dummy")
        done = subprocess.run([os.path.join(work, program)], cwd=work, env=env, capture_output=True, text=True,
                              errors="replace", timeout=300)
        line = re.findall(r"display: .*", done.stderr)
        picture = Image.open(os.path.join(work, "shot.bmp")).convert("RGB")
        problems = []
        if picture.size != (width, height):
            problems.append(f"the window is {picture.size}")
        found = re.search(r"game (\d+)x\d+, (\w+) [\d.]+x \((\d+)x(\d+)\)", line[-1] if line else "")
        if not found:
            problems.append("no display line")
        else:
            view, mode, shown_w, shown_h = int(found[1]), found[2], int(found[3]), int(found[4])
            if (mode, shown_w, shown_h) != ("integer", view * factor, HEIGHT * factor):
                problems.append(f"{mode} {shown_w}x{shown_h}")
            x0, y0 = (width - shown_w) // 2, (height - shown_h) // 2
            box = picture.getbbox()
            if not box:
                problems.append("black picture")
            elif box[0] < x0 or box[1] < y0 or box[2] > x0 + shown_w or box[3] > y0 + shown_h:
                problems.append(f"drawn at {box}, outside the centred {x0},{y0} {shown_w}x{shown_h}")
            inner = picture.crop((x0, y0, x0 + shown_w, y0 + shown_h))
            small = inner.resize((view, HEIGHT), Image.NEAREST)
            if small.resize((shown_w, shown_h), Image.NEAREST).tobytes() != inner.tobytes():
                problems.append(f"pixels are not exact {factor}x{factor} blocks")
        print(f"{'FAIL' if problems else 'ok  '} {program} {width}x{height}: "
              f"{'; '.join(problems) if problems else line[-1]}")
        failed += bool(problems)
print("picture ok" if not failed else f"{failed} FAILED")
sys.exit(1 if failed else 0)
