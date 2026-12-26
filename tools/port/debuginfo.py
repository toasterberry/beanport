"""Reads types from debug info: how agbcc laid them out for the GBA, and how the port's compiler does.

A type is a tuple: ("raw", size), ("uptr",), ("ptr", type or None), ("fn",), ("arr", type, count or None),
("rec", key). A record is (GBA size, port size, [(GBA bit, port bit, bits or None, type)]).
"""
import re
import subprocess

HEAD = re.compile(r" <(\d+)><([0-9a-f]+)>: Abbrev Number: \d+ \(DW_TAG_(\w+)\)")
ATTR = re.compile(r"\s+<[0-9a-f]+>\s+DW_AT_(\w+)\s*: (.*)")
NUMBERS = {"byte_size", "bit_size", "bit_offset", "data_bit_offset", "upper_bound", "count"}
QUALIFIERS = ("typedef", "const_type", "volatile_type")
RECORDS = ("structure_type", "union_type")


class Die:
    __slots__ = ("tag", "attrs", "kids", "id")

    def __init__(self, tag, number):
        self.tag, self.attrs, self.kids, self.id = tag, {}, [], number

    def get(self, name, default=None):
        return self.attrs.get(name, default)


def value(name, text):
    text = text.strip()
    if name == "name":
        return re.sub(r"^\(indirect (line )?string, offset: \w+\): ", "", text)
    if name == "type":
        return int(text.strip("<>"), 16)
    if name == "data_member_location":
        m = re.search(r"DW_OP_plus_uconst: (\d+)", text)
        return int(m[1]) if m else int(text.split()[0], 0)
    if name in NUMBERS:
        try:
            return int(text.split()[0], 0)
        except ValueError:
            return None
    return True


def read(objdump, path):
    """All the entries of an object file's debug info by their offset."""
    text = subprocess.run([objdump, "--dwarf=info", path], capture_output=True, check=True).stdout
    dies, stack, die = {}, [], None
    for line in text.decode("utf-8", "replace").splitlines():
        m = HEAD.match(line)
        if m:
            depth = int(m[1])
            die = dies[int(m[2], 16)] = Die(m[3], int(m[2], 16))
            del stack[depth:]
            if stack:
                stack[-1].kids.append(die)
            stack.append(die)
            continue
        m = ATTR.match(line)
        if m and die is not None and m[1] in NUMBERS | {"name", "type", "data_member_location", "external"}:
            die.attrs[m[1]] = value(m[1], m[2])
    return dies


def members(die):
    return [m for m in die.kids if m.tag == "member" and m.get("name")]


def record_key(die):
    name = die.get("name") or "anon:" + ",".join(m.get("name") for m in members(die))
    return die.tag[0] + ":" + name


def strip(dies, number):
    """The type behind typedefs and qualifiers; "uptr" stops at the port's typedef of that name."""
    while number is not None and dies[number].tag in QUALIFIERS:
        if dies[number].tag == "typedef" and dies[number].get("name") == "uptr":
            return "uptr"
        number = dies[number].get("type")
    return None if number is None else dies[number]


def bound(kid):
    if kid.get("count") is not None:
        return kid.get("count")
    upper = kid.get("upper_bound")
    return None if upper is None or upper < 0 or upper >= 0xFFFFFFFF else upper + 1


def member_place(dies, member, pointer_size, big_endian=False):
    """Bit offset in the record, on a big-endian machine counted from the highest bit, and the bits of a bitfield."""
    byte, bits = member.get("data_member_location", 0), member.get("bit_size")
    if bits is None:
        return byte * 8, None
    if member.get("data_bit_offset") is not None:
        return member.get("data_bit_offset"), bits
    if big_endian:
        return byte * 8 + member.get("bit_offset"), bits
    unit = member.get("byte_size")
    if unit is None:
        t = strip(dies, member.get("type"))
        unit = pointer_size if t == "uptr" else t.get("byte_size")
    return (byte + unit) * 8 - member.get("bit_offset") - bits, bits


class Unit:
    """The types and variables that one C file uses."""

    def __init__(self, gba, port, pointer_size, big_endian):
        self.dies, self.pointer_size, self.big_endian = port, pointer_size, big_endian
        self.records, self.variables, self.problems = {}, {}, []
        self.gba_records = {}
        for die in gba.values():
            if die.tag in RECORDS and die.get("byte_size") is not None:
                places = {m.get("name"): member_place(gba, m, 4) for m in members(die)}
                self.gba_records.setdefault(record_key(die), (die.get("byte_size"), places))
        for die in port.values():
            if die.tag in RECORDS and die.get("byte_size") is not None:
                self.add_record(die)
            elif die.tag == "variable" and die.get("external") and die.get("name"):
                self.add_variable(die.get("name"), self.type_of(die.get("type")))

    def add_variable(self, name, kind):
        old = self.variables.get(name)
        if old is None or (old[0] == "arr" and old[2] is None):
            self.variables[name] = kind

    def add_record(self, die):
        key = record_key(die)
        if key in self.records:
            return
        self.records[key] = None
        gba = self.gba_records.get(key)
        if gba is None:
            del self.records[key]
            return
        fields = []
        for m in members(die):
            place, bits = member_place(self.dies, m, self.pointer_size, self.big_endian)
            if m.get("name") not in gba[1]:
                self.problems.append(f"{key}.{m.get('name')} is not in the GBA's {key}")
                continue
            fields.append((gba[1][m.get("name")][0], place, bits, self.type_of(m.get("type"))))
        self.records[key] = (gba[0], die.get("byte_size"), fields)

    def type_of(self, number):
        die = strip(self.dies, number)
        if die is None:
            return None
        if die == "uptr":
            return ("uptr",)
        if die.tag == "pointer_type":
            return ("ptr", self.type_of(die.get("type")))
        if die.tag == "subroutine_type":
            return ("fn",)
        if die.tag == "array_type":
            kind = self.type_of(die.get("type"))
            for count in reversed([bound(k) for k in die.kids if k.tag == "subrange_type"] or [None]):
                kind = ("arr", kind, count)
            return kind
        if die.tag in RECORDS:
            return ("rec", record_key(die))
        return ("raw", die.get("byte_size"))


def read_unit(args):
    name, gba, port, gba_objdump, port_objdump, pointer_size, big_endian = args
    unit = Unit(read(gba_objdump, gba), read(port_objdump, port), pointer_size, big_endian)
    return name, unit.records, unit.variables, unit.problems
