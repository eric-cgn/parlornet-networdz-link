"""mkzip.py DAY OUT.ZIP FILE...: a ZIP of the files, stored (not compressed, so that
no zlib version changes a byte), under their own names, each dated DAY (YYYY-MM-DD)
at noon, with no extra fields, so that the same files always give the same archive. PKUNZIP 2.04g and the unzip
tools of Windows 3.1's time open it."""
import sys
import zipfile


def main():
    y, m, d = (int(x) for x in sys.argv[1].split("-"))
    with zipfile.ZipFile(sys.argv[2], "w") as z:
        for path in sys.argv[3:]:
            info = zipfile.ZipInfo(path.replace("\\", "/").rsplit("/", 1)[-1], (y, m, d, 12, 0, 0))
            info.compress_type = zipfile.ZIP_STORED
            info.create_system = 0      # MS-DOS
            info.external_attr = 0x20   # archive
            with open(path, "rb") as f:
                z.writestr(info, f.read())


if __name__ == "__main__":
    main()
