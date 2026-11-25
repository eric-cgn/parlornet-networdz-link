"""mkicon.py OUT.ICO: writes ParlorNet Link's icon, 32 by 32 in 16 colors, from the picture below: a PC on the
left joined by a cable to a parlor's card table on the right. The same picture always gives the same file.

    python3 tools/mkicon.py src/pnlink.ico
"""
import struct
import sys

# the standard 16 colors of Windows 3.1, as (blue, green, red)
PALETTE = {
    "k": (0, 0, 0), "m": (0, 0, 128), "G": (0, 128, 0), "o": (0, 128, 128), "n": (128, 0, 0), "p": (128, 0, 128),
    "t": (128, 128, 0), "g": (128, 128, 128), "s": (192, 192, 192), "r": (0, 0, 255), "L": (0, 255, 0),
    "y": (0, 255, 255), "b": (255, 0, 0), "f": (255, 0, 255), "c": (255, 255, 0), "w": (255, 255, 255),
}
ORDER = "kmGonptgsrLybfcw"

PICTURE = """
....................kkkkkkk.....
..................kkmmmmmmmkk...
.................kmmGGGGGGGmmk..
................kmGGGGGGGGGGGmk.
...............kmGGGwwGGGwwGGGmk
...............kmGGwwrwGwwkwGGmk
...............kmGGwrrwGwkkwGGmk
...............kmGGGwwGGGwwGGGmk
...............kmGGGGGGGGGGGGGmk
...............kmGGGwwGGGGGGGGmk
...............kmGGwkkwGGGGGGGmk
...............kmGGwkkwGGGGGGGmk
................kmGGwwGGGGGGGmk.
.........yy......kmmGGGGGGGmmk..
........yyyy......kkmmmmmmmkk...
.......yy..yy.......kkkkkkk.....
......yy....yy..................
kkkkkkkkkkkkkyy.................
kssssssssssssk.yy...............
kswwwwwwwwwwgk..yy..............
kswbbbbbbbbbgk...yy.............
kswbccbbbbbbgk....yy............
kswbcbbbbbbbgk.....yy...........
kswbbbbbbbbbgk......yy..........
kswbbbbbbbbbgk.......yy.........
kswbbbbbbbbbgk........yy........
ksggggggggggsk.........yy.......
ksssssssssssskkkkkkkkkkkkk......
kkkkkkkkkkkkkk..................
...kgggggggk....................
.kkkkkkkkkkkkk..................
.ksssssssssssk..................
"""


def build():
    rows = [r for r in PICTURE.split("\n") if r]
    assert len(rows) == 32 and all(len(r) == 32 for r in rows), [len(r) for r in rows]
    xor = b""
    mask = b""
    for r in reversed(rows):          # bottom row first
        line = []
        bits = 0
        for x, ch in enumerate(r):
            line.append(0 if ch == "." else ORDER.index(ch))
            if ch == ".":
                bits |= 1 << (31 - x)
        xor += bytes((line[i] << 4) | line[i + 1] for i in range(0, 32, 2))
        mask += struct.pack(">I", bits)
    header = struct.pack("<IiiHHIIiiII", 40, 32, 64, 1, 4, 0, len(xor) + len(mask), 0, 0, 16, 0)
    pal = b"".join(bytes(PALETTE[c]) + b"\0" for c in ORDER)
    image = header + pal + xor + mask
    return struct.pack("<HHH", 0, 1, 1) + struct.pack("<BBBBHHII", 32, 32, 16, 0, 1, 4, len(image), 22) + image


if __name__ == "__main__":
    with open(sys.argv[1], "wb") as f:
        f.write(build())
