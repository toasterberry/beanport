#!/usr/bin/env python3
"""Generate what a port needs to know about the ROM: tables.py OUT_DIR OBJECTS_LIST NM OBJDUMP POINTER_SIZE ENDIAN

OBJECTS_LIST has a line per C unit: program, the GBA object, the port's object. Writes OUT_DIR/rom_tables.c (variables,
types, symbols and functions) and OUT_DIR/rom_symbols.s (the data that is used where it lies). Both hold
addresses and layouts only, nothing of the game. For a big-endian port, numbers and bitfields have types, too.
"""
import os
import pickle
import re
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
from debuginfo import read_unit  # noqa: E402
from symbols import binutil, load_programs  # noqa: E402

TYPE_PREFIX = "gRomTypeOf_"  # of the numbers of types that the port asks for by the names of their structs
MARIO_BROS_PREFIX = "mb_"  # of names that the game has, too (configure.py)
RAW, PTR, FN, UPTR, ARR, REC, NUM = range(7)


class Types:
    """The types of one program, numbered as they are needed. 0 is unknown data."""

    def __init__(self, records, pointer_size, big_endian, rows, fields):
        self.records, self.pointer_size, self.big_endian = records, pointer_size, big_endian
        self.rows, self.fields, self.numbers = rows, fields, {}

    def converts(self, kind, seen=()):
        if kind is None or kind[0] == "raw":
            return self.big_endian and kind is not None and (kind[1] or 0) > 1
        if kind[0] in ("ptr", "fn", "uptr"):
            return True
        if kind[0] == "arr":
            return self.converts(kind[1], seen)
        record = self.records.get(kind[1])
        if record is None or kind[1] in seen:
            return False
        return record[0] != record[1] or any(self.converts(f[3], seen + (kind[1],)) or (self.big_endian and f[2]) for f in record[2])

    def is_plain(self, kind):
        """Whether it is known to be without pointers; bytes can be anything."""
        return kind is not None and not self.converts(kind) and self.sizes(kind)[0] > 1

    def sizes(self, kind):
        if kind is None:
            return 0, 0
        if kind[0] == "raw":
            return kind[1] or 0, kind[1] or 0
        if kind[0] in ("ptr", "fn", "uptr"):
            return 4, self.pointer_size
        if kind[0] == "arr":
            gba, port = self.sizes(kind[1])
            return gba * (kind[2] or 0), port * (kind[2] or 0)
        record = self.records.get(kind[1])
        return record[:2] if record else (0, 0)

    def number(self, kind):
        if not self.converts(kind):
            return 0
        if kind in self.numbers:
            return self.numbers[kind]
        n = self.numbers[kind] = len(self.rows)
        gba, port = self.sizes(kind)
        self.rows.append(None)
        if kind[0] == "ptr":
            row = (PTR, gba, port, self.number(kind[1]), int(self.is_plain(kind[1])))
            if kind[1] == ("fn",):
                row = (FN, gba, port, 0, 0)
        elif kind[0] == "raw":
            row = (NUM, gba, port, 0, 0)
        elif kind[0] in ("uptr", "fn"):
            row = (UPTR, gba, port, 0, 0)
        elif kind[0] == "arr":
            row = (ARR, gba, port, self.number(kind[1]), kind[2] or 0)
        else:
            fields = self.record_fields(kind[1])
            row = (REC, gba, port, len(self.fields), len(fields))
            self.fields += fields
        self.rows[n] = row
        return n

    def record_fields(self, key):
        """(GBA offset, port offset, bytes to copy or 0, type, bits); for a bitfield the offsets are in bits."""
        plain, converted = [], []
        for gba, port, bits, kind in self.records[key][2]:
            if self.big_endian and bits is not None:
                converted.append((gba, port, 0, 0, bits))
                continue
            if self.converts(kind):
                converted.append((gba // 8, port // 8, 0, self.number(kind), 0))
                continue
            if (port - gba) % 8:
                sys.exit(f"{key}: a bitfield at bit {gba} lies at bit {port} in the port")
            size = bits if bits is not None else self.sizes(kind)[0] * 8
            if size:
                plain.append((gba // 8, port // 8, (gba + size + 7) // 8))
        runs = []
        for gba, port, end in sorted(plain):
            if runs and port - gba == runs[-1][1] - runs[-1][0] and not any(runs[-1][0] < (c[0] // 8 if c[4] else c[0]) < end for c in converted):
                runs[-1][2] = max(runs[-1][2], end)
            else:
                runs.append([gba, port, end])
        return [(g, p, e - g, 0, 0) for g, p, e in runs] + converted


def renamed(game, mario_bros):
    """Names that both programs have for different things"""
    addresses = {s.name: s.addr for s in game.syms.values()}
    return {s.name for s in mario_bros.syms.values()
            if addresses.get(s.name, s.addr) != s.addr and (not s.is_func or s.name == "sound_init")}


def element(kind):
    return kind[1] if kind and kind[0] == "arr" else kind


def read_units(jobs, cache_path):
    """read_unit for all jobs; those whose objects are the same as last time come from the cache."""
    def version(job):
        return [os.stat(p).st_mtime_ns for p in (*job[1:3], os.path.join(HERE, "debuginfo.py"))]

    try:
        with open(cache_path, "rb") as f:
            cache = pickle.load(f)
    except (OSError, EOFError, pickle.UnpicklingError):
        cache = {}
    todo = [j for j in jobs if cache.get(j, (None,))[0] != version(j)]
    with ProcessPoolExecutor(min(8, os.cpu_count() or 1)) as pool:
        for job, result in zip(todo, pool.map(read_unit, todo, chunksize=8)):
            cache[job] = version(job), result
    with open(cache_path, "wb") as f:
        pickle.dump({j: cache[j] for j in jobs}, f)
    return [cache[j][1] for j in jobs]


def write_changed(path, text):
    try:
        with open(path, newline="") as f:
            if f.read() == text:
                return
    except OSError:
        pass
    with open(path, "w", newline="\n") as f:
        f.write(text)


def names_of(nm, objects):
    """The symbols that the port's objects define, and those they only use."""
    defined, used = set(), set()
    for i in range(0, len(objects), 100):
        out = subprocess.run([nm, *objects[i:i + 100]], capture_output=True, text=True, check=True).stdout
        for line in out.splitlines():
            m = re.match(r"\s*([0-9a-f]*) ([A-Za-z]) (\S+)$", line)
            if m and not m[3].startswith("."):
                (used if m[2] == "U" else defined if m[2].isupper() else set()).add(m[3])
    return defined, used - defined


def main():
    out_dir, list_path, nm, objdump, pointer_size, endian = sys.argv[1:]
    pointer_size, big_endian = int(pointer_size), endian == "big"
    with open(list_path) as f:
        rows = [line.split() for line in f if line.strip()]
    units = [r for r in rows if r[1] != "-"]
    defined, missing = names_of(nm, [r[2] for r in rows])
    jobs = [(program, gba, port, binutil("objdump"), objdump, pointer_size, big_endian) for program, gba, port in units]
    results = read_units(jobs, os.path.join(out_dir, "types.cache"))

    type_rows, field_rows = [(RAW, 0, 0, 0, 0)], []
    code, absolute, declared = [], [], []
    symbols, ram, functions, unknown = [], [], [], set(missing)
    programs = load_programs()
    clashes = renamed(*programs)
    for program in programs:
        records, variables = {}, {}
        for name, unit_records, unit_variables, problems in results:
            if name != program.name:
                continue
            for p in problems:
                print("warning:", p)
            for key, record in unit_records.items():
                if record and records.setdefault(key, record) != record:
                    sys.exit(f"{key} is defined in two ways")
            for key, kind in unit_variables.items():
                old = variables.get(key)
                if old is None or (old[0] == "arr" and old[2] is None):
                    variables[key] = kind
        types = Types(records, pointer_size, big_endian, type_rows, field_rows)
        for name in sorted(n for n in unknown if n.startswith(TYPE_PREFIX)):
            record = "s:" + name[len(TYPE_PREFIX):]
            if record in records:
                code.append(f"const u32 {name} = {types.number(('rec', record))};")
                unknown.discard(name)
        order = sorted(program.syms.values(), key=lambda s: s.addr)
        for i, sym in enumerate(order):
            name = MARIO_BROS_PREFIX + sym.name if program is not programs[0] and sym.name in clashes else sym.name
            kind = variables.get(name)
            if name not in missing and name not in defined:
                name = None
            if sym.is_func:
                if name in defined:
                    functions.append((sym.addr, name))
                continue
            next_symbol = order[i + 1].addr if i + 1 < len(order) else 0
            room = sym.size or (next_symbol - sym.addr if next_symbol >> 24 == sym.addr >> 24 else 4)
            if sym.kind == "number" and name:
                absolute.append((name, sym.addr))
            elif sym.kind == "ram" and name in missing:
                gba, port = types.sizes(element(kind))
                count = max(1, room // gba) if gba and kind[0] == "arr" else 1
                if kind and kind[0] == "arr" and kind[2]:
                    count = kind[2]
                size = max(port * count, room if not gba else 0)
                code.append(f"unsigned char {name}[{size}] MEMORY;")
                ram.append((sym.addr, max(gba * count, 1), name, size))
            elif sym.kind == "data":
                number, copy, count = types.number(element(kind)), "0", 0
                if number:
                    gba, port = type_rows[number][1:3]
                    count = max(1, room // gba, (kind[2] or 0) if kind[0] == "arr" else 0)
                    if big_endian:
                        count = 1 if kind[0] != "arr" else kind[2] or 0
                    if name in missing and big_endian:
                        absolute.append((name, sym.addr))
                    elif name in missing:
                        code.append(f"unsigned char {name}[{port * count}] MEMORY;")
                        copy = name
                elif name in missing:
                    absolute.append((name, sym.addr))
                symbols.append((sym.addr, room, number, count, copy))
            else:
                continue
            unknown.discard(name)

    for _, name in functions:
        declared.append(f"extern void {name}(void);")
    changed = [k for k, r in enumerate(type_rows) if r[1] != r[2]]
    if big_endian and changed:
        sys.exit(f"{len(changed)} types have another size than on the GBA, so they cannot stay where they are")
    symbols.sort(key=lambda s: s[0])
    functions.sort()
    lines = ['#include "platform/rom_data.h"', "", "#define MEMORY __attribute__((aligned(16)))", "", *code, "", *dict.fromkeys(declared), "",
             "const struct RomType gRomTypes[] = {", *("    {%d, %d, %d, %d, %d}," % r for r in type_rows), "};", "",
             "const struct RomField gRomFields[] = {", *("    {%d, %d, %d, %d, %d}," % f for f in field_rows or [(0, 0, 0, 0, 0)]), "};", "",
             "const struct RomSymbol gRomSymbols[] = {", *("    {0x%08X, %d, %d, %d, %s}," % s for s in symbols), "};", "",
             "const struct RamSymbol gRamSymbols[] = {", *("    {0x%08X, %d, %s, %d}," % r for r in ram), "};", "",
             "const struct RomFunction gRomFunctions[] = {", *("    {0x%08X, %s}," % f for f in functions), "};", "",
             f"const u32 gRomSymbolCount = {len(symbols)};", f"const u32 gRamSymbolCount = {len(ram)};",
             f"const u32 gRomFunctionCount = {len(functions)};", ""]
    os.makedirs(out_dir, exist_ok=True)
    write_changed(os.path.join(out_dir, "rom_tables.c"), "\n".join(lines))
    write_changed(os.path.join(out_dir, "rom_symbols.s"),
                  "".join(f"\t.globl {n}\n\t.set {n}, 0x{a:08X}\n" for n, a in absolute))
    with open(os.path.join(out_dir, "missing.txt"), "w", newline="\n") as f:
        f.writelines(n + "\n" for n in sorted(unknown))
    print(f"{len(symbols)} data symbols, {sum(1 for s in symbols if s[4] != '0')} copied, {len(absolute)} used in place, "
          f"{len(ram)} variables, {len(functions)} functions, {len(type_rows)} types; {len(unknown)} names to be found elsewhere")


if __name__ == "__main__":
    main()
