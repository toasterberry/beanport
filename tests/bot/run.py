#!/usr/bin/env python3
"""A bot that plays the PC version by itself: looks for crashes and freezes, and records what the story leaves out.

    tests/bot/run.py check                        plays the kept recordings; which functions has nothing run yet?
    tests/bot/run.py random SECONDS [PLACE...]    random presses, going on wherever new code ran
    tests/bot/run.py timing SECONDS [PLACE...]    one press after every delay, for attacks that want a moment
    tests/bot/run.py visit PLACE NAME GOAL...     goes to a room (R028), turns a switch on (F3b) or digs for it (dF3b)
    tests/bot/run.py border win|lose              Border Jump: every level, or losing and giving up
    tests/bot/run.py room PLACE                   a room as text
    tests/bot/run.py keep FILE.mov                adds a new recording to the kept ones, for tests/replay/run.py

PLACE: a frame of the story (the last saved state before it is taken), or the NAME of a kept recording for its end,
NAME:50 for the middle. Without any, random and timing go through all of them.

The recordings are those of tests/replay/run.py, and RECORDINGS and SDL are used in the same way. All else goes to
build/tests/bot: the results of a search to random/ and timing/, new recordings to new/. scripts.py shows what sets a
switch.
"""
import argparse
import collections
import glob
import json
import os
import re
import shutil
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [os.path.join(ROOT, "tests", "replay"), HERE]  # "run" is the one there
import build  # noqa: E402
import scripts  # noqa: E402
from bot import OUT, Bot, Code, describe_crash, merge  # noqa: E402
from run import MOVE, OLD_MOVES, read_moves  # noqa: E402

STATE_EVERY = 40000  # frames
BORDER_JUMP = 2786310  # frame of the story: beside the game, with levels 3 and 4 still to win
ORDER_ORDINARY, ORDER_ATTACKS = 7, 8  # as in tests/replay/player.h
PRINT = threading.Lock()


def slashes(path):
    return os.path.abspath(path).replace("\\", "/")


def say(*text):
    with PRINT:
        print(*text, flush=True)


# ==========================================================================
# Kept recordings, and states on the way through the story
# ==========================================================================

