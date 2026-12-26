#!/usr/bin/env python3
"""Generate build/port/build.ninja for the PC version: python3 tools/port/configure.py && ninja -f build/port/build.ninja

SDL=path is the folder of SDL3's development files (with include/ and lib/).
"""
import glob
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
from symbols import binutil, load_programs  # noqa: E402
from tables import MARIO_BROS_PREFIX, renamed  # noqa: E402

OUT = "build/port"
INCLUDES = "-Iplatform/common/include -Iinclude -I. -nostdinc -Itools/agbcc/include"
CFLAGS = ("-std=gnu89 -O2 -g -gdwarf-4 -w -DPORT -mno-ms-bitfields -fno-strict-aliasing -fwrapv -fno-builtin -fno-delete-null-pointer-checks "
          "-fpermissive -Wno-packed-bitfield-compat")
LINK = "-Wl,--image-base=0x40000000,--disable-dynamicbase,--disable-high-entropy-va"
SKIP = ("src/libc/", "src/libgcc/")

RULES = """ninja_required_version = 1.8
builddir = {out}
python = {python}

rule cc
  command = gcc -MMD -MF $out.d {cflags} $flags {includes} -c $in -o $out
  depfile = $out.d
  deps = gcc
  description = cc $in

rule platform
  command = gcc -MMD -MF $out.d -std=gnu11 -O2 -g -Wall -fno-strict-aliasing -fwrapv $flags -c $in -o $out
  depfile = $out.d
  deps = gcc
  description = cc $in

rule layout
  command = $python tools/port/layout.py $in $out
  depfile = $out.d
  deps = gcc
  description = layout $in

rule tables
  command = $python tools/port/tables.py {out} {out}/objects.txt nm objdump 8 little
  description = tables
  restat = 1

rule as
  command = gcc -c $in -o $out

rule link
  command = g++ {link} @$out.rsp -o $out $libs
  rspfile = $out.rsp
  rspfile_content = $in
  description = link $out

"""


def main():
    os.chdir(ROOT)
    os.makedirs(OUT, exist_ok=True)
    game, mario_bros = load_programs()
    renames = " ".join(f"-D{n}={MARIO_BROS_PREFIX}{n}" for n in sorted(renamed(game, mario_bros)))

    lines, objects, rows = [RULES.format(out=OUT, python=sys.executable.replace("\\", "/"), cflags=CFLAGS,
                                         includes=INCLUDES, link=LINK)], [], []
    sources = [p.replace("\\", "/") for p in sorted(glob.glob("src/**/*.c", recursive=True))]
    for src in [s for s in sources if not s.startswith(SKIP)]:
        is_mb = src.startswith("src/mario_bros/")
        obj, gba = f"{OUT}/{src[:-2]}.o", f"{OUT}/gba/{src[4:-2]}.o"
        lines.append(f"build {obj}: cc {src}\n" + (f"  flags = {renames}\n" if is_mb else ""))
        lines.append(f"build {gba}: layout {src} | tools/port/layout.py\n")
        objects.append(obj)
        rows.append((mario_bros.name if is_mb else game.name, gba, obj))
    for src in [p.replace("\\", "/") for p in sorted(glob.glob("platform/common/**/*.c", recursive=True))]:
        is_mb = src.startswith("platform/common/mario_bros/")
        obj = f"{OUT}/{src[:-2]}.o"
        lines.append(f"build {obj}: cc {src}\n" + (f"  flags = {renames}\n" if is_mb else ""))
        objects.append(obj)
        rows.append((mario_bros.name if is_mb else game.name, "-", obj))
    with open(f"{OUT}/objects.txt", "w", newline="\n") as f:
        f.writelines(" ".join(r) + "\n" for r in rows)

    sdl = os.environ.get("SDL", "").replace("\\", "/")
    for src in [p.replace("\\", "/") for p in sorted(glob.glob("platform/pc/*.c"))]:
        obj = f"{OUT}/{src[:-2]}.o"
        lines.append(f"build {obj}: platform {src}\n  flags = -Iplatform/common/include -iquote include -I{sdl}/include\n")
        objects.append(obj)

    layouts = " ".join(r[1] for r in rows if r[1] != "-")
    config = "tools/port/tables.py tools/port/debuginfo.py config/symbols.txt config/mario_bros/symbols.txt"
    lines.append(f"build {OUT}/rom_tables.c {OUT}/rom_symbols.s: tables | {' '.join(r[2] for r in rows)} {layouts} {config}\n")
    lines.append(f"build {OUT}/rom_tables.o: platform {OUT}/rom_tables.c\n  flags = -Iplatform/common/include -Iinclude -w\n")
    lines.append(f"build {OUT}/rom_symbols.o: as {OUT}/rom_symbols.s\n")
    objects += [f"{OUT}/rom_tables.o", f"{OUT}/rom_symbols.o"]
    libs = f"-L{sdl}/lib -lSDL3" if sdl else ""
    lines.append(f"build {OUT}/mlss.exe: link {' '.join(objects)}\n  libs = {libs}\n")
    lines.append(f"build tables: phony {OUT}/rom_tables.o {OUT}/rom_symbols.o\ndefault {OUT}/mlss.exe\n")
    with open(f"{OUT}/build.ninja", "w", newline="\n") as f:
        f.write("\n".join(lines))


if __name__ == "__main__":
    main()
