#!/usr/bin/env python3
"""Reads the field scripts in baserom.gba.

    tests/bot/scripts.py 82957D0 [COUNT]   the commands from an address on
    tests/bot/scripts.py F3b V1bcd ...     the scripts that set or read a switch or variable, and where they belong
"""
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
ROOMS = 512
AREA_ENTRY, AREA_ZONES = 24, 14  # size of struct AreaEntry, offset of zones; objects follow
ZONE, OBJECT = 11, 20  # sizes of struct RoomZone and struct RoomObjDef


def read(path):
    with open(os.path.join(ROOT, path)) as f:
        return f.read()


def enum(text, name):
    body = re.sub(r"/\*.*?\*/", "", re.search(rf"enum {name}\s*\{{(.*?)\}};", text, re.S)[1], flags=re.S)
    value, names = -1, {}
    for item in filter(None, (e.strip() for e in body.split(","))):
        key, _, given = item.partition("=")
        value = int(given, 0) if given else value + 1
        names[value] = key.strip()
    return names


def variable(n):
    """The name of variable n of a script: F switches, V and W variables; R of the room, T of the thread"""
    n &= 0xFFFF
    for last, name, first in ((15, "t", 0), (52, "s", 16), (60, "g", 53)):
        if n <= last:
            return f"{name}{n - first}"
    n -= 61
    for last, name, first in ((0x1B5F, "F", 0), (0x1B7F, "RF", 0x1B60), (0x1B8F, "TF", 0x1B80), (0x1CB7, "V", 0),
                              (0x1CD7, "RV", 0x1CB8)):
        if n <= last:
            return f"{name}{n - first:x}"
    return f"W{n:x}"


class Bits:
    def __init__(self, data, at):
        self.data, self.at, self.left = data, at, 8

    def get(self, count):
        value = 0
        for _ in range(count):
            value = value << 1 | self.data[self.at] >> (self.left - 1) & 1
            self.left -= 1
            if self.left == 0:
                self.left = 8
                self.at += 1
        return value

    def align(self):
        if self.left != 8:
            self.at += 1
            self.left = 8