class Kept:
    def __init__(self):
        self.folder = slashes(os.environ.get("RECORDINGS", os.path.join(ROOT, "..", "private", "story")))
        self.list = f"{self.folder}/side/list.json"
        with open(self.list) as f:
            self.side = json.load(f)
        with open(OUT + "/regions.txt") as f:
            number = f.readline().split()[0]
        self.states = OUT + "/states"
        self.story_code = f"{self.states}/story.cov"
        starts = {side["start"] for side in self.side.values()} | {BORDER_JUMP}
        key = f"{number} {sorted(starts)}"
        if not self.is_done(key):
            self.make_states(starts)
            with open(f"{self.states}/done.txt", "w") as f:
                f.write(key)
        self.frames = sorted(int(os.path.basename(f)[:-4]) for f in glob.glob(f"{self.states}/*.bin"))

    def is_done(self, key):
        try:
            with open(f"{self.states}/done.txt") as f:
                return f.read() == key
        except FileNotFoundError:
            return False

    def make_states(self, starts):
        say("playing the story once for the states ...")
        shutil.rmtree(self.states, ignore_errors=True)
        os.makedirs(self.states)
        moves = read_moves(f"{self.folder}/story.mov")
        frames = sum(not move[1] for move in moves)
        with open(f"{self.states}/list.txt", "w") as f:
            f.writelines(f"{n} {self.state(n)}\n" for n in sorted({*range(6000, frames, STATE_EVERY), *starts}))
        with Bot() as bot:
            bot.do("bases", f"{self.states}/list.txt")
            state = bot.play(f"{self.folder}/story.mov", OLD_MOVES)
            if state["crashed"] or state["frame"] != frames:
                sys.exit(f"the story ends at frame {state['frame']}, not {frames}: {describe_crash(bot.do('crash'))}")
            bot.do("covsave", self.story_code)

    def state(self, frame):
        return f"{self.states}/{frame:07}.bin"

    def places(self):
        names = [name for name, side in self.side.items() if side["use"]]
        return [str(frame) for frame in self.frames] + [name + part for name in names for part in (":50", "")]

    def open(self, place):
        """-> a bot at the place"""
        name, _, percent = place.partition(":")
        if name.isdigit():
            before = [frame for frame in self.frames if frame <= int(name)]
            if not before:
                sys.exit(f"{place}: the first state is at frame {self.frames[0]}")
            return Bot(self.state(before[-1]))
        if name not in self.side:
            sys.exit(f"{place}: no such recording")
        moves = read_moves(f"{self.folder}/side/{name}.mov")
        moves = moves[:len(moves) * int(percent or 100) // 100]
        part = f"{OUT}/new/{place.replace(':', '_')}_{threading.get_ident()}.part"
        os.makedirs(os.path.dirname(part), exist_ok=True)
        with open(part, "wb") as f:
            f.write(b"".join(MOVE.pack(*move) for move in moves))
        bot = Bot(self.state(self.side[name]["start"]))
        bot.play(part)
        os.remove(part)
        return bot


def end_of(state):
    return [state["room"], state["x"], state["y"], state["frame"], state["flags"]]


# ==========================================================================
# check
# ==========================================================================

def check(kept, args):
    folder = OUT + "/check"
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)

    def one(name):
        side = kept.side[name]
        try:
            with Bot(kept.state(side["start"])) as bot:
                state = bot.play(f"{kept.folder}/side/{name}.mov")
                trouble = describe_crash(bot.do("crash")) if state["crashed"] else None
                bot.do("covsave", f"{folder}/{name}.cov")
        except RuntimeError as error:
            trouble, state = str(error), None
        if not trouble and end_of(state) != side["end"]:
            trouble = f"ends at {end_of(state)}, not {side['end']}"
        say(f"{name:14} {trouble or 'ok'}")
        return trouble

    with ThreadPoolExecutor(args.jobs) as pool:
        failed = [trouble for trouble in pool.map(one, kept.side) if trouble]
    merge([kept.story_code, *glob.glob(folder + "/*.cov"), *glob.glob(OUT + "/random/*/end.cov"),
           *glob.glob(OUT + "/timing/*/end.cov")], folder + "/all.cov")
    code = Code()
    ran = code.functions(folder + "/all.cov")
    missing = collections.defaultdict(list)
    for name in sorted(set(code.sources) - set(ran)):
        missing[code.sources[name]].append(name)
    with open(folder + "/missing.txt", "w") as f:
        for source, names in sorted(missing.items(), key=lambda m: -len(m[1])):
            f.write(f"{source}: {' '.join(names)}\n")
    say(f"{len(ran)} of {len(code.sources)} functions ran; the others are in {folder}/missing.txt")
    if failed:
        sys.exit(f"{len(failed)} of {len(kept.side)} failed")
    say(f"the story and all {len(kept.side)} others end as they should")


# ==========================================================================
# random, timing
# ==========================================================================

def search(kept, args):
    folder = f"{OUT}/{args.what}"
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    known = folder + "/known.cov"
    shutil.copy(kept.story_code, known)
    lock = threading.Lock()

    def one(place):
        out = f"{folder}/{place.replace(':', '_')}"
        os.makedirs(out)
        try:
            with kept.open(place) as bot:
                with lock:
                    bot.do("covload", known)
                if args.ordinary:
                    bot.do("order", ORDER_ORDINARY, *args.ordinary)
                if args.attacks:
                    bot.do("order", ORDER_ATTACKS, 0, 0, 0)
                room = bot.state()["room"]
                result = bot.do(args.what, args.seconds, out, sum(map(ord, place)), limit=args.seconds + 300)
                bot.do("covsave", out + "/end.cov")
        except RuntimeError as error:
            say(f"{place:14} {error}")
            return True
        with lock:
            merge([known, out + "/end.cov"], known)
        say(f"{place:14} room {room:03x}: {result}")
        return False

    with ThreadPoolExecutor(args.jobs) as pool:
        failed = sum(pool.map(one, args.places or kept.places()))
    code = Code()
    new = set(code.functions(known)) - set(code.functions(kept.story_code))
    say(f"{len(new)} functions ran that the story does not run: {' '.join(sorted(new))}")
    crashes = {}
    for log in glob.glob(folder + "/*/log.txt"):
        with open(log) as f:
            for line in f:
                crashes.setdefault(describe_crash(line), f"{os.path.dirname(log)}/{line.split()[-1]}")
    for crash, path in crashes.items():
        say(f"{crash}\n    {path}")
    if crashes or failed:
        sys.exit(f"{len(crashes)} crashes, {failed} searches failed")
    say("no crashes")


