#!/usr/bin/env python3
"""run.py INPUTS [SAVE]: plays the inputs (as for tools/emu/capture.py) in mGBA (MGBA=path) and compares every call of the
original sound mixer with the C version."""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = "build/tests/mixer"
NAMES = ["gToneTable", "gPitchTable", "gPitchSelectTable"]


def main():
    inputs = os.path.abspath(sys.argv[1])
    os.chdir(ROOT)
    os.makedirs(OUT, exist_ok=True)
    sys.path.insert(0, "tools")
    from symbols import binutil

    with open("config/symbols.txt") as f:
        address = {m[2]: int(m[1], 16) for m in re.finditer(r"^([0-9A-F]{8}) (\w+)", f.read(), re.M)}
    elf = subprocess.run([binutil("nm"), "build/mlss.elf"], capture_output=True, text=True, check=True).stdout
    start = re.search(r"(\w+) T sound_voices_mix", elf)[1]

    log = os.path.abspath(f"{OUT}/{os.path.basename(inputs)}.log")
    host = log + ".exe"
    env = dict(os.environ, CAPTURE_LUA=os.path.abspath("tools/emu/capture.lua"), MIXER_LOG=log, MIXER_START="0x" + start,
               MIXER_VOICES=hex(address["gSndVoiceSlots"]))
    subprocess.run([sys.executable, "tools/emu/capture.py", "baserom.gba", inputs, log + ".out", "--script",
                    "tests/mixer/record.lua", *(["--save", sys.argv[2]] if len(sys.argv) > 2 else [])], env=env, check=True)
    subprocess.run(["gcc", "-std=gnu99", "-O2", "-fno-strict-aliasing", "-fwrapv", "-DPORT", "-Iinclude", "-Iplatform/common/include",
                    "tests/mixer/host.c", "-o", host, "-Wl,--image-base=0x40000000,--disable-dynamicbase,--disable-high-entropy-va",
                    *(f"-Wl,--defsym,{n}={address[n]:#x}" for n in NAMES)], check=True)
    sys.exit(subprocess.run([host, "baserom.gba", log]).returncode)


if __name__ == "__main__":
    main()
