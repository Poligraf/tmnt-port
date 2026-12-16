#!/usr/bin/env python3
"""Every cabinet button through the games' own input path, in the PC test build (ports/pandory/test/test_hook.h).

    python3 ports/pandory/test/buttons_test.py <host build's bin/pandory/tmnt> <tmnt.zip> <work folder>

The ROM set is linked, never copied; the work folder must be outside the source tree."""
import os
import re
import shutil
import subprocess
import sys

UP, DOWN, LEFT, RIGHT, A, B, C, D, E, F = 82, 81, 80, 79, 4, 5, 6, 7, 8, 9
P2UP, P2DOWN, P2LEFT, P2RIGHT, K, L, M, N, O, P = 75, 78, 74, 77, 14, 15, 16, 17, 18, 19
START1, START2, SELECT1, SELECT2, F2 = 30, 31, 12, 38, 59
# the board's bits (runtime/include/tmnt/machine.h)
BIT = {"left": 0x01, "right": 0x02, "up": 0x04, "down": 0x08, "jump": 0x10, "attack": 0x20}
PAGE_MENU, PAGE_GAME = 2, 15


class Script:
    def __init__(self, frame):
        self.frame, self.lines, self.checks = frame, [], []

    def at(self, what):
        self.lines.append((self.frame, what))

    def wait(self, frames):
        self.frame += frames

    def press(self, name, keys, check, hold=8, after=24):
        """Holds 'keys' and then lets them go; 'check' is called with the states seen from the press to the end."""
        first = self.frame
        for key in keys:
            self.at(f"{key} d")
        self.wait(hold)
        for key in keys:
            self.at(f"{key} u")
        self.wait(after)
        self.checks.append((name, first, self.frame, check))

    def shot(self, name):
        self.at(f"shot {name}.bmp")
        self.wait(2)


def held(player, *bits):
    wanted = sum(BIT[b] for b in bits)

    def check(states):
        seen = {s[player] for s in states} - {0}
        return None if seen == ({wanted} if wanted else set()) else f"{player} read {sorted(seen)}, not {wanted}"
    return check


def reached(**want):
    def check(states):
        last = states[-1]
        wrong = {k: last.get(k) for k, v in want.items() if last.get(k) != v}
        return f"ended with {wrong}, wanted {want}" if wrong else None
    return check


def coin(mask):
    def check(states):
        seen = 0
        for s in states:
            seen |= s["coins"]
        return None if seen == mask else f"coins read {seen:#x}, not {mask:#x}"
    return check


def run(program, script, work, name):
    work = os.path.join(work, name)
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    for entry in os.listdir(BIN):
        shutil.copy(os.path.join(BIN, entry), work)
    os.symlink(ROM, os.path.join(work, "tmnt.zip"))
    with open(os.path.join(work, "script"), "w") as out:
        out.writelines(f"{f} {w}\n" for f, w in script.lines)
        out.write(f"{script.frame + 30} end\n")
    env = dict(os.environ, TMNT_TEST_SCRIPT="script", TMNT_TEST_SIZE="640x480", SDL_VIDEODRIVER="offscreen",
               SDL_RENDER_DRIVER="software", SDL_AUDIODRIVER="dummy")
    done = subprocess.run([os.path.join(work, program)], cwd=work, env=env, capture_output=True, text=True,
                          errors="replace", timeout=600)
    with open(os.path.join(work, "log"), "w") as out:
        out.write(done.stderr)
    states = {}
    for line in done.stderr.splitlines():
        if re.match(r"test: \d+ ", line):
            fields = dict(part.split("=") for part in line.split()[2:])
            state = {k: int(v, 16 if k in ("p1", "p2", "coins") else 10) for k, v in fields.items()}
            states[int(line.split()[1])] = state
    return done, states


def judge(title, script, states):
    failed = 0
    for name, first, last, check in script.checks:
        window = [states[f] for f in range(first + 1, last + 1) if f in states]
        problem = check(window) if window else "the game had ended"
        print(f"{'FAIL' if problem else 'ok  '} {title}: {name}" + (f": {problem}" if problem else ""))
        failed += bool(problem)
    return failed


