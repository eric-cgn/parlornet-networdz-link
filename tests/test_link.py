"""Tests for ParlorNet Link: src/wire.c compiled with this machine's C compiler, the sources, and (once
tools/build.sh has run) the built files.

    python3 -m unittest discover -s tests
"""
import ctypes
import hashlib
import os
import re
import shutil
import struct
import subprocess
import unittest
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
BUILD = os.path.join(ROOT, "build")
REL = os.path.join(BUILD, "release")
VERSION = open(os.path.join(ROOT, "VERSION")).read().strip()

# Networdz 2.0's messages: type letter -> size (the ParlorNet server's adapters/networdz.py has the same table)
SIZES = {"X": 4, "D": 23, "E": 16, "F": 338, "A": 252, "G": 2, "H": 12, "R": 10, "P": 2, "Q": 24,
         "I": 4, "J": 44, "M": 18, "K": 2, "N": 2, "O": 36, "B": 83, "S": 2, "Y": 2, "Z": 2}

# the Windows Sockets 1.1 specification's ordinals for the functions the Link calls
WINSOCK11 = {"WSAStartup": 115, "WSACleanup": 116, "WSAGetLastError": 111, "socket": 23, "connect": 4,
             "recv": 16, "send": 19, "closesocket": 3, "WSAAsyncSelect": 101, "WSAAsyncGetHostByName": 103,
             "WSACancelAsyncRequest": 108, "gethostname": 57}

# words that do not belong in a 1990s Windows program's window
NOT_SAID = ("linux", "wine", "docker", "helper", "shell", "relay", "proxy", "python", "unix", "localhost",
            "github actions", "container")

CALLBACK = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_int, ctypes.POINTER(ctypes.c_ubyte), ctypes.c_int)


def compiler():
    for cc in (os.environ.get("CC"), "cc", "gcc", "clang"):
        if cc and shutil.which(cc):
            return cc
    return None


class Wire(ctypes.Structure):
    _fields_ = [("msg", ctypes.c_ubyte * 84), ("have", ctypes.c_int), ("need", ctypes.c_int),
                ("lost", ctypes.c_int)]


def load_wire():
    cc = compiler()
    if cc is None:
        raise unittest.SkipTest("no C compiler")
    out = os.path.join(BUILD, "test")
    os.makedirs(out, exist_ok=True)
    lib = os.path.join(out, "libwire.so")
    subprocess.run([cc, "-shared", "-fPIC", "-O1", "-Wall", "-Werror", "-o", lib, os.path.join(SRC, "wire.c")],
                   check=True)
    w = ctypes.CDLL(lib)
    w.wire_feed.argtypes = [ctypes.POINTER(Wire), ctypes.c_char_p, ctypes.c_int, CALLBACK, ctypes.c_void_p]
    w.wire_text.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_int]
    w.wire_dotted.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
    w.wire_format_addr.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
    return w


def msg(kind, seat=4, body=b""):
    n = SIZES[kind]
    return (kind.encode() + bytes([seat]) + body).ljust(n, b"\0")[:n]


def chat(seat, text):
    return msg("B", seat, text.encode("latin-1"))