# ==========================================================================
# visit
# ==========================================================================

class Visit:
    """Goes to places by real presses. A state file has all it did up to the last success; from there it goes on."""

    def __init__(self, bot, name, seconds):
        self.name, self.seconds = f"{OUT}/new/{name}", seconds
        os.makedirs(OUT + "/new/" + name + ".d", exist_ok=True)
        self.bot, self.seed = bot, 0
        self.save()

    def save(self):
        self.bot.do("save", self.name + ".bin")
        self.bot.do("moves", self.name + ".mov")
        self.back()
        self.have = self.bot.flags()[0]

    def back(self):
        self.bot.close()
        self.bot = Bot(self.name + ".bin")
        self.bot.do("dir", self.name + ".d")
        self.seed += 1
        self.bot.do("seed", self.seed)

    def crashed(self):
        if not self.bot.state()["crashed"]:
            return False
        self.bot.do("moves", self.name + "_crash.mov")
        sys.exit(f"{describe_crash(self.bot.do('crash'))}\n    {self.name}_crash.mov")

    def room(self, room):
        state = self.bot.state()
        if state["room"] == room and state["inRoom"]:
            return True
        self.bot.do("aim", f"{room:x}")
        self.bot.do("until", room, self.seconds, limit=self.seconds + 300)
        self.crashed()
        if self.bot.state()["room"] != room:
            say(f"   no way to {room:03x}, only to {self.bot.state()['room']:03x}")
            self.back()
            return False
        self.bot.settle()
        self.crashed()
        self.save()
        return True

    def spots(self, switch):
        """Where the scripts are that turn it on -> room, cell or number of the object"""
        rooms = []
        with open(OUT + "/switches.json") as f:
            for _, _, place in json.load(f).get(switch, {"set": []})["set"]:
                if found := re.fullmatch(r"object (\d+) of (\w+)", place):
                    rooms.append((int(found[2], 16), int(found[1]), None))
                elif found := re.fullmatch(r"zone (\w+) at (\d+),(\d+)", place):
                    rooms.append((int(found[1], 16), None, (int(found[2]), int(found[3]))))
                elif found := re.fullmatch(r"enter (\w+)", place):
                    rooms.append((int(found[1], 16), None, None))
        return list(dict.fromkeys(rooms))

    def switch(self, name, digs):
        number = int(name[1:], 16)
        if number in self.have:
            return True
        for room, obj, cell in self.spots(name):
            if not self.room(room):
                continue
            if number in self.have:
                return True
            if obj is not None:
                objs = self.bot.look()["objs"]
                if obj >= len(objs):
                    continue
                cell = objs[obj][1] >> 4, objs[obj][2] >> 4
            if cell is None:
                continue
            if digs:
                self.dig(room, *cell, number)
            else:
                self.bot.do("getflag", room, *cell, self.seconds, number, limit=self.seconds + 300)
            self.crashed()
            if number in self.bot.flags()[0]:
                self.save()
                return True
            self.back()
        return False

    def dig(self, room, x, y, number):
        """Luigi goes there under the ground and comes up at several places near it"""
        for pair in (-1, 3):
            self.bot.do("goto", room, x, y, self.seconds, -1, pair, limit=self.seconds + 300)
            state = self.bot.state()
            if (state["room"], state["x"] >> 4, state["y"] >> 4) != (room, x, y):
                return
        steps = [("-", 1)] + [(way, n) for way in ("DOWN", "UP", "LEFT", "RIGHT") for n in (4, 8, 12)]
        for way, frames in steps:
            for button in "AB":
                at = self.bot.do("snap")
                self.bot.keys(way, frames)
                self.bot.keys("-", 2)
                self.bot.keys(button, 4)
                if not self.bot.keys("-", 90)["crashed"]:
                    self.bot.settle(0, 6000)
                self.crashed()
                if number in self.bot.flags()[0]:
                    return
                self.bot.do("go", at)

    def goal(self, goal):
        if goal[0] == "R":
            return self.room(int(goal[1:], 16))
        return self.switch(goal.lstrip("d"), goal[0] == "d")


