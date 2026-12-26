#!/usr/bin/env python3
"""Play an input script in mGBA and save the picture and RAM at chosen frames.

    tools/emu/capture.py ROM INPUTS OUT [--mgba PATH] [--save FILE] [--script LUA]

INPUTS has a line per event: `FRAME keys A+RIGHT` (held until the next one; `-` for none) or `FRAME capture`.
OUT gets FRAME.png and FRAME.ram (EWRAM, then IWRAM). The ROM is copied, so its own save is never touched.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
KEYS = {k: 1 << i for i, k in enumerate("A B SELECT START RIGHT LEFT UP DOWN R L".split())}


def parse(path):
    keys, captures = {}, []
    with open(path) as f:
        for line in f:
            words = line.split("#")[0].split()
            if not words:
                continue
            frame = int(words[0])
            if words[1] == "capture":
                captures.append(frame)
            else:
                keys[frame] = 0 if words[2] == "-" else sum(KEYS[k] for k in words[2].split("+"))
    return keys, captures


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("inputs")
    ap.add_argument("out")
    ap.add_argument("--mgba", default=os.environ.get("MGBA", "mGBA.exe"))
    ap.add_argument("--save")
    ap.add_argument("--script", default=os.path.join(HERE, "capture.lua"))
    ap.add_argument("--timeout", type=int, default=120)
    args = ap.parse_args()

    keys, captures = parse(args.inputs)
    out = os.path.abspath(args.out).replace("\\", "/")
    os.makedirs(out, exist_ok=True)
    done = os.path.join(out, "done")
    if os.path.exists(done):
        os.remove(done)

    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as work:
        rom = os.path.join(work, "game.gba")
        shutil.copyfile(args.rom, rom)
        if args.save:
            shutil.copyfile(args.save, os.path.join(work, "game.sav"))
        job = os.path.join(work, "job.lua")
        with open(job, "w", newline="\n") as f:
            f.write("return {\n out = %r,\n last = %d,\n" % (out, max([*keys, *captures])))
            f.write(" keys = {" + ", ".join(f"[{k}] = {v}" for k, v in keys.items()) + "},\n")
            f.write(" captures = {" + ", ".join(f"[{c}] = true" for c in captures) + "},\n}\n")
        cmd = [args.mgba, "-C", "audioSync=0", "-C", "videoSync=0", "-C", "mute=1",
               "--script", os.path.abspath(args.script), rom]
        try:
            subprocess.run(cmd, env={**os.environ, "CAPTURE_JOB": job.replace("\\", "/")}, timeout=args.timeout)
        except subprocess.TimeoutExpired:
            sys.exit("mGBA did not finish in time")
    if not os.path.exists(done):
        sys.exit("mGBA stopped before the last frame")


if __name__ == "__main__":
    main()
