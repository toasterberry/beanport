"""Builds build/tests/bot/bot.exe: the PC version with bot.c around it. Its code notes every block that runs."""
import os
import re
import subprocess
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [os.path.join(ROOT, "tests", "replay"), HERE]  # "run" is the one there
import scripts  # noqa: E402
from run import OLD_CODE, run  # noqa: E402

PC = "build/port"
OUT = "build/tests/bot"
EXE = OUT + "/bot.exe"
HEAPS_AT = 0x70000000  # as in bot.c
WRAPPED = ("play_load play_frame system_run room_update border_jump_step video_draw_line video_end_picture "
           "sound_render platform_save").split()
GAME_FILES = ["tests/replay/state.c", "tests/bot/hooks.c", "tests/bot/game.c"]
BOT_FILES = ["tests/bot/bot.c", "tests/bot/search.c", "tests/bot/random.c"]
# whose variables a snapshot holds
SNAPSHOT = (PC + "/rom_tables.o", PC + "/platform/common/", OUT + "/src/", OUT + "/state.o", OUT + "/hooks.o")
# pictures and what is only worked out for them
LEFT_OUT = {"sArena", "sPixels", "sPicture", "sHeld", "between", "file", "sSoft", "sScene", "sBarRows", "sBuckets",
            "sKeptRoom", "sCovered"}
# At fixed places the heaps can be watched for changes.
CHANGES = {
    **OLD_CODE,
    "src/system/heap.c": [
        ("static struct HeapBlock sHeaps[2][EWRAM_HEAP_SIZE / sizeof(struct HeapBlock) + 1] ALIGNED(32);",
         "typedef struct HeapBlock Heaps[2][EWRAM_HEAP_SIZE / sizeof(struct HeapBlock) + 1];\n"
         f"#define sHeaps (*(Heaps *){HEAPS_AT:#x}ull)"),
    ],
    "src/gfx/sprite_draw.c": [
        ("static u8 sSpriteHeap[SPRITE_HEAP_SIZE] ALIGNED(32);",
         f"typedef u8 SpriteHeap[SPRITE_HEAP_SIZE];\n#define sSpriteHeap (*(SpriteHeap *){HEAPS_AT + 0x300000:#x}ull)"),
    ],
}


def write_if_new(path, text):
    path = os.path.join(ROOT, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if os.path.exists(path):
        with open(path) as f:
            if f.read() == text:
                return
    with open(path, "w", newline="\n") as f:
        f.write(text)


def changed_copy(source):
    with open(os.path.join(ROOT, source)) as f:
        text = f.read()
    for old, new in CHANGES[source]:
        if text.count(old) != 1:
            sys.exit(f"{source}: this no longer fits: {old.strip()}")
        text = text.replace(old, new.replace("{0}", old))
    path = f"{OUT}/changed/{os.path.basename(source)}"
    write_if_new(path, f"extern int gReplaysOld;\n#line 1 \"{source}\"\n{text}")
    return path


def write_ninja():
    """The bot's own steps, with the rules of the PC version's build file"""
    with open(os.path.join(ROOT, PC, "build.ninja")) as f:
        text = f.read()
    objects = re.search(rf"^build {PC}/mlss\.exe: link (.*)$", text, re.M)[1].split()
    host_flags = re.search(rf"^build {PC}/platform/host/play\.o: .*\n  flags = (.*)$", text, re.M)[1]
    libs = re.search(rf"^build {PC}/mlss\.exe: .*\n  libs = (.*)$", text, re.M)[1]
    wraps = " ".join(f"-Wl,--wrap={name}" for name in WRAPPED)
    lines, linked = [], []
    for obj in objects:
        rule = re.search(rf"^build {re.escape(obj)}: cc (src/\S+)\n(?:  flags = (.*)\n)?", text, re.M)
        if not rule:
            linked.append(obj)
            continue
        source, flags = rule[1], rule[2] or ""
        new = OUT + obj[len(PC):]
        if source in CHANGES:
            flags += f" -iquote {os.path.dirname(source)}"
            source = changed_copy(source)
        lines.append(f"build {new}: cc {source}\n  flags = {flags} -fsanitize-coverage=trace-pc\n")
        linked.append(new)
    for source in GAME_FILES + BOT_FILES:
        rule, flags = ("cc", "") if source in GAME_FILES else ("platform", f"{host_flags} -I. -Wno-unused-result")
        obj = f"{OUT}/{os.path.basename(source)[:-2]}.o"
        lines.append(f"build {obj}: {rule} {source}\n  flags = {flags}\n")
        linked.append(obj)
    lines.append(f"build {EXE}: link {' '.join(linked)}\n  libs = {libs} -Wl,-Map={OUT}/bot.map {wraps}\n")
    rules = text[:text.index("\nbuild ")].replace(f"builddir = {PC}", f"builddir = {OUT}")
    write_if_new(f"{OUT}/build.ninja", rules + "\n" + "\n".join(lines))


def write_regions():
    """The build's number, where its code is, and the variables that a snapshot holds"""
    symbols = [s.split() for s in run(["nm", "-n", EXE]).splitlines()]
    symbols = [(int(s[0], 16), s[1], s[2].split(".")[0]) for s in symbols if len(s) == 3]
    code = [address for address, kind, _ in symbols if kind in "tT"]
    data = [(address, name) for address, kind, name in symbols if kind in "bBdD"]
    left_out = [(address, after[0]) for (address, name), after in zip(data, data[1:]) if name in LEFT_OUT]
    with open(os.path.join(ROOT, OUT, "bot.map")) as f:
        text = f.read().replace("\\", "/")
    regions = []
    for match in re.finditer(r"^ \.(?:data|bss)\S*\s+0x(\w+)\s+0x(\w+) (\S+)", text, re.M):
        start, size, obj = int(match[1], 16), int(match[2], 16), match[3]
        if size == 0 or start < 0x40000000 or not obj.startswith(SNAPSHOT):
            continue
        parts = [(start, start + size)]
        for a, b in left_out:
            parts = [q for p in parts for q in ((p[0], min(p[1], a)), (max(p[0], b), p[1])) if q[0] < q[1]]
        regions += parts
    joined = []
    for a, b in sorted(regions):
        if joined and a - joined[-1][1] < 64:
            joined[-1][1] = max(b, joined[-1][1])
        else:
            joined.append([a, b])
    with open(os.path.join(ROOT, EXE), "rb") as f:
        number = zlib.crc32(f.read())
    lines = [f"{number:x} {code[0]:x} {code[-1] + 0x1000:x}\n"] + [f"{a:x} {b:x}\n" for a, b in joined]
    write_if_new(f"{OUT}/regions.txt", "".join(lines))


def build():
    run([sys.executable, "tools/port/configure.py", "pc"])
    run(["ninja", "-f", PC + "/build.ninja"])
    write_ninja()
    run(["ninja", "-f", OUT + "/build.ninja", EXE])
    write_regions()
    scripts.write_lists(os.path.join(ROOT, OUT))


if __name__ == "__main__":
    build()
    print(EXE)