def console():
    s = Script(200)
    s.press("START skips the intro", [START1], reached(page=PAGE_MENU), after=150)
    s.press("menu is up", [], reached(page=PAGE_MENU, choice=0))
    s.press("P1 down moves the menu", [DOWN], reached(choice=1))
    s.press("P1 up moves back", [UP], reached(choice=0))
    s.press("P2 PageDown moves the menu", [P2DOWN], reached(choice=1))
    s.press("P2 PageUp moves back", [P2UP], reached(choice=0))
    for _ in range(3):
        s.press("down to OPTIONS", [DOWN], lambda states: None)
    s.press("A opens OPTIONS", [A], lambda st: None if st[-1]["page"] != PAGE_MENU else "still the menu", after=60)
    s.press("B goes back", [B], reached(page=PAGE_MENU), after=240)
    s.press("A opens OPTIONS again", [A], lambda st: None if st[-1]["page"] != PAGE_MENU else "still the menu", after=60)
    s.press("SELECT goes back", [SELECT1], reached(page=PAGE_MENU), after=240)
    s.press("up to the top", [UP], lambda states: None)
    s.press("up", [UP], lambda states: None)
    s.press("up to ARCADE", [UP], reached(choice=0))
    s.press("START picks ARCADE", [START1], lambda st: None if st[-1]["page"] != PAGE_MENU else "still the menu", after=160)
    s.press("A picks a turtle", [A], reached(page=PAGE_GAME), after=60)
    s.wait(1100)    # (the intro, to the first area)
    s.shot("game")
    for name, key, bits in (("up", UP, ("up",)), ("down", DOWN, ("down",)), ("left", LEFT, ("left",)),
                            ("right", RIGHT, ("right",)), ("A = attack", A, ("attack",)), ("B = jump", B, ("jump",)),
                            ("C = special", C, ("attack", "jump")), ("D unused", D, ()), ("E unused", E, ()),
                            ("F unused", F, ())):
        s.press(f"P1 {name}", [key], held("p1", *bits))
    s.press("P2 START joins", [START2], reached(paused=0), after=200)
    for name, key, bits in (("PageUp = up", P2UP, ("up",)), ("PageDown = down", P2DOWN, ("down",)),
                            ("Home = left", P2LEFT, ("left",)), ("End = right", P2RIGHT, ("right",)),
                            ("K = attack", K, ("attack",)), ("L = jump", L, ("jump",)),
                            ("M = special", M, ("attack", "jump")), ("N unused", N, ()), ("O unused", O, ()),
                            ("P unused", P, ())):
        s.press(f"P2 {name}", [key], held("p2", *bits))
    s.wait(10)
    s.shot("moved")
    for name, key in (("P1 START", START1), ("P1 SELECT", SELECT1), ("P2 START", START2), ("P2 SELECT", SELECT2)):
        s.press(f"{name} pauses", [key], reached(paused=1))
        s.press(f"{name} closes the pause", [key], reached(paused=0))
    s.press("START pauses", [START1], reached(paused=1))
    s.press("B continues", [B], reached(paused=0))
    s.press("START pauses (P2's L next)", [START1], reached(paused=1))
    s.press("L continues", [L], reached(paused=0))
    s.press("START pauses (to quit)", [START1], reached(paused=1))
    s.shot("pause")
    s.press("down", [DOWN], reached(paused=1))
    s.press("down to QUIT GAME", [DOWN], reached(paused=1))
    s.press("A quits the game to the menu", [A], reached(paused=0, page=PAGE_MENU), after=200)
    for _ in range(4):
        s.press("down to EXIT", [DOWN], lambda states: None)
    s.press("EXIT is the last line", [], reached(choice=4))
    s.at(f"{A} d")
    s.wait(8)
    s.at(f"{A} u")
    s.wait(200)
    done, states = run("TMNT", s, WORK, "console")
    failed = judge("TMNT", s, states)
    ok = done.returncode == 0 and "test: end" not in done.stderr
    print(f"{'ok  ' if ok else 'FAIL'} TMNT: menu EXIT ends the game with code 0 (got {done.returncode})")
    return failed + (not ok)


def arcade():
    s = Script(600)
    s.press("P1 SELECT is coin 1", [SELECT1], coin(0x01), after=60)
    s.press("P2 SELECT is coin 2", [SELECT2], coin(0x02), after=60)
    s.press("P1 START is coin 1", [START1], coin(0x01), after=60)
    s.press("P2 START is coin 2", [START2], coin(0x02), after=60)
    s.press("F2 is the service key", [F2], coin(0x10), after=60)
    for name, key, bits in (("up", UP, ("up",)), ("down", DOWN, ("down",)), ("left", LEFT, ("left",)),
                            ("right", RIGHT, ("right",)), ("A = attack", A, ("attack",)), ("B = jump", B, ("jump",)),
                            ("C = special", C, ("attack", "jump")), ("D unused", D, ())):
        s.press(f"P1 {name}", [key], held("p1", *bits))
    for name, key, bits in (("PageUp", P2UP, ("up",)), ("PageDown", P2DOWN, ("down",)), ("Home", P2LEFT, ("left",)),
                            ("End", P2RIGHT, ("right",)), ("K = attack", K, ("attack",)), ("L = jump", L, ("jump",)),
                            ("M = special", M, ("attack", "jump")), ("N unused", N, ())):
        s.press(f"P2 {name}", [key], held("p2", *bits))
    s.press("1+2 for 1 second stays in", [START1, START2], lambda st: None if len(st) > 60 else "left", hold=60)
    s.shot("arcade")
    s.at(f"{START1} d")
    s.at(f"{START2} d")
    s.wait(240)
    done, states = run("TMNT Arcade", s, WORK, "arcade")
    failed = judge("Arcade", s, states)
    ok = done.returncode == 0 and "1 and 2 held: leaving" in done.stderr
    print(f"{'ok  ' if ok else 'FAIL'} Arcade: 1+2 held 2 seconds leaves with code 0 (got {done.returncode})")
    return failed + (not ok)


BIN, ROM, WORK = (os.path.abspath(a) for a in sys.argv[1:4])
total = console() + arcade()
print("buttons ok" if not total else f"{total} FAILED")
sys.exit(1 if total else 0)
