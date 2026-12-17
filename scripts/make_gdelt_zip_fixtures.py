#!/usr/bin/env python3
"""Regenerates the small .zip fixtures in src/data/gdelt_zip/ used by the `gdelt` kernel.

Run from the repository root:  python3 scripts/make_gdelt_zip_fixtures.py

Each fixture exercises one outcome of GdeltZip::extractDataFile(). Archive headers use a fixed
timestamp. The compressed bytes of valid.zip can differ between zlib versions; the kernel's
baseline records the SHA-256 of the extracted data, which does not.

  valid.zip                   one entry holding src/data/GDELT_GKG_Synthetic.gkg.csv   -> Ok
  truncated.zip               valid.zip cut in half                                    -> NotAnArchive
  bad_crc.zip                 stored CRC-32 flipped                                    -> CrcMismatch
  two_entries.zip             two files                                                -> UnexpectedLayout
  directory_only.zip          one directory entry                                      -> UnexpectedLayout
  encrypted_flag.zip          encryption bit set in the headers                        -> Unsupported
  declared_size_over_cap.zip  header claims about 2 GiB of data                        -> TooLarge
  not_a_zip.zip               plain text, not an archive                               -> NotAnArchive

It also writes the inputs of the multi-file cases:
  src/data/GDELT_GKG_Synthetic_part1.gkg.csv   rows 1-6 of the synthetic file
  src/data/GDELT_GKG_Synthetic_part2.gkg.csv   rows 6 to the end (row 6 appears in both parts)
  src/data/gdelt_slots/20261211180000.gkg.csv.zip, 20261211181500.gkg.csv.zip
                                               the two parts, zipped and named like GDELT slot files
"""
import os
import struct
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "src", "data", "gdelt_zip")
SOURCE = os.path.join(ROOT, "src", "data", "GDELT_GKG_Synthetic.gkg.csv")
DATE = (1980, 1, 1, 0, 0, 0)
ENTRY = "20260101000000.gkg.csv"


def build(entries):
    """entries: list of (name, bytes). A name ending in '/' is a directory."""
    import io
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in entries:
            info = zipfile.ZipInfo(name, DATE)
            info.compress_type = zipfile.ZIP_DEFLATED
            if name.endswith("/"):
                info.external_attr = 0o40755 << 16
            z.writestr(info, data)
    return buf.getvalue()


def patch(raw, local_off, central_off, fn):
    """Applies fn(bytearray, header_start, offset) to the first local and central headers."""
    b = bytearray(raw)
    for sig, off in ((b"PK\x03\x04", local_off), (b"PK\x01\x02", central_off)):
        fn(b, b.find(sig), off)
    return bytes(b)


def main():
    os.makedirs(OUT, exist_ok=True)
    payload = open(SOURCE, "rb").read()
    valid = build([(ENTRY, payload)])

    def flip_crc(b, i, off):
        struct.pack_into("<I", b, i + off, struct.unpack_from("<I", b, i + off)[0] ^ 0xFFFFFFFF)

    def set_encrypted(b, i, off):
        struct.pack_into("<H", b, i + off, struct.unpack_from("<H", b, i + off)[0] | 1)

    def huge_size(b, i, off):
        struct.pack_into("<I", b, i + off, 0x7FFFFFF0)

    files = {
        "valid.zip": valid,
        "truncated.zip": valid[: len(valid) // 2],
        "bad_crc.zip": patch(valid, 14, 16, flip_crc),
        "two_entries.zip": build([("a.gkg.csv", b"a\n"), ("b.gkg.csv", b"b\n")]),
        "directory_only.zip": build([("folder/", b"")]),
        "encrypted_flag.zip": patch(valid, 6, 8, set_encrypted),
        "declared_size_over_cap.zip": patch(valid, 22, 24, huge_size),
        "not_a_zip.zip": b"This is not a zip archive.\n",
    }
    for name, data in files.items():
        with open(os.path.join(OUT, name), "wb") as f:
            f.write(data)
        print("%-28s %6d bytes" % (name, len(data)))

    lines = payload.splitlines(keepends=True)
    part1, part2 = b"".join(lines[:6]), b"".join(lines[5:])
    data_dir = os.path.join(ROOT, "src", "data")
    slots_dir = os.path.join(data_dir, "gdelt_slots")
    os.makedirs(slots_dir, exist_ok=True)
    extra = {
        os.path.join(data_dir, "GDELT_GKG_Synthetic_part1.gkg.csv"): part1,
        os.path.join(data_dir, "GDELT_GKG_Synthetic_part2.gkg.csv"): part2,
        os.path.join(slots_dir, "20261211180000.gkg.csv.zip"): build([("20261211180000.gkg.csv", part1)]),
        os.path.join(slots_dir, "20261211181500.gkg.csv.zip"): build([("20261211181500.gkg.csv", part2)]),
    }
    for path, data in extra.items():
        with open(path, "wb") as f:
            f.write(data)
        print("%-28s %6d bytes" % (os.path.relpath(path, ROOT), len(data)))


if __name__ == "__main__":
    sys.exit(main())
