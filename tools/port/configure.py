#!/usr/bin/env python3
"""Generate the build of a port: python3 tools/port/configure.py [pc|wii]

pc:  build/port/build.ninja; SDL=path is the folder of SDL3's development files (with include/ and lib/).
wii: build/wii/build.ninja; DEVKITPRO=path is devkitPro's folder.
"""
import glob
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
from symbols import binutil, load_programs  # noqa: E402
from tables import MARIO_BROS_PREFIX, renamed  # noqa: E402

INCLUDES = "-Iplatform/common/include -Iinclude -I. -nostdinc -Itools/agbcc/include"
CFLAGS = ("-std=gnu89 -O2 -g -gdwarf-4 -w -DPORT -fno-strict-aliasing -fwrapv -fno-builtin -fno-delete-null-pointer-checks "
          "-fno-aggressive-loop-optimizations " # some loops run over a 2D array as if it had one row
          "-fpermissive -Wno-packed-bitfield-compat")
SKIP = ("src/libc/", "src/libgcc/")

RULES = """ninja_required_version = 1.8
builddir = {out}
python = {python}

rule cc
  command = {cc} -MMD -MF $out.d {cflags} $flags {includes} -c $in -o $out
  depfile = $out.d
  deps = gcc
  description = cc $in

rule platform
  command = {cc} -MMD -MF $out.d {machine} -std=gnu11 -O2 -g -Wall -fno-strict-aliasing -fwrapv $flags -c $in -o $out
  depfile = $out.d
  deps = gcc
  description = cc $in

rule layout
  command = $python tools/port/layout.py $in $out
  depfile = $out.d
  deps = gcc
  description = layout $in

rule tables
  command = $python tools/port/tables.py {out} {out}/objects.txt {nm} {objdump} {tables}
  description = tables
  restat = 1

rule as
  command = {cc} -c $in -o $out

rule resource
  command = windres $in $out

rule link
  command = {link} @$out.rsp -o $out $libs
  rspfile = $out.rsp
  rspfile_content = $in
  description = link $out

rule dol
  command = {dol} $in $out
  description = $out

"""


def target(name):
    """The folder of the build, the settings of the rules, and the flags, libraries and name of the program"""
    if name == "wii":
        root = os.environ.get("DEVKITPRO", "/opt/devkitpro").replace("\\", "/")
        prefix = f"{root}/devkitPPC/bin/powerpc-eabi-"
        machine = "-DGEKKO -mrvl -mcpu=750 -meabi -mhard-float"
        return "build/wii", {
            "cc": prefix + "gcc", "nm": prefix + "nm", "objdump": prefix + "objdump", "tables": "4 big", "machine": machine,
            "cflags": f"{machine} -DBIG_ENDIAN_PORT -G0 {CFLAGS}", "link": f"{prefix}gcc {machine} -g", "dol": f"{root}/tools/bin/elf2dol",
        }, f"-I{root}/libogc/include", f"-L{root}/libogc/lib/wii -lfat -lwiiuse -lbte -logc -lm", "mlss.elf"
    sdl = os.environ.get("SDL", "").replace("\\", "/")
    return "build/port", {
        "cc": "gcc", "nm": "nm", "objdump": "objdump", "tables": "8 little", "machine": "", "cflags": f"{CFLAGS} -mno-ms-bitfields",
        "link": "g++ -static -mwindows -Wl,--image-base=0x40000000,--disable-dynamicbase,--disable-high-entropy-va", "dol": "",
    }, f"-I{sdl}/include", f"-L{sdl}/lib -l:libSDL3.dll.a -ldwmapi" if sdl else "", "mlss.exe"


def main():
    name = sys.argv[1] if len(sys.argv) > 1 else "pc"
    if name not in ("pc", "wii"):
        sys.exit(__doc__)
    out, settings, includes, libs, program = target(name)
    os.chdir(ROOT)
    os.makedirs(out, exist_ok=True)
    game, mario_bros = load_programs()
    renames = " ".join(f"-D{n}={MARIO_BROS_PREFIX}{n}" for n in sorted(renamed(game, mario_bros)))

    lines, objects, rows = [RULES.format(out=out, python=sys.executable.replace("\\", "/"), includes=INCLUDES, **settings)], [], []
    sources = [p.replace("\\", "/") for p in sorted(glob.glob("src/**/*.c", recursive=True))]
    for src in [s for s in sources if not s.startswith(SKIP)]:
        is_mb = src.startswith("src/mario_bros/")
        obj, gba = f"{out}/{src[:-2]}.o", f"{out}/gba/{src[4:-2]}.o"
        lines.append(f"build {obj}: cc {src}\n" + (f"  flags = {renames}\n" if is_mb else ""))
        lines.append(f"build {gba}: layout {src} | tools/port/layout.py\n")
        objects.append(obj)
        rows.append((mario_bros.name if is_mb else game.name, gba, obj))
    for src in [p.replace("\\", "/") for p in sorted(glob.glob("platform/common/**/*.c", recursive=True))]:
        is_mb = src.startswith("platform/common/mario_bros/")
        obj = f"{out}/{src[:-2]}.o"
        lines.append(f"build {obj}: cc {src}\n" + (f"  flags = {renames}\n" if is_mb else "  flags = -O3\n" if src.endswith("/video.c") else ""))
        objects.append(obj)
        rows.append((mario_bros.name if is_mb else game.name, "-", obj))
    with open(f"{out}/objects.txt", "w", newline="\n") as f:
        f.writelines(" ".join(r) + "\n" for r in rows)

    for src in [p.replace("\\", "/") for d in ("host", name) for p in sorted(glob.glob(f"platform/{d}/*.c"))]:
        obj = f"{out}/{src[:-2]}.o"
        lines.append(f"build {obj}: platform {src}\n  flags = -Iplatform/common/include -iquote include {includes}\n")
        objects.append(obj)

    if name == "pc":
        lines.append(f"build {out}/resource.o: resource platform/pc/mlss.rc\n")
        objects.append(f"{out}/resource.o")

    layouts = " ".join(r[1] for r in rows if r[1] != "-")
    config = "tools/port/tables.py tools/port/debuginfo.py config/symbols.txt config/mario_bros/symbols.txt"
    lines.append(f"build {out}/rom_tables.c {out}/rom_symbols.s: tables | {' '.join(r[2] for r in rows)} {layouts} {config}\n")
    lines.append(f"build {out}/rom_tables.o: platform {out}/rom_tables.c\n  flags = -Iplatform/common/include -Iinclude -w\n")
    lines.append(f"build {out}/rom_symbols.o: as {out}/rom_symbols.s\n")
    objects += [f"{out}/rom_tables.o", f"{out}/rom_symbols.o"]
    lines.append(f"build {out}/{program}: link {' '.join(objects)}\n  libs = {libs}\n")
    if name == "wii":
        lines.append(f"build {out}/mlss.dol: dol {out}/{program}\n")
        program = "mlss.dol"
    lines.append(f"build tables: phony {out}/rom_tables.o {out}/rom_symbols.o\ndefault {out}/{program}\n")
    with open(f"{out}/build.ninja", "w", newline="\n") as f:
        f.write("\n".join(lines))


if __name__ == "__main__":
    main()
