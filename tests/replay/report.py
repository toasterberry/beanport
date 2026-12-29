#!/usr/bin/env python3
"""Play a session of the PC version again, from the file it left in its folder "reports".

    tests/replay/report.py REPORT [--exe EXE] [--from FRAME] [--every FRAMES]

Without drawing to the screen and as fast as it can, up to where the session ended or crashed. Then it says whether the
crash or hang came again, and in which functions. --from saves pictures from that frame on, to build/report with the
save file and the sound; without it there is one of each moment that the player marked with F9. EXE: default build/port/mlss.exe; with its symbols, so not the one that is played.
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "build", "report")
AFTER = 120  # frames after the last one of the session
SILENCE = 30  # seconds for the time that isn't due to the length of the session
FRAMES_PER_SECOND = 100  # at least


def build(exe):
    """The checksum of the program's code, as in a report"""
    with open(exe, "rb") as f:
        data = f.read()
    header = struct.unpack_from("<I", data, 0x3C)[0]
    code_size, first_section = struct.unpack_from("<I", data, header + 28)[0], header + 24 + struct.unpack_from("<H", data, header + 20)[0]
    start = struct.unpack_from("<I", data, first_section + 20)[0]
    return f"{zlib.crc32(data[start:start + code_size]):08x}"


def functions(exe, text):
    """The functions of the addresses in a report's lines"""
    places = re.findall(r"(?:at| )\s?([0-9a-f]{8})\b", text)
    if not places:
        return
    lines = subprocess.run(["addr2line", "-f", "-s", "-e", exe] + places, capture_output=True, text=True).stdout.split("\n")
    for place, name, line in zip(places, lines[::2], lines[1::2]):
        if name != "??":
            print(f"    {place} {name} {line}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("report")
    parser.add_argument("--exe", default=os.path.join(ROOT, "build", "port", "mlss.exe"))
    parser.add_argument("--from", type=int, dest="first")
    parser.add_argument("--every", type=int, default=60)
    args = parser.parse_args()

    with open(args.report, encoding="utf-8") as f:
        lines = [line.strip() for line in f]
    with open(os.path.join(ROOT, "platform", "host", "settings.c")) as f:
        known = f.read()
    settings, save, events, ends, marks = [], "", [], [], []
    for line in lines:
        if line.startswith("#"):
            ends.append(line[2:])
        elif re.match(r"\d+ (keys|view) ", line):
            events.append(line)
        elif re.fullmatch(r"\d+ mark", line):
            marks.append(int(line.split()[0]))
        elif line.startswith("save = "):
            save += line[7:]
        elif " = " in line and not line.startswith("build = "):
            name, value = line.split("#")[0].replace(" ", "").split("=")
            if re.search(rf'"{name}", .*"{value}"', known):  # or it is from an older version
                settings.append(f"{name}={value}")
    if not events:
        sys.exit("The session ended before its first frame.")

    last = max([int(events[-1].split()[0])] + [int(n) for n in re.findall(r"frame (\d+)", "\n".join(ends))])
    pictures = range(args.first, last + 1, args.every) if args.first else marks + [last]
    events += [f"{frame} capture" for frame in pictures] + [f"{last + AFTER} keys -"]

    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    with open(os.path.join(OUT, "keys.txt"), "w") as f:
        f.write("\n".join(events) + "\n")
    with open(os.path.join(OUT, "start.sav"), "wb") as f:
        f.write(bytes.fromhex(save))

    print(f"The session: {last} frames, {last // 3584} minutes; " + (ends[0] if ends else "no end, closed from outside"))
    if marks:
        print("Marked: frames", *marks)
    if f"build = {build(args.exe)}" in lines:
        for text in ends:
            functions(args.exe, text)
    else:
        print("It is from another build, so its addresses don't fit.")
    command = [args.exe, os.path.join(ROOT, "baserom.gba"), "--save", os.path.join(OUT, "start.sav")]
    for setting in settings:
        command += ["--set", setting]
    command += ["--play", os.path.join(OUT, "keys.txt"), OUT]
    try:
        run = subprocess.run(command, capture_output=True, text=True, timeout=SILENCE + last / FRAMES_PER_SECOND)
    except subprocess.TimeoutExpired:
        sys.exit("Played again: it hangs, or is very slow.")
    if run.returncode == 0:
        print("Played again: it goes on to the end.")
        return
    print(f"Played again: {run.stderr.strip()}")
    functions(args.exe, run.stderr)
    sys.exit(1)


if __name__ == "__main__":
    main()