class TestWire(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.w = load_wire()

    def feed(self, data, chunks):
        st = Wire()
        self.w.wire_init(ctypes.byref(st))
        seen = []

        def got(ctx, kind, m, n):
            seen.append((chr(kind), bytes(m[:n])))
        cb = CALLBACK(got)
        at = 0
        for c in chunks:
            self.w.wire_feed(ctypes.byref(st), data[at:at + c], len(data[at:at + c]), cb, None)
            at += c
        self.w.wire_feed(ctypes.byref(st), data[at:], len(data[at:]), cb, None)
        return seen, st

    def test_sizes(self):
        for kind, n in SIZES.items():
            self.assertEqual(self.w.wire_size(ord(kind)), n, kind)
        for kind in "abcCLTUVW\0\xff":
            self.assertEqual(self.w.wire_size(ord(kind)), 0, repr(kind))

    def test_stream_in_any_pieces(self):
        stream = (msg("X", 1, b"C\x01") + msg("F", 4, b"\x02\x00d\x00ParlorNet") + chat(0, "Welcome") +
                  msg("A", 4, bytes(range(250))) + msg("D", 1, b"annie") + chat(0, "Goodbye.") + msg("Z"))
        want = ["X", "F", "B", "A", "D", "B", "Z"]
        for chunks in ([], [1] * 40, [3, 400, 5], [83, 83, 83], list(range(1, 30))):
            seen, st = self.feed(stream, chunks)
            self.assertEqual([k for k, _ in seen], want, chunks)
            self.assertEqual(st.lost, 0)
            self.assertEqual(seen[2][1], chat(0, "Welcome"))
            self.assertEqual(len(seen[1][1]), 84)        # a long message: its first 84 bytes
            self.assertEqual(seen[4][1][:7], b"D\x01annie")

    def test_lost_on_a_foreign_byte(self):
        seen, st = self.feed(msg("X", 1, b"C\x01") + b"220 ready\r\n" + chat(0, "x"), [])
        self.assertEqual(st.lost, 1)
        self.assertEqual([k for k, _ in seen], ["X"])

    def test_text(self):
        out = ctypes.create_string_buffer(81)
        m = chat(0, "Nothing happened for a long time; goodbye.")
        self.w.wire_text(m, len(m), out, 81)
        self.assertEqual(out.value, b"Nothing happened for a long time; goodbye.")
        m = msg("B", 0, b"tab\there  \0old text")
        self.w.wire_text(m, len(m), out, 81)
        self.assertEqual(out.value, b"tab here")
        m = msg("B", 0, b"x" * 81)
        self.w.wire_text(m, len(m), out, 81)
        self.assertEqual(out.value, b"x" * 80)
        small = ctypes.create_string_buffer(6)
        self.w.wire_text(chat(0, "Goodbye."), 83, small, 6)
        self.assertEqual(small.value, b"Goodb")

    def test_dotted(self):
        out = ctypes.create_string_buffer(4)
        for text, want in (("127.0.0.1", b"\x7f\0\0\x01"), ("192.168.1.10", b"\xc0\xa8\x01\x0a"),
                           ("0.0.0.0", b"\0\0\0\0"), ("255.255.255.255", b"\xff" * 4)):
            self.assertEqual(self.w.wire_dotted(text.encode(), out), 1, text)
            self.assertEqual(out.raw, want, text)
        for text in ("parlornet.org", "1.2.3", "1.2.3.4.5", "256.1.1.1", "1..2.3", "1.2.3.", ".1.2.3", "",
                     "1.2.3.4x", "0001.2.3.4", "1.2.3.-4"):
            self.assertEqual(self.w.wire_dotted(text.encode(), out), 0, text)

    def test_format(self):
        out = ctypes.create_string_buffer(16)
        for a in (b"\x7f\0\0\x01", b"\xc0\xa8\x01\x0a", b"\xff" * 4, b"\0" * 4):
            self.w.wire_format_addr(a, out)
            self.assertEqual(out.value.decode(), ".".join(str(b) for b in a))


class TestSources(unittest.TestCase):
    def read(self, name):
        return open(os.path.join(SRC, name), encoding="ascii").read()

    def test_winsock_by_ordinal(self):
        c = self.read("pnlink.c")
        names = re.findall(r"^\s+F_(\w+) \1;", c[c.index("static struct {"):], re.M)
        ords = [int(n) for n in re.search(r"ordinals\[\] = \{([^}]*)\}", c).group(1).split(",")]
        self.assertEqual(len(names), len(ords))
        self.assertEqual(dict(zip(names, ords)), WINSOCK11)
        # every Winsock call goes through that table
        for name in WINSOCK11:
            for m in re.finditer(r"(?<![\w.>])%s\s*\(" % name, c):
                line = c[c.rindex("\n", 0, m.start()) + 1:c.index("\n", m.start())]
                self.assertIn("typedef", line, "a direct call of %s: %s" % (name, line))

    def test_no_c_library(self):
        for name in ("pnlink.c", "wire.c", "wire.h"):
            s = self.read(name)
            self.assertNotRegex(s, r"#include <(string|stdio|stdlib|mem)\.h>", name)
            self.assertNotRegex(s, r"\b(memcpy|memset|memmove|memcmp|_fmemcpy|strcpy|strlen|sprintf|printf|"
                                   r"malloc|free)\s*\(", name)

    def test_no_near_null_in_a_choice(self):
        # in the small model "c ? NULL : \"text\"" is a near pointer, and passed where a far one is wanted it
        # becomes DS:0000, not a null pointer: Windows then shows an empty string
        c = self.read("pnlink.c")
        self.assertNotRegex(c, r"\?\s*NULL\s*:|:\s*NULL\s*\)")

    def texts(self):
        c = self.read("pnlink.c")
        rc = self.read("pnlink.rc")
        out = re.findall(r'"((?:[^"\\]|\\.)*)"', rc)
        for call in ("set_status", "MessageBox", "session_end", "set_title", "wsprintf", "lstrcpy", "AppendMenu"):
            for m in re.finditer(r"\b%s\s*\(" % call, c):
                body = c[m.end():c.index(";", m.end())]
                out += re.findall(r'"((?:[^"\\]|\\.)*)"', body)
        return [t for t in out if t]

    def test_window_texts_in_the_programs_voice(self):
        texts = self.texts()
        self.assertGreater(len(texts), 30)
        for t in texts:
            low = t.lower()
            for word in NOT_SAID:
                self.assertNotIn(word, low, t)

    def test_version_in_one_place(self):
        self.assertRegex(VERSION, r"^\d+\.\d+$")
        self.assertIn("ParlorNet Link %s\n" % VERSION, open(os.path.join(ROOT, "release", "README.TXT")).read())


@unittest.skipUnless(os.path.exists(os.path.join(REL, "PNLINK.EXE")), "run tools/build.sh first")
class TestBuild(unittest.TestCase):
    def exe(self):
        return open(os.path.join(REL, "PNLINK.EXE"), "rb").read()

    def test_ne_program(self):
        d = self.exe()
        self.assertLess(len(d), 32768)
        self.assertEqual(d[:2], b"MZ")
        ne = struct.unpack_from("<I", d, 0x3C)[0]
        self.assertEqual(d[ne:ne + 2], b"NE")
        self.assertEqual(d[ne + 0x36], 2)                       # Windows
        nmods, modtab, imptab = (struct.unpack_from("<H", d, ne + 0x1E)[0],
                                 struct.unpack_from("<H", d, ne + 0x28)[0] + ne,
                                 struct.unpack_from("<H", d, ne + 0x2A)[0] + ne)
        mods = set()
        for i in range(nmods):
            at = imptab + struct.unpack_from("<H", d, modtab + 2 * i)[0]
            mods.add(d[at + 1:at + 1 + d[at]].decode())
        self.assertEqual(mods, {"KERNEL", "USER"})              # WINSOCK.DLL is loaded when it is needed
        self.assertNotIn(b"\xcd\x21\xa2", d)                    # no INT 21h of a C library's start-up

    def test_resources(self):
        d = self.exe()
        self.assertIn(b"\xbd\x04\xef\xfe", d)                   # the version resource
        at = d.index(b"\xbd\x04\xef\xfe")
        major, minor = (int(x) for x in VERSION.split("."))
        self.assertEqual(struct.unpack_from("<II", d, at + 8), ((major << 16) | minor, 0))
        self.assertEqual(d[at + 44:at + 52], bytes(8))           # no build date
        for text in (b"ParlorNet Link", b"About ParlorNet Link", b"Networdz port:", b"Connect"):
            self.assertIn(text, d)

    def test_readme(self):
        raw = open(os.path.join(REL, "README.TXT"), "rb").read()
        raw.decode("ascii")
        self.assertNotIn(b"\n", raw.replace(b"\r\n", b""))
        for line in raw.split(b"\r\n"):
            self.assertLessEqual(len(line), 80, line)
        self.assertTrue(raw.startswith(("ParlorNet Link %s\r\n" % VERSION).encode()))

    def test_zip(self):
        with zipfile.ZipFile(os.path.join(REL, "PNLINK.ZIP")) as z:
            self.assertEqual(z.namelist(), ["PNLINK.EXE", "README.TXT"])
            for info in z.infolist():
                self.assertEqual(info.compress_type, zipfile.ZIP_STORED)
                self.assertEqual(info.date_time[3:], (12, 0, 0))
                self.assertEqual(z.read(info), open(os.path.join(REL, info.filename), "rb").read())

    def test_sums(self):
        for line in open(os.path.join(REL, "SHA256SUMS")):
            digest, name = line.split()
            self.assertEqual(hashlib.sha256(open(os.path.join(REL, name), "rb").read()).hexdigest(), digest)


if __name__ == "__main__":
    unittest.main()
