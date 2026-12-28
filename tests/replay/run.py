#!/usr/bin/env python3
"""Play recordings of the whole game on a port and compare its state with the PC version's, frame by frame.

    tests/replay/run.py pc|wii [NAME...] [--save]
    tests/replay/run.py wii [NAME...] --look [WIDTHxHEIGHT]

The recordings are private: RECORDINGS=path (default ../private/story) is a folder with story.mov, from power-on to the
end, and side/NAME.mov, which leave the story at the frame that side/list.json has. NAME: story or one of those;
default: all. pc --save makes the results of the PC version the expected ones (expected.json there). When a port
differs, the first frame with a difference is searched for.

--look compares pictures and sound instead: every 600 frames a picture and the sound of the 60 frames before it, on the
PC and the port. The first that differ go to build/tests/replay/look, the PC's on the left.

The programs are built from the working tree, without drawing and sound. The environment is that of
tools/port/configure.py (SDL, DEVKITPRO), with DOLPHIN=path of Dolphin.exe for wii. For another port, add a class to
PORTS.
"""
import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import card  # noqa: E402

OUT = "build/tests/replay"
MOVE = struct.Struct("<HBxiii")  # keys, or the number of an order and its arguments
ORDER_SPELL, ORDER_OLD, ORDER_REPORT, ORDER_LOOK, ORDER_SHOW, ORDER_END = 6, 100, 101, 102, 103, 110  # as in player.h
WRAPPED = "play_load play_frame room_update video_draw_line video_end_picture sound_render platform_save".split()
REPORT_EVERY = 10000
LOOK_EVERY = 600
PICTURES_MAX = 4  # of those that differ in a recording
SILENCE = 60  # seconds without a report
LOW_PRIORITY = getattr(subprocess, "IDLE_PRIORITY_CLASS", 0)

# The first moves of the story were recorded while the port did these three things otherwise. With today's code they
# would lead elsewhere, so the player can still do them the old way.
OLD_MOVES = 1500000
OLD_CODE = {
    "src/script/battle_values.c": [
        ("        actor->posX = PIXELS(x) + actor->baseX;\n", "        if (gReplaysOld)\n            return;\n{0}"),
        ("        actor->posX = PIXELS(x);\n", "        if (gReplaysOld)\n            return;\n{0}"),
    ],
    "src/battle/battle_hud.c": [
        ("    }\n\n    list_window_draw_sprites(list);",
         "        if (gReplaysOld)\n        {\n            list->row = row;\n            break;\n        }\n{0}"),
    ],
    "src/battle/result_screen.c": [
        ("        if (rowCount <= row)\n", "        if (gReplaysOld || rowCount <= row)\n"),
    ],
}


def run(command):
    result = subprocess.run(command, cwd=ROOT, shell=isinstance(command, str), capture_output=True, text=True,
                            errors="replace")
    if result.returncode:
        sys.exit(f"{str(command)[:300]}\n{result.stdout[-3000:]}{result.stderr[-3000:]}")
    return result.stdout


# ==========================================================================
# Recordings
# ==========================================================================

def read_moves(path):
    with open(path, "rb") as f:
        return list(MOVE.iter_unpack(f.read()))


def encode(moves, old, every=REPORT_EVERY, first=0, orders=()):
    """The recording as player.c reads it; the first `old` moves are played the old way"""
    out = bytearray()

    def order(number, *args):
        out.extend(struct.pack("<HHiii", 0xFFFF, number, *args, *[0] * (3 - len(args))))

    order(ORDER_REPORT, every, first)
    order(ORDER_OLD, 1)
    order(ORDER_SPELL, 1)
    for extra in orders:
        order(*extra)
    last, count = 0, 0
    for i, (keys, number, *args) in enumerate(moves):
        if number or keys != last or count == 0xFFFF or i == old:
            if count:
                out.extend(struct.pack("<HH", last, count))
            last, count = keys, 0
        if i == old:
            order(ORDER_OLD, 0)
        if number:
            order(number, *args)
        else:
            count += 1
    if count:
        out.extend(struct.pack("<HH", last, count))
    order(ORDER_END)
    return bytes(out)


