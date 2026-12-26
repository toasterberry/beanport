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
       "libgcc/_call_via_rX"]
LINK = """SECTIONS {
    . = 0x08000000; .text : { %s/start.o(.text) *(.text .rodata) }
    . = 0x02000000; .bss (NOLOAD) : { *(results) *(.data .bss COMMON) }
}""" % OUT
FRAMES = 1500


def run(*cmd):
    subprocess.run(cmd, cwd=ROOT, check=True)


def main():
    os.makedirs(os.path.join(ROOT, OUT), exist_ok=True)
    run("gcc", "-std=gnu99", "-O2", "-Wall", "-Wno-unknown-pragmas", "-fno-strict-aliasing", "-DPORT", "-Iinclude",
        "-Iplatform/common/include", "tests/routines/cases.c", "tests/routines/host.c", "platform/common/routines.c",
        "platform/common/tile_routines.c", "-o", OUT + "/host.exe")
    run(os.path.join(ROOT, OUT, "host.exe"), OUT + "/host.bin")

    run(sys.executable, "tools/agbcc.py", "-o", OUT + "/cases.o", "tests/routines/cases.c")
    objs = [OUT + "/start.o"]
    run(binutil("as"), "-mcpu=arm7tdmi", "-o", objs[0], "tests/routines/start.s")
    for name in ASM:
        objs.append(f"{OUT}/{os.path.basename(name)}.o")
        run(binutil("as"), "-mcpu=arm7tdmi", "-I", ".", "-o", objs[-1], f"src/{name}.s")
    with open(os.path.join(ROOT, OUT, "gba.ld"), "w") as f:
        f.write(LINK)
    run(binutil("ld"), "--no-warn-rwx-segments", "-T", OUT + "/gba.ld", "-o", OUT + "/gba.elf", *objs, OUT + "/cases.o")
    run(binutil("objcopy"), "-O", "binary", "-j", ".text", OUT + "/gba.elf", OUT + "/test.gba")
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
