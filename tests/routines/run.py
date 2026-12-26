#!/usr/bin/env python3
"""Compare the C versions of the RAM routines with the original assembly, which runs in mGBA (MGBA=path)."""
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from symbols import binutil  # noqa: E402

OUT = "build/tests/routines"
ASM = ["system/mem_routines", "math/math_routines", "script/script_bits", "gfx/palette_blend", "gfx/tile_draw", "gfx/tile_shapes",
       "text/glyph_routines",
       "minigame/tile_canvas_routines", "minigame/dialog_frame", "minigame/rope_physics", "system/decompress",
       "libgcc/_call_via_rX", "libgcc/_umodsi3", "libgcc/_dvmd_tls",
       "agb/libagbsyscall"]
COMMON = ["bios", "canvas_routines", "decompress", "glyph_routines", "hardware", "rope_routines", "routines", "tile_routines"]
CASES = ["cases", "cases_draw", "cases_bios"]
LINK = """SECTIONS {
    . = 0x08000000; .text : { %s/start.o(.text) *(EXCLUDE_FILE(*tile_canvas_routines.o) .text .rodata) . = ALIGN(4); }
    . = 0x02000000; .bss (NOLOAD) : { *(results) *(.data .bss COMMON) }
    .ram 0x03000000 : AT(LOADADDR(.text) + SIZEOF(.text)) { ram_start = .; *(.text); ram_end = .; }
    ram_source = LOADADDR(.ram);
}""" % OUT
FRAMES = 3600


def run(*cmd):
    subprocess.run(cmd, cwd=ROOT, check=True)


def main():
    os.makedirs(os.path.join(ROOT, OUT), exist_ok=True)
    run("gcc", "-std=gnu99", "-O2", "-Wall", "-Wno-unknown-pragmas", "-fno-strict-aliasing", "-fwrapv", "-DPORT",
        "-Iinclude", "-Iplatform/common/include", *(f"tests/routines/{c}.c" for c in CASES), "tests/routines/host.c",
        *(f"platform/common/{c}.c" for c in COMMON), "-o", OUT + "/host.exe")
    run(os.path.join(ROOT, OUT, "host.exe"), OUT + "/host.bin")

    cases = [f"{OUT}/{c}.o" for c in CASES]
    for obj, name in zip(cases, CASES):
        run(sys.executable, "tools/agbcc.py", "-o", obj, f"tests/routines/{name}.c")
    objs = [OUT + "/start.o"]
    run(binutil("as"), "-mcpu=arm7tdmi", "-o", objs[0], "tests/routines/start.s")
    for name in ASM:
        objs.append(f"{OUT}/{os.path.basename(name)}.o")
        run(binutil("as"), "-mcpu=arm7tdmi", "-I", ".", "-o", objs[-1], f"src/{name}.s")
    with open(os.path.join(ROOT, OUT, "gba.ld"), "w") as f:
        f.write(LINK)
    run(binutil("ld"), "--no-warn-rwx-segments", "-T", OUT + "/gba.ld", "-o", OUT + "/gba.elf", *objs, *cases)
    run(binutil("objcopy"), "-O", "binary", "-j", ".text", "-j", ".ram", OUT + "/gba.elf", OUT + "/test.gba")
    with open(os.path.join(ROOT, OUT, "inputs.txt"), "w") as f:
        f.write(f"{FRAMES} capture\n")
    run(sys.executable, "tools/emu/capture.py", OUT + "/test.gba", OUT + "/inputs.txt", OUT)

    with open(os.path.join(ROOT, OUT, "host.bin"), "rb") as f:
        host = f.read()
    with open(os.path.join(ROOT, OUT, f"{FRAMES:06d}.ram"), "rb") as f:
        gba = f.read(len(host))
    count = len(host) // 4
    host, gba = (struct.unpack(f"<{count}I", b) for b in (host, gba))
    if gba[0] != count:
        sys.exit(f"the GBA side has {gba[0]} results, not {count}")
    wrong = [i for i in range(count) if host[i] != gba[i]]
    for i in wrong[:10]:
        print(f"result {i}: original {gba[i]:08X}, C {host[i]:08X}")
    if wrong:
        sys.exit(f"{len(wrong)} of {count} results differ")
    print(f"all {count} results agree")


if __name__ == "__main__":
    main()