class Recordings:
    def __init__(self, folder):
        self.folder = folder
        self.story = read_moves(os.path.join(folder, "story.mov"))
        with open(os.path.join(folder, "side", "list.json")) as f:
            self.side = {name: r["start"] for name, r in json.load(f).items() if r["use"]}
        frames = -1
        self.places = {}
        for i, move in enumerate(self.story):
            if not move[1]:
                frames += 1
                self.places[frames] = i

    def names(self):
        return ["story", *self.side]

    def moves(self, name):
        """-> the moves, how many of them are old"""
        if name == "story":
            return self.story, OLD_MOVES
        start = self.places[self.side[name]]
        side = read_moves(os.path.join(self.folder, "side", name + ".mov"))
        return self.story[:start] + side, min(start, OLD_MOVES)


# ==========================================================================
# Ports
# ==========================================================================

class Port:
    """build() makes the program; start() begins a run of the recording in its folder and returns the process; reports()
    gets what the program has written since the last call."""

    def commands(self, target):
        return run(f"ninja -f {self.dir}/build.ninja -t commands {target}").splitlines()

    def build(self):
        run([sys.executable, "tools/port/configure.py", self.name])
        run(["ninja", "-f", f"{self.dir}/build.ninja"])
        os.makedirs(os.path.join(ROOT, OUT, self.name), exist_ok=True)
        added = [self.compile("tests/replay/player.c", f"{self.dir}/platform/host/play.o"),
                 self.compile("tests/replay/state.c", f"{self.dir}/src/field/room.o")]
        swapped = {}
        for source, changes in OLD_CODE.items():
            with open(os.path.join(ROOT, source)) as f:
                text = f.read()
            for at, new in changes:
                if text.count(at) != 1:
                    sys.exit(f"{source}: OLD_CODE no longer fits: {at.strip()}")
                text = text.replace(at, new.replace("{0}", at))
            copy = f"{OUT}/{self.name}/{os.path.basename(source)}"
            with open(os.path.join(ROOT, copy), "w", newline="\n") as f:
                f.write(f"extern int gReplaysOld;\n#line 1 \"{source}\"\n{text}")
            obj = f"{self.dir}/{source[:-2]}.o"
            swapped[obj] = self.compile(copy, obj, os.path.dirname(source))
        with open(os.path.join(ROOT, self.dir, "build.ninja")) as f:
            objects = re.search(rf"^build {self.dir}/mlss\.\w+: link (.*)$", f.read(), re.M)[1].split()
        with open(os.path.join(ROOT, OUT, self.name, "objects.rsp"), "w") as f:
            f.write("\n".join([swapped.get(o, o) for o in objects] + added))
        link = next(c for c in self.commands(f"{self.dir}/{self.linked}") if f"{self.linked}.rsp" in c)
        link = link.replace(f"@{self.dir}/{self.linked}.rsp", f"@{OUT}/{self.name}/objects.rsp")
        wrap = " ".join(f"-Wl,--wrap={name}" for name in WRAPPED)
        run(link.replace(f"-o {self.dir}/{self.linked}", f"-o {OUT}/{self.name}/{self.linked} {wrap}"))

    def compile(self, source, like, include=None):
        """Compiles source with the command for the object `like`"""
        obj = f"{OUT}/{self.name}/{os.path.basename(source)[:-2]}.o"
        command = self.commands(like)[-1]
        old = re.search(r" -c (\S+) -o \S+$", command)
        flags = re.sub(r"-MMD -MF \S+", "", command[:old.start()])
        run(f"{flags} {f'-iquote {include}' if include else '-I.'} -c {source} -o {obj}")
        return obj


