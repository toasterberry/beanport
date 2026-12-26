#!/usr/bin/env python3
"""Compile a C file with agbcc for its debug info, which says how the GBA lays out its types: layout.py IN.c OUT.o"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.dirname(HERE)]
from agbcc import AGBCC  # noqa: E402
from symbols import binutil  # noqa: E402


def main():
    src, out = sys.argv[1:]
    os.makedirs(os.path.dirname(out), exist_ok=True)
    base = out[:-2]
    subprocess.run(["cpp", "-nostdinc", "-undef", "-std=gnu89", "-Iinclude", "-Itools/agbcc/include", "-iquote", "include",
                    "-MMD", "-MF", out + ".d", "-MT", out, src, "-o", base + ".i"], check=True)
    subprocess.run([AGBCC, "-mthumb-interwork", "-O2", "-g", base + ".i", "-o", base + ".s"], check=True,
                   stderr=subprocess.DEVNULL)
    with open(base + ".s", "a") as f:
        f.write("\t.section .debug_abbrev\n\t.byte 0\n")  # agbcc forgets the end of the list
    subprocess.run([binutil("as"), "-mcpu=arm7tdmi", "-I", ".", "-o", out, base + ".s"], check=True)
    os.remove(base + ".i")
    os.remove(base + ".s")


if __name__ == "__main__":
    main()
