"""The bot's program from Python, and what its searches ran of the game's code"""
import bisect
import json
import os
import re
import subprocess
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(ROOT, "build", "tests", "bot").replace("\\", "/")
EXE = OUT + "/bot.exe"
CODE_AT, COVERAGE = 0x40000000, 0x1000000  # as in random.c
LOW_PRIORITY = getattr(subprocess, "IDLE_PRIORITY_CLASS", 0)


class Bot:
    """One running game. The commands are in bot.c, search.c and random.c."""

    def __init__(self, state=None):
        path = [os.path.join(os.environ.get("SDL", ""), "bin"), os.environ["PATH"]]
        self.log = open(OUT + "/bot.log", "ab")
        self.process = subprocess.Popen([EXE, "baserom.gba", "--play", "-", OUT], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, stderr=self.log, text=True, cwd=ROOT,
                                        creationflags=LOW_PRIORITY,
                                        env=dict(os.environ, BOT_DIR=OUT, PATH=os.pathsep.join(path)))
        while self.answer("start", 60) != "ready":
            pass
        if state and self.do("load", state) == "-1":
            raise RuntimeError(f"{state} is no state of this build")

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def close(self):
        self.process.kill()
        self.process.wait()
        self.process.stdin.close()
        self.process.stdout.close()
        self.log.close()

    def answer(self, what, limit):
        late = []
        timer = threading.Timer(limit, lambda: (late.append(True), self.process.kill()))
        timer.daemon = True
        timer.start()
        line = self.process.stdout.readline()
        timer.cancel()
        if not line:
            raise RuntimeError(f"no answer in {limit} s: {what}" if late else f"the bot ended: {what}")
        return line.strip()

    def do(self, *command, limit=300):
        """One command -> its answer. The bot ends frozen frames itself; the limit is for everything else."""
        text = " ".join(map(str, command))
        self.process.stdin.write(text + "\n")
        self.process.stdin.flush()
        return self.answer(text, limit)

    def state(self):
        return json.loads(self.do("state"))

    def keys(self, keys, frames=1):
        """keys: names joined by +, or - for none"""
        return json.loads(self.do("keys", keys, frames))

    def look(self):
        return json.loads(self.do("look"))

    def play(self, path, old=0):
        return json.loads(self.do("play", path, old, limit=7200))

    def settle(self, answer=0, frames=30000):
        self.do("settle", answer, frames)
        return self.state()

    def flags(self):
        """-> {switches that are on}, variables"""
        flags, variables = self.do("flags").split()
        words = [int(flags[i:i + 8], 16) for i in range(0, len(flags), 8)]
        on = {i * 32 + bit for i, word in enumerate(words) for bit in range(32) if word >> bit & 1}
        return on, bytes.fromhex(variables)


# ==========================================================================
# The code that ran
# ==========================================================================

def output_of(*command):
    return subprocess.run(command, capture_output=True, text=True, check=True).stdout.splitlines()


class Code:
    def __init__(self):
        symbols = [s.split() for s in output_of("nm", EXE)]
        symbols = sorted((int(s[0], 16), s[2]) for s in symbols if len(s) == 3 and s[1] in "tT")
        self.starts, self.names = [a for a, _ in symbols], [re.split(r"\.(?=\D)", n)[0] for _, n in symbols]
        with open(OUT + "/bot.map") as f:
            text = f.read().replace("\\", "/")
        pieces = [(int(a, 16), int(size, 16), source) for a, size, source in
                  re.findall(r"^ \.text\S*\s+0x(\w+)\s+0x(\w+) build/tests/bot/(src/\S+)\.o", text, re.M)]
        self.sources = {}
        for start, size, source in pieces:
            for i in range(bisect.bisect_left(self.starts, start), bisect.bisect_left(self.starts, start + size)):
                if not self.names[i].startswith("."):
                    self.sources[self.names[i]] = source + ".c"

    def name(self, address):
        return self.names[bisect.bisect_right(self.starts, address) - 1]

    def functions(self, path):
        """-> {function of the game: how many of its blocks ran}"""
        with open(path, "rb") as f:
            data = f.read()
        found = {}
        for match in re.finditer(rb"[^\0]", data):
            if data[match.start()] & 1:
                name = self.name(CODE_AT + match.start() - 1)
                if name in self.sources:
                    found[name] = found.get(name, 0) + 1
        return found


def merge(paths, to):
    ran = 0
    for path in paths:
        with open(path, "rb") as f:
            ran |= int.from_bytes(f.read(), "little")
    with open(to, "wb") as f:
        f.write(ran.to_bytes(COVERAGE, "little"))


def describe_crash(text):
    """The functions and lines on the stack of a crash, the last one first"""
    addresses = re.findall(r"\b40[0-9a-f]{6}\b", text.split(" frame ")[0])[:5]
    if not addresses:
        return text.strip()[:200]
    lines = output_of("addr2line", "-f", "-s", "-e", EXE, *addresses)
    calls = [f"{name} {line.split(' ')[0]}" for name, line in zip(lines[::2], lines[1::2])]
    return ("freeze in " if "freeze" in text else "crash in ") + " < ".join(calls)