class Pc(Port):
    name, dir, linked, jobs = "pc", "build/port", "mlss.exe", 4

    def start(self, folder, recording):
        with open(os.path.join(folder, "recording.bin"), "wb") as f:
            f.write(recording)
        path = [os.path.join(ROOT, self.dir), os.path.join(os.environ.get("SDL", ""), "bin"), os.environ["PATH"]]
        log = open(os.path.join(folder, "log.txt"), "wb")
        return subprocess.Popen([os.path.join(ROOT, OUT, self.name, self.linked), "baserom.gba", "--play",
                                 os.path.join(folder, "recording.bin"), folder],
                                cwd=ROOT, env=dict(os.environ, PATH=os.pathsep.join(path)), stdout=log, stderr=log,
                                creationflags=LOW_PRIORITY)

    def log(self, folder):
        return os.path.join(folder, "log.txt")


class Wii(Port):
    name, dir, linked, jobs = "wii", "build/wii", "mlss.elf", 4
    settings = {
        "Dolphin": """[Analytics]\nPermissionAsked = True\nEnabled = False
[Interface]\nConfirmStop = False\nUsePanicHandlers = False
[AutoUpdate]\nUpdateTrack =\n[General]\nWiiSDCardPath = {0}/card.raw\nWiiSDCardEnableFolderSync = False
[Core]\nCPUCore = 1\nWiiSDCard = True\nWiiSDCardAllowWrites = True\nEmulationSpeed = 0\nGFXBackend = Null
[DSP]\nBackend = No Audio Output\n""",
        "Logger": """[Logs]\nOSREPORT = True\nOSREPORT_HLE = True\nMI = True\nPowerPC = True
[Options]\nVerbosity = 3\nWriteToFile = True\nWriteToConsole = False\nWriteToWindow = False\n""",
    }

    def build(self):
        super().build()
        dol = self.commands(f"{self.dir}/mlss.dol")[-1]
        run(dol.replace(f"{self.dir}/", f"{OUT}/{self.name}/"))

    def start(self, folder, recording):
        folder = folder.replace("\\", "/")
        os.makedirs(folder + "/Config")
        for name, text in self.settings.items():
            with open(f"{folder}/Config/{name}.ini", "w") as f:
                f.write(text.replace("{0}", folder))
        with open(os.path.join(ROOT, "baserom.gba"), "rb") as f:
            files = {"APPS/MLSS/MLSS.GBA": f.read(), "APPS/MLSS/PLAY.TXT": recording, "APPS/MLSS/OUT": None}
        card.make(folder + "/card.raw", files)
        return subprocess.Popen([os.environ.get("DOLPHIN", "Dolphin.exe"), "-b", "-u", folder, "-e",
                                 os.path.join(ROOT, OUT, self.name, "mlss.dol")], creationflags=LOW_PRIORITY)

    def log(self, folder):
        return os.path.join(folder, "Logs", "dolphin.log")


PORTS = {"pc": Pc, "wii": Wii}


# ==========================================================================
# Runs
# ==========================================================================

REPORT = re.compile(r"(AT|END) (\d+) (\w{8}) (.*)")
LOOK = re.compile(r"LOOK (\d+) (\w{8}) (\w{8})")
PART = re.compile(r"PART \d+ (\d+) (\d+) (\w+)")
TROUBLE = re.compile(r"crash|Invalid (?:read|write)|ISI exception|the recording has no end|is not the ROM|No ROM")


def remove(path):
    for _ in range(20):  # Windows may keep the file of a program for a moment after its end
        try:
            return os.path.exists(path) and os.remove(path)
        except PermissionError:
            time.sleep(.25)


