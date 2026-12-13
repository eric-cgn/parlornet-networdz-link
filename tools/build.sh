#!/bin/sh
# Builds ParlorNet Link with Open Watcom C in Docker, as the release workflow does (.github/workflows/release.yml),
# into build/ (git-ignored):
#
#   build/PNLINK.EXE        the program, a Windows 3.1 application (16-bit, NE)
#   build/release/          the release files: PNLINK.EXE, README.TXT (release/README.TXT with DOS line
#                           endings), PNLINK.ZIP holding both, and SHA256SUMS and MD5SUMS of all three
#
# The toolchain image is built from tools/toolchain/Dockerfile, which pins Open Watcom by the SHA-256 of its
# snapshot and the base image by digest. The version comes from VERSION. The icon is drawn by tools/mkicon.py,
# the build date the resource compiler puts in the version resource is cleared by tools/nodate.py,
# and the ZIP is written by tools/mkzip.py with the release date on its files, so the same source always gives
# the same files, byte for byte.
# PNLINK_IMAGE names a toolchain image to use instead of building one.
set -eu
cd "$(dirname "$0")/.."
VERSION=$(tr -d ' \r\n' < VERSION)
DAY=2026-11-25          # the release date of 1.0
IMAGE="${PNLINK_IMAGE:-pnlink-toolchain:ow2-2026-11-01}"
OUT=build
if [ -z "${PNLINK_IMAGE:-}" ]; then
	docker build --quiet --platform linux/amd64 -t "$IMAGE" tools/toolchain >/dev/null
fi

rm -rf "$OUT/gen" "$OUT/obj" "$OUT/PNLINK.EXE"
mkdir -p "$OUT/gen" "$OUT/obj"
major=${VERSION%%.*}
minor=${VERSION#*.}
minor=${minor%%.*}
printf '#define PNL_VERSION "%s"\n' "$VERSION" > "$OUT/gen/version.h"
cat > "$OUT/gen/verinfo.rc" <<EOF
1 VERSIONINFO
FILEVERSION $major,$minor,0,0
PRODUCTVERSION $major,$minor,0,0
FILEOS VOS__WINDOWS16
FILETYPE VFT_APP
BEGIN
    BLOCK "StringFileInfo"
    BEGIN
        BLOCK "040904E4"
        BEGIN
            VALUE "CompanyName", "OneInAMillion Software"
            VALUE "FileDescription", "ParlorNet Link: Networdz to a ParlorNet parlor"
            VALUE "FileVersion", "$VERSION"
            VALUE "InternalName", "PNLINK"
            VALUE "LegalCopyright", "Copyright 2026 OneInAMillion Software. MIT License."
            VALUE "OriginalFilename", "PNLINK.EXE"
            VALUE "ProductName", "ParlorNet Link"
            VALUE "ProductVersion", "$VERSION"
        END
    END
    BLOCK "VarFileInfo"
    BEGIN
        VALUE "Translation", 0x409, 1252
    END
END
EOF
python3 tools/mkicon.py "$OUT/gen/pnlink.ico"

docker run --rm --platform linux/amd64 -u "$(id -u):$(id -g)" -v "$PWD:/src" -w /src/$OUT/obj "$IMAGE" sh -c '
	set -e
	CF="-q -bt=windows -ms -zW -zl -2 -os -s -d0 -wx -we -i=../gen -i=../../src"
	wasm -q -fo=start.obj ../../src/start.asm
	wcc $CF -fo=pnlink.obj ../../src/pnlink.c
	wcc $CF -fo=wire.obj ../../src/wire.c
	wrc -q -r -bt=windows -i=../gen -i=../../src -i=$WATCOM/h/win -fo=pnlink.res ../../src/pnlink.rc
	wlink @../../src/pnlink.lnk
'
cp "$OUT/obj/pnlink.exe" "$OUT/PNLINK.EXE"
python3 tools/nodate.py "$OUT/PNLINK.EXE"

rel="$OUT/release"
rm -rf "$rel"
mkdir -p "$rel"
cp "$OUT/PNLINK.EXE" "$rel/"
python3 - release/README.TXT "$rel/README.TXT" <<'EOF'
import sys
text = open(sys.argv[1], encoding="ascii").read()
open(sys.argv[2], "wb").write(text.replace("\n", "\r\n").encode("ascii"))
EOF
python3 tools/mkzip.py "$DAY" "$rel/PNLINK.ZIP" "$rel/PNLINK.EXE" "$rel/README.TXT"
(
	cd "$rel"
	python3 - PNLINK.EXE README.TXT PNLINK.ZIP <<'EOF'
import hashlib, sys
for algo, out in (("sha256", "SHA256SUMS"), ("md5", "MD5SUMS")):
    with open(out, "w") as f:
        for name in sys.argv[1:]:
            with open(name, "rb") as g:
                f.write("%s  %s\n" % (hashlib.new(algo, g.read()).hexdigest(), name))
EOF
)
ls -l "$rel"
cat "$rel/SHA256SUMS"