def visit(kept, args):
    for goal in args.goals:
        if not re.fullmatch("(R|d?F)[0-9a-f]+", goal):
            sys.exit(f"{goal}: no goal")
    trip = Visit(kept.open(args.place), args.name, args.seconds)
    start, got = time.time(), 0
    for goal in args.goals:
        found = trip.goal(goal)
        got += found
        say(f"{goal:6} {'yes' if found else 'no':3} frame {trip.bot.state()['frame']}  ({time.time() - start:.0f} s)")
    trip.bot.close()
    say(f"{got} of {len(args.goals)}: {trip.name}.mov")


# ==========================================================================
# border
# ==========================================================================

class BorderJump(Visit):
    def tap(self, key, wait=30):
        self.bot.keys(key, 4)
        return self.bot.keys("-", wait)

    def enter(self):
        self.bot.do("goto", 0x66, 24, 13, 15)
        self.bot.keys("RIGHT", 40)
        self.bot.keys("-", 400)
        self.tap("A", 60)

    def play(self, what):
        self.bot.keys("-", 330)
        self.bot.settle(0, 60000)
        self.crashed()
        self.save()
        say(f"{what}: frame {self.bot.state()['frame']}, room {self.bot.state()['room']:03x}")

    def win(self):
        for level in (3, 4):
            self.enter()
            self.tap("A", 4)
            self.play(f"level {level}")
        for level in range(1, 6):
            self.enter()
            for _ in range(level - 1):
                self.tap("DOWN", 10)
            self.tap("A", 90)
            if level == 5:  # the secret one asks again
                self.bot.keys("-", 120)
                self.tap("A", 60)
                self.tap("A", 4)
            self.play(f"level {level} from the menu")

    def lose(self):
        self.enter()
        for wait in (1100, 90, 60, 1100, 90, 60):  # lose, again, lose, again?
            self.tap("A", wait)
        self.tap("RIGHT", 10)  # no
        self.tap("A", 300)
        self.bot.settle(1, 20000)
        self.crashed()
        self.save()
        say(f"lost and left: frame {self.bot.state()['frame']}, room {self.bot.state()['room']:03x}")


def border(kept, args):
    game = BorderJump(Bot(kept.state(BORDER_JUMP)), "border_" + args.how, 15)
    game.win() if args.how == "win" else game.lose()
    game.bot.close()
    say(game.name + ".mov")


# ==========================================================================
# room, keep
# ==========================================================================