def play(port, name, recording, expected=None, others=None):
    """-> ({frame: [checksum, description]}, what went wrong or None). Stops at the first difference from `expected`.
    others: a list for the lines that are neither."""
    folder = os.path.join(ROOT, OUT, port.name, "runs", name)
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    process = port.start(folder, recording)
    found, trouble, at, rest, heard, over = {}, None, 0, "", time.time(), False
    try:
        while not over:
            ended = process.poll() is not None
            if os.path.exists(port.log(folder)):
                with open(port.log(folder), "rb") as f:
                    f.seek(at)
                    data = f.read()
                at += len(data)
                *lines, rest = (rest + data.decode(errors="replace")).split("\n")
                for line in lines:
                    report = REPORT.search(line)
                    if report:
                        frame = int(report[2])
                        found[frame] = [report[3], report[4].strip()]
                        heard = time.time()
                        over = report[1] == "END"
                        if expected and expected.get(frame, found[frame])[0] != report[3]:
                            return found, f"different at frame {frame}"
                        if over:  # what comes after it, on the way out, is of no interest
                            break
                    elif others is not None and line.find("LOOK ") + line.find("PART ") >= -1:
                        others.append(line)
                        heard = time.time()
                    elif TROUBLE.search(line):
                        trouble = trouble or line.strip()[:300]
            if trouble and "Invalid" not in trouble:
                return found, trouble
            if over:
                break
            if ended:
                return found, trouble or f"ended early, exit code {process.returncode}"
            if time.time() - heard > SILENCE:
                return found, f"nothing for {SILENCE} seconds"
            time.sleep(.1)
        if expected and not over or expected and max(expected) != max(found):
            return found, f"ends at frame {max(found)}, not {max(expected)}"
        return found, trouble
    finally:
        if process.poll() is None:
            process.kill()
        process.wait()
        for big in ("card.raw", "recording.bin"):
            remove(os.path.join(folder, big))


def find_difference(ports, name, moves, old, frame):
    """Plays the stretch before `frame` on both with a report of every frame; -> a text about the first difference"""
    first = max(0, frame - REPORT_EVERY)
    recording = encode(cut(moves, frame), old, 1, first)
    with ThreadPoolExecutor(2) as pool:
        pc, other = pool.map(lambda port: play(port, name + "-search", recording)[0], ports)
    for n in sorted(pc):
        if n not in other:
            return f"  the last frame of {ports[1].name} is {max(other, default=0)}\n  pc   {pc[n][1]}"
        if pc[n][0] != other[n][0]:
            return f"  first at frame {n}\n  pc   {pc[n][1]}\n  {ports[1].name:4} {other[n][1]}"
    return "  not found again in a second run"


