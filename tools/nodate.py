"""nodate.py EXE: clears the file date in the version resource (VS_FIXEDFILEINFO's dwFileDateMS and dwFileDateLS),
which Open Watcom's resource compiler fills in with the time of the build. Microsoft's own resource compiler leaves
it zero, and Windows does not show it; cleared, the same source always gives the same program."""
import struct
import sys

SIGNATURE = struct.pack("<I", 0xFEEF04BD)


def main(path):
    data = bytearray(open(path, "rb").read())
    at = data.find(SIGNATURE)
    if at < 0 or data.find(SIGNATURE, at + 1) >= 0:
        sys.exit("nodate.py: no single version resource in %s" % path)
    data[at + 44:at + 52] = bytes(8)
    open(path, "wb").write(data)


if __name__ == "__main__":
    main(sys.argv[1])