class Rom:
    def __init__(self):
        with open(os.path.join(ROOT, "baserom.gba"), "rb") as f:
            self.data = f.read()
        found = re.findall(r"^(\w{8}) (\w+)", read("config/symbols.txt"), re.M)
        self.symbols = symbols = {name: int(address, 16) for address, name in found}
        commands = read("include/script/script_commands.h")
        self.names = {**enum(commands, "ScriptCommand"), **enum(commands, "FieldScriptCommand")}
        sets = enum(read("include/struct/script.h"), "ScriptCommandSet")
        field = next(number for number, name in sets.items() if name == "SCRIPT_COMMANDS_FIELD")
        self.extra, self.counts, self.widths, self.signed, self.firsts = (
            self.offset(self.word(symbols[name] + 4 * field))
            for name in ("gScriptHasExtraArg", "gScriptArgCounts", "gScriptArgWidths", "gScriptArgSigned",
                         "gScriptFirstArgs"))
        self.places = {}  # the scripts of all rooms: {address of a command: where its script belongs}
        self.walk_rooms()

    def offset(self, address):
        return address & 0x1FFFFFF

    def is_pointer(self, value):
        return value >> 24 == 8 and self.offset(value) < len(self.data)

    def word(self, address):
        return struct.unpack_from("<I", self.data, self.offset(address))[0]

    def half(self, at):
        return struct.unpack_from("<H", self.data, at)[0]

    def command(self, address):
        """-> name, arguments, address of the next. Arguments: numbers, $variable, @address; xVARIABLE is to be set."""
        data, code = self.data, self.data[self.offset(address)]
        bits, count, args = Bits(data, self.offset(address) + 1), data[self.counts + code], []
        is_variable = bits.get(count) if count else 0
        if data[self.extra + code]:
            args.append("x" + variable(bits.get(13)))
        first = self.half(self.firsts + 2 * code)
        for i in range(first, first + count):
            width = data[self.widths + i]
            if width & 0x80:
                bits.align()
                args.append(f"@{struct.unpack_from('<I', data, bits.at)[0]:x}")
                bits.at += 4
                continue
            value = bits.get(width)
            if is_variable >> (i - first) & 1:
                args.append("$" + variable(value))
            else:
                args.append(value - (1 << width) if data[self.signed + i] == 1 and value >> (width - 1) & 1 else value)
        bits.align()
        name = self.names.get(code, f"{code:02x}").replace("FIELD_CMD_", "").replace("CMD_", "")
        return name, args, address - self.offset(address) + bits.at

    def describe(self, address, count=14):
        """Some commands as one text"""
        texts = []
        try:
            for _ in range(count):
                name, args, address = self.command(address)
                texts.append(" ".join([name, *(hex(a) if isinstance(a, int) and abs(a) > 9 else str(a) for a in args)]))
        except (IndexError, struct.error):
            texts.append("?")
        return "; ".join(texts)

    # ----------------------------------------------------------------------
    # The rooms
    # ----------------------------------------------------------------------

    def zones(self, room):
        """-> [(x, y, width, depth, script)], the script for entering the room"""
        entry = self.offset(self.symbols["gAreaEntryTable"]) + room * AREA_ENTRY + AREA_ZONES
        table = self.word(self.symbols["gRoomZoneTables"] + self.half(entry) * 4)
        if not self.is_pointer(table):
            return [], 0
        table = self.offset(table)
        first = table - self.half(table + 5)
        zones = [first + i * ZONE for i in range(self.data[table + 4])]
        return [(*self.data[z:z + 4], self.word(z + 7)) for z in zones], self.word(table)

    def objects(self, room):
        """-> [(number, script)] of those that have one"""
        entry = self.offset(self.symbols["gAreaEntryTable"]) + room * AREA_ENTRY + AREA_ZONES + 2
        head = self.word(self.symbols["gRoomObjLists"] + self.half(entry) * 4)
        if not self.is_pointer(head):
            return []
        head = self.offset(head)
        first = head - self.half(head + 6)
        objects = [first + i * OBJECT for i in range(self.half(head) >> 11)]
        return [(i, self.word(at + 12)) for i, at in enumerate(objects) if self.data[at + 0x12] >> 3 & 7 == 1]

    def walk_rooms(self):
        starts = []
        for room in range(ROOMS):
            zones, enter = self.zones(room)
            starts.append((enter, f"enter {room:03x}"))
            starts += [(z[4], f"zone {room:03x} at {z[0]},{z[1]}") for z in zones]
            starts += [(script, f"object {i} of {room:03x}") for i, script in self.objects(room)]
        queue = [(a, place, 0) for a, place in starts if self.is_pointer(a)]
        for address, place, stop in queue:
            while address != stop and address not in self.places:
                try:
                    name, args, after = self.command(address)
                except (IndexError, struct.error):
                    break
                if re.fullmatch("[0-9a-f]{2}", name):  # no command: this was no script
                    break
                self.places[address] = place
                targets = [int(a[1:], 16) for a in args if isinstance(a, str) and re.fullmatch("@8[123][0-9a-f]{5}", a)]
                if name == "START_SCRIPT" and isinstance(args[0], int) and targets:
                    if args[0] & 6 == 2:
                        queue.append((targets[0], place, 0))
                        address = after
                    else:  # the script follows here and ends at the target
                        queue.append((after, place, targets[0]))
                        address = targets[0]
                    continue
                if name.startswith(("BRANCH", "CASE", "SWITCH", "LOOP")):
                    queue += [(t, place, stop) for t in targets]
                elif name in ("START_THREAD", "CHANGE_ROOM", "CHANGE_ROOM_CELLS"):
                    queue += [(t, place, 0) for t in targets]
                if name in ("RETURN", "END", "BRANCH") or name == "BRANCH_OR_CALL" and args[0] != 1:
                    break
                address = after

    def uses(self):
        """{switch or variable: {"set": [(address, value, place)], "read": [...]}}"""
        uses = {}
        for address, place in self.places.items():
            name, args, _ = self.command(address)
            if name == "SET_VAR" and isinstance(args[0], str) and re.fullmatch("x[FV][0-9a-f]+", args[0]):
                found = uses.setdefault(args[0][1:], {"set": [], "read": []})
                found["set"].append((f"{address:x}", " ".join(map(str, args[1:3])), place))
            elif name in ("BRANCH_IF", "SWITCH"):
                for arg in args:
                    if isinstance(arg, str) and re.fullmatch(r"\$[FV][0-9a-f]+", arg):
                        found = uses.setdefault(arg[1:], {"set": [], "read": []})
                        found["read"].append((f"{address:x}", " ".join(map(str, args[2:4])), place))
        return uses

    def rooms_from(self, script):
        """The rooms a script leads to"""
        queue, seen, rooms = [script], set(), set()
        for address in queue:
            if address in seen or len(seen) > 14:
                continue
            seen.add(address)
            for _ in range(60):
                try:
                    name, args, after = self.command(address)
                except (IndexError, struct.error):
                    break
                if name.startswith("CHANGE_ROOM"):
                    if isinstance(args[0], int):
                        rooms.add(args[0] & 0x1FF)
                elif not name.startswith(("SPEECH", "TEXT")):
                    queue += [int(a[1:], 16) for a in args if isinstance(a, str) and a[0] == "@" and a != "@0"]
                if name in ("RETURN", "END", "BRANCH") or name == "BRANCH_OR_CALL" and args[0] != 1:
                    break
                address = after
        return rooms


def write_lists(folder):
    """What the bot has to know: places that lead to another room, and switches that are turned off again"""
    lists = [os.path.join(folder, name) for name in ("doors.txt", "temp.txt", "switches.json")]
    if all(os.path.exists(path) and os.path.getmtime(path) > os.path.getmtime(__file__) for path in lists):
        return
    rom = Rom()
    uses = rom.uses()
    with open(os.path.join(folder, "doors.txt"), "w") as f:
        for room in range(ROOMS):
            for x, y, width, depth, script in rom.zones(room)[0]:
                if x and rom.is_pointer(script):
                    f.writelines(f"{room:03x} {to:03x} {x + width // 2} {y + depth // 2}\n"
                                 for to in sorted(rom.rooms_from(script)) if to != room)
    with open(os.path.join(folder, "temp.txt"), "w") as f:
        for name, use in uses.items():
            if name[0] == "F" and int(name[1:], 16) < 0x960 and any(value == "0 0" for _, value, _ in use["set"]):
                f.write(name[1:] + "\n")
    with open(os.path.join(folder, "switches.json"), "w") as f:
        json.dump(uses, f)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    rom = Rom()
    if sys.argv[1][0] in "FV":
        uses = rom.uses()
        for name in sys.argv[1:]:
            for how, found in uses.get(name, {}).items():
                for use in found:
                    print(name, how, *use)
        return
    address = int(sys.argv[1], 16)
    for _ in range(int(sys.argv[2]) if len(sys.argv) > 2 else 30):
        print(f"{address:x} {rom.describe(address, 1)}")
        address = rom.command(address)[2]


if __name__ == "__main__":
    main()