def write_pictures(path, pictures):
    """A bitmap of the pictures side by side; each: {(x, y): four digits for each pixel}"""
    rows = {}
    for number, picture in enumerate(pictures):
        for (x, y), digits in sorted(picture.items()):
            row = rows.setdefault(y, {}).setdefault(number, bytearray())
            for i in range(0, len(digits), 4):
                colour = int(digits[i:i + 4], 16)
                row += bytes((colour >> shift & 31) * 255 // 31 for shift in (10, 5, 0))
    lines = [b"".join(bytes(row[n]) for n in sorted(row)) for _, row in sorted(rows.items(), reverse=True)]
    if not lines:
        return
    width = len(lines[0]) // 3
    data = b"".join(line + bytes(-len(line) % 4) for line in lines)
    with open(path, "wb") as f:
        f.write(struct.pack("<2sIIIIiiHHIIiiII", b"BM", 54 + len(data), 0, 54, 40, width, len(lines), 1, 24, 0,
                            len(data), 0, 0, 0, 0) + data)


def look(ports, name, moves, old, size):
    """-> a text about the differences between the pictures and the sound of the two ports, and whether there are any"""
    def run_both(orders, tag, until):
        recording = encode(cut(moves, until) if until else moves, old, orders=orders)
        lines = [[], []]
        with ThreadPoolExecutor(2) as pool:
            ends = list(pool.map(lambda i: play(ports[i], name + tag, recording, None, lines[i]), (0, 1)))
        return lines, [trouble for _, trouble in ends if trouble]

    view = (ORDER_LOOK, LOOK_EVERY, *size)
    lines, trouble = run_both([view], "-look", None)
    seen = [{int(m[1]): (m[2], m[3]) for m in map(LOOK.search, part) if m} for part in lines]
    pictures = [n for n in seen[0] if n in seen[1] and seen[0][n][0] != seen[1][n][0]]
    sounds = [n for n in seen[0] if n in seen[1] and seen[0][n][1] != seen[1][n][1]]
    if not trouble and seen[0].keys() != seen[1].keys():
        trouble = ["they end at different frames"]
    folder = os.path.join(ROOT, OUT, "look")
    os.makedirs(folder, exist_ok=True)
    for n in pictures[:PICTURES_MAX]:
        lines, _ = run_both([view, (ORDER_SHOW, n)], f"-{n}", n + 1)
        write_pictures(os.path.join(folder, f"{name}-{n}.bmp"),
                       [{(int(m[1]), int(m[2])): m[3] for m in map(PART.search, part) if m} for part in lines])
    text = f"{name:14} {len(seen[0]):6} looks, {len(pictures)} pictures and {len(sounds)} sounds differ"
    for what, frames in (("pictures", pictures), ("sounds", sounds)):
        if frames:
            text += f"\n  {what}: {' '.join(map(str, frames[:20]))}"
    return "\n  ".join([text, *trouble]), bool(pictures or sounds or trouble)


def cut(moves, frames):
    for i, move in enumerate(moves):
        if not move[1]:
            frames -= 1
            if frames < 0:
                return moves[:i]
    return moves


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("port", choices=PORTS)
    parser.add_argument("names", nargs="*", metavar="NAME")
    parser.add_argument("--save", action="store_true", help="only pc: these are the expected results from now on")
    parser.add_argument("--look", nargs="?", const="240x160", metavar="WIDTHxHEIGHT")
    parser.add_argument("--jobs", type=int, help="how many at once")
    args = parser.parse_args()
    if args.save and args.port != "pc":
        parser.error("--save is for pc")
    if args.look and args.port == "pc":
        parser.error("--look compares another port with pc")

    folder = os.environ.get("RECORDINGS", os.path.join(ROOT, "..", "private", "story"))
    recordings = Recordings(folder)
    names = args.names or recordings.names()
    for name in names:
        if name not in recordings.names():
            parser.error(f"{name}: no such recording")
    saved = os.path.join(folder, "expected.json")
    expected = {}
    if os.path.exists(saved):
        with open(saved) as f:
            expected = {name: {int(k): v for k, v in frames.items()} for name, frames in json.load(f).items()}

    port, pc = PORTS[args.port](), PORTS["pc"]()
    port.build()
    if args.look:
        pc.build()
        size = [int(n) for n in args.look.split("x")]
        with ThreadPoolExecutor(args.jobs or port.jobs) as pool:
            results = pool.map(lambda name: look((pc, port), name, *recordings.moves(name), size), names)
            differs = 0
            for text, bad in results:
                print(text, flush=True)
                differs += bad
        sys.exit(f"{differs} of {len(names)} differ" if differs else None)
    lock, failed, start = threading.Lock(), [], time.time()

    def one(name):
        moves, old = recordings.moves(name)
        want = None if args.save else expected.get(name)
        found, trouble = play(port, name, encode(moves, old), want)
        if not trouble and not want and not args.save:
            trouble = "there is nothing to compare with: run pc --save"
        with lock:
            print(f"{name:14} {max(found, default=0):8} frames {found[max(found)][0] if found else '-':8} "
                  f"{trouble or 'ok'}  ({time.time() - start:.0f} s)", flush=True)
            if trouble:
                failed.append((name, moves, old, max(found, default=0) if "different" in trouble else None))
            elif args.save:
                expected[name] = found

    with ThreadPoolExecutor(args.jobs or port.jobs) as pool:
        list(pool.map(one, names))
    if args.save and not failed:
        with open(saved, "w") as f:
            json.dump(expected, f, indent=0)
    different = [f for f in failed if f[3]]
    if different and args.port != "pc":
        pc.build()
        name, moves, old, frame = different[0]
        print(f"{name}:\n{find_difference((pc, port), name, moves, old, frame)}")
    if failed:
        sys.exit(f"{len(failed)} of {len(names)} failed")
    print(f"all {len(names)} {'saved' if args.save else 'the same'}")


if __name__ == "__main__":
    main()
