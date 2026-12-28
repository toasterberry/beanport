"""SD card images for Dolphin: FAT16, short names, one cluster per folder."""
import struct

SECTOR, CLUSTER, RESERVED, ROOT_ENTRIES, COPIES = 512, 4096, 1, 512, 2
FIRST_SECTOR = 2048
FOLDER, FILE = 0x10, 0x20
ENTRIES = CLUSTER // 32 - 2


def short_name(name):
    stem, _, ending = name.upper().partition(".")
    if len(stem) > 8 or len(ending) > 3:
        raise ValueError(f"{name}: not a short name")
    return f"{stem:8}{ending:3}".encode()


def entry(name, kind, cluster, size):
    return name + struct.pack("<BBBHHHHHHHI", kind, 0, 0, 0, 0x21, 0x21, 0, 0, 0x21, cluster, size)


def make(path, files, megabytes=48):
    """files: {"APPS/MLSS/MLSS.GBA": its bytes, or None for a folder}"""
    total = megabytes * 2048
    size = total - FIRST_SECTOR
    fat_size = -(-size // (CLUSTER // SECTOR) * 2 // SECTOR)
    root = (FIRST_SECTOR + RESERVED + COPIES * fat_size) * SECTOR
    image = bytearray(total * SECTOR)
    fat = [0xFFF8, 0xFFFF]

    def place(cluster):
        return root + ROOT_ENTRIES * 32 + (cluster - 2) * CLUSTER

    def store(data):
        first, count = len(fat), max(1, -(-len(data) // CLUSTER))
        fat.extend([*range(first + 1, first + count), 0xFFFF])
        image[place(first):place(first) + len(data)] = data
        return first

    def folder(tree, parent, own):
        entries = b""
        for name, content in tree.items():
            if isinstance(content, dict):
                if len(content) > ENTRIES:
                    raise ValueError(f"{name}: too many files")
                cluster = store(bytes(CLUSTER))
                data = entry(b".          ", FOLDER, cluster, 0) + entry(b"..         ", FOLDER, own, 0)
                data += folder(content, own, cluster)
                image[place(cluster):place(cluster) + len(data)] = data
                entries += entry(short_name(name), FOLDER, cluster, 0)
            else:
                entries += entry(short_name(name), FILE, store(content), len(content))
        return entries

    tree = {}
    for name, content in files.items():
        *folders, last = name.split("/")
        at = tree
        for part in folders:
            at = at.setdefault(part, {})
        at[last] = {} if content is None else content

    image[446:462] = struct.pack("<8B2I", 0, 0, 2, 0, 6, 0, 0, 0, FIRST_SECTOR, size)
    image[510:512] = b"\x55\xaa"
    boot = b"\xeb\x3c\x90MSDOS5.0" + struct.pack("<HBHBHHBHHHII", SECTOR, CLUSTER // SECTOR, RESERVED, COPIES,
                                                ROOT_ENTRIES, 0, 0xF8, fat_size, 63, 255, FIRST_SECTOR, size)
    boot += struct.pack("<BBBI", 0x80, 0, 0x29, 0x1234) + b"MLSS       FAT16   "
    start = FIRST_SECTOR * SECTOR
    image[start:start + len(boot)] = boot
    image[start + 510:start + 512] = b"\x55\xaa"
    data = folder(tree, 0, 0)
    image[root:root + len(data)] = data
    table = struct.pack(f"<{len(fat)}H", *fat)
    if len(table) > fat_size * SECTOR:
        raise ValueError("the files are too large for the card")
    for i in range(COPIES):
        at = start + (RESERVED + i * fat_size) * SECTOR
        image[at:at + len(table)] = table
    with open(path, "wb") as f:
        f.write(image)