def show_room(kept, args):
    rom = scripts.Rom()
    with kept.open(args.place) as bot:
        state, look = bot.state(), bot.look()
        rows = [row.split() for row in bot.do("grid").split(";") if row.strip()]
        switches = bot.flags()[0]
        bot.do("pic", OUT + "/room.bmp")
    cells = [["--" if cell.startswith("ffffff") else f"{int(cell[4:6], 16):2x}" for cell in row] for row in rows]
    for i, (x, y, active) in enumerate((o[1] >> 4, o[2] >> 4, o[5]) for o in look["objs"]):
        if active and 0 <= y < len(cells) and 0 <= x < len(cells[y]):
            cells[y][x] = f"#{'0123456789abcdefghijklmnopqrstuv'[i]}"
    print(f"room {state['room']:03x}, the bros at cell {state['x'] >> 4},{state['y'] >> 4}, "
          f"height {state['z'] + state['h']}")
    print("floor heights, -- none, #n object n")
    print("     " + " ".join(f"{x % 100:2}" for x in range(len(cells[0]) if cells else 0)))
    for y, row in enumerate(cells):
        print(f"{y:3}: {' '.join(row)}")
    for left, top, right, bottom, way, to, *_ in look["exits"]:
        print(f"exit {left},{top}-{right},{bottom} direction {way} to {to:03x}")
    for left, top, right, bottom, trigger, script, *_ in look["zones"]:
        print(f"zone {left},{top}-{right},{bottom} trigger {trigger} script {script & 0xFFFFFFFF:x}: "
              f"{rom.describe(script & 0xFFFFFFFF)}")
    for i, o in enumerate(look["objs"]):
        script = o[15] & 0xFFFFFFFF
        text = f" script {script:x}: {rom.describe(script)}" if o[8] and script else ""
        print(f"object {i} type {o[0]} at {o[1]},{o[2]} height {o[3] + o[4]} active {o[5]} visible {o[6]} solid {o[7]} "
              f"trigger {o[8]} kind {o[14]:x}{text}")
    print("switches", " ".join(f"{f:x}" for f in sorted(switches) if f < 0x960))
    print(OUT + "/room.bmp")


def keep(kept, args):
    name = os.path.basename(args.file)[:-4]
    if name in kept.side:
        sys.exit(f"{name} is kept already")
    if not os.path.exists(args.file[:-4] + ".bin"):
        sys.exit("its state is missing")
    moves = read_moves(args.file)
    if any(move[1] in (ORDER_ORDINARY, ORDER_ATTACKS) for move in moves):
        sys.exit("only the bot can play it: it has orders that tests/replay does not know")
    with Bot(slashes(args.file[:-4] + ".bin")) as bot:
        end = end_of(bot.state())
    start = end[3] - sum(not move[1] for move in moves)
    if not os.path.exists(kept.state(start)):
        sys.exit(f"it begins at frame {start}, which has no state")
    with Bot(kept.state(start)) as bot:
        again = end_of(bot.play(slashes(args.file)))
    if again != end:
        sys.exit(f"played again it ends at {again}, not {end}")
    shutil.copy(args.file, f"{kept.folder}/side/{name}.mov")
    kept.side[name] = {"start": start, "frames": len(moves), "end": end, "use": True}
    with open(kept.list, "w") as f:
        json.dump(kept.side, f, indent=0)
    say(f"kept; now run tests/replay/run.py pc {name} --save")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--jobs", type=int, default=4, help="how many bots at once")
    what = parser.add_subparsers(dest="what", required=True, metavar="WHAT")
    what.add_parser("check").set_defaults(run=check)
    for name in ("random", "timing"):
        sub = what.add_parser(name)
        sub.add_argument("seconds", type=int)
        sub.add_argument("places", nargs="*", metavar="PLACE")
        sub.add_argument("--ordinary", type=int, nargs=3, metavar=("HP", "STATS", "BP"),
                         help="give the bros these first")
        sub.add_argument("--attacks", action="store_true", help="teach the bros all Bros. Attacks first")
        sub.set_defaults(run=search)
    sub = what.add_parser("visit")
    sub.add_argument("place")
    sub.add_argument("name")
    sub.add_argument("goals", nargs="+", metavar="GOAL")
    sub.add_argument("--seconds", type=int, default=60, help="for each search")
    sub.set_defaults(run=visit)
    sub = what.add_parser("border")
    sub.add_argument("how", choices=("win", "lose"))
    sub.set_defaults(run=border)
    sub = what.add_parser("room")
    sub.add_argument("place")
    sub.set_defaults(run=show_room)
    sub = what.add_parser("keep")
    sub.add_argument("file")
    sub.set_defaults(run=keep)
    args = parser.parse_args()
    build.build()
    args.run(Kept(), args)


if __name__ == "__main__":
    main()
