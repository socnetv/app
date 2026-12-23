#!/usr/bin/env python3
"""Independent check of the file format detection (WS8 W8.7).

A from-scratch classifier written in Python that shares no code with SocNetV. It applies the
signature table of docs/roadmaps/roadmap_ws8_io_layer_stabilization.md ("Format signatures (W8.7)")
and must agree with:

  1. the manifest's label for each of the 85 files of src/data/;
  2. the top candidate of `socnetv-cli --kernel format_detect` for each of them;
  3. `socnetv-cli --detect-format` on run-time variants of every file (byte order marks, UTF-16/32,
     CRLF and CR line endings, swapped extensions).

For the files that the parsers also accept as other formats (the manifest's third column), the label
only has to be among the classifier's plausible formats, as in the kernel.

  SOCNETV_CLI=/path/to/socnetv-cli python3 -I scripts/format_detect_independent.py [--no-variants]

Exit status 0 if everything agrees, 1 otherwise, 2 on a usage error.
"""
import codecs
import concurrent.futures
import json
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "src", "data")
BASE = os.path.join(ROOT, "src", "tools", "baselines", "format_detect")

MAGIC = [  # (prefix, name, kind)
    (b"\x1f\x8b", "gzip", "nottext"), (b"\xfd7zXZ\x00", "xz", "nottext"),
    (b"7z\xbc\xaf\x27\x1c", "7-zip", "nottext"), (b"\x28\xb5\x2f\xfd", "zstd", "nottext"),
    (b"%PDF-", "PDF", "nottext"), (b"\x89PNG\r\n\x1a\n", "PNG", "nottext"), (b"\xff\xd8\xff", "JPEG", "nottext"),
    (b"GIF87a", "GIF", "nottext"), (b"GIF89a", "GIF", "nottext"), (b"SQLite format 3\x00", "SQLite", "nottext"),
    (b"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1", "OLE2", "nottext"), (b"\x7fELF", "ELF", "nottext"),
    (b"\xcf\xfa\xed\xfe", "Mach-O", "nottext"), (b"\xce\xfa\xed\xfe", "Mach-O", "nottext"),
    (b"\xfe\xed\xfa\xce", "Mach-O", "nottext"), (b"\xfe\xed\xfa\xcf", "Mach-O", "nottext"),
    (b"\xca\xfe\xba\xbe", "Mach-O", "nottext"),
]
COMMENT = ("#", "%", "//", "/*")
RESERVED_ANYWHERE = re.compile(r"vertices|network|graph|digraph|dl n|list|graphml|xml", re.I)


def number(token):
    try:
        float(token)
        return token.strip() != ""
    except ValueError:
        return False


def decode(data):
    """Returns the text, or None if the bytes are not text."""
    if data.startswith(codecs.BOM_UTF32_LE) or data.startswith(codecs.BOM_UTF32_BE):
        return data.decode("utf-32", errors="replace")
    if data.startswith(codecs.BOM_UTF16_LE) or data.startswith(codecs.BOM_UTF16_BE):
        return data.decode("utf-16", errors="replace")
    if data.startswith(codecs.BOM_UTF8):
        data = data[3:]
    elif len(data) >= 4:
        pairs = min(len(data), 4096) // 2
        odd = sum(1 for i in range(pairs) if data[2 * i + 1] == 0)
        even = sum(1 for i in range(pairs) if data[2 * i] == 0)
        if odd > 0.8 * pairs and even <= 0.01 * pairs:
            return data.decode("utf-16-le", errors="replace")
        if even > 0.8 * pairs and odd <= 0.01 * pairs:
            return data.decode("utf-16-be", errors="replace")
    head = data[:4096]
    if b"\x00" in head or sum(1 for b in head if b < 32 and b not in (9, 10, 12, 13)) * 10 > len(head):
        return None
    try:
        return data.decode("utf-8")
    except UnicodeDecodeError:
        return data.decode("latin-1")


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return "\n".join(l for l in text.splitlines()
                     if not l.lstrip().startswith(("#", "%")) and not l.lstrip().startswith("//"))


def classify(data, name):
    """Returns (primary, plausible): a registry id (or 'unsupported'/'nottext'/'empty'), and the set
    of ids the content allows."""
    if not data:
        return "empty", set()
    bom = data.startswith((codecs.BOM_UTF8, codecs.BOM_UTF16_LE, codecs.BOM_UTF16_BE))
    if not bom:
        if data[:4] in (b"PK\x03\x04", b"PK\x05\x06", b"PK\x07\x08"):
            entry = data[30:30 + (data[26] | data[27] << 8)].decode("utf-8", "replace") if data[:4] == b"PK\x03\x04" else ""
            low = entry.lower()
            if low.endswith(".export.csv"):
                return "gdelt_events", {"gdelt_events"}
            if low.endswith(".gkg.csv"):
                return "gdelt_gkg", {"gdelt_gkg"}
            return "unsupported", set()
        for prefix, _, kind in MAGIC:
            if data.startswith(prefix):
                return kind, set()
        if data.startswith(b"BZh") and len(data) > 3 and data[3:4] in b"123456789":
            return "nottext", set()
        if data.startswith(b"MZ") and b"\x00" in data[:64]:
            return "nottext", set()
    text = decode(data)
    if text is None:
        return "nottext", set()
    if text.startswith("\ufeff"):
        text = text[1:]

    stripped = text.lstrip()
    if stripped.startswith("<"):
        rest = stripped
        while True:
            m = re.match(r"\s*(<\?.*?\?>|<!--.*?-->|<!doctype(?:[^>\[]|\[.*?\])*>)", rest, re.S | re.I)
            if not m:
                break
            rest = rest[m.end():]
        m = re.match(r"\s*<([\w.-]+:)?([\w.-]+)", rest)
        if m:
            return ("graphml", {"graphml"}) if m.group(2).lower() == "graphml" else ("unsupported", set())
        return "weak", set()
    if stripped[:1] in "{[":
        try:
            json.loads(text)
            return "unsupported", set()
        except ValueError:
            if re.match(r'[\[{]\s*["{\[\]}0-9]', stripped):
                return "unsupported", set()

    lines = [l.strip() for l in re.split(r"\r\n|\r|\n", text)]
    significant = [l for l in lines if l and not l.startswith(COMMENT)]
    if not significant:
        return "weak", set()
    first = " ".join(significant[0].split())
    low = first.lower()
    if low.startswith(("*network", "*vertices")):
        return "pajek", {"pajek"}
    if low.startswith(("*node data", "*tie data", "nodedef>")):
        return "unsupported", set()
    if re.match(r"dl(?![a-z0-9_])", low):
        return "ucinet", {"ucinet"}
    bare = strip_comments(text)
    if re.match(r"\s*(strict\s+)?(di)?graph\s*(\"[^\"]*\"|[\w.]+)?\s*\{", bare, re.I):
        return "graphviz", {"graphviz"}
    if re.match(r"\s*((creator|version|comment)\s+(\"[^\"]*\"|\S+)\s+)*graph\s*\[", bare, re.I):
        return "gml", {"gml"}

    # GDELT (tab separated, no header)
    raw_first = next(l for l in re.split(r"\r\n|\r|\n", text) if l.strip() and not l.strip().startswith(COMMENT))
    fields = raw_first.split("\t")
    cut = len(data) > 65536 and len(significant) == 1
    if re.fullmatch(r"\d{14}-\d+", fields[0]) and (len(fields) >= 27 or (cut and len(fields) >= 11)):
        return "gdelt_gkg", {"gdelt_gkg"}
    if fields[0].isdigit() and len(fields) >= 61:
        return "gdelt_events", {"gdelt_events"}
    if cut and fields[0].isdigit() and len(fields) >= 11 and len(fields) > 1 and re.fullmatch(r"\d{8}", fields[1]):
        return "gdelt_events", {"gdelt_events"}

    return classify_table(significant, text, name, len(data) > 65536)


def classify_table(significant, text, name, cut):
    rows = significant[:200]
    if cut and len(rows) > 1 and not text.endswith(("\n", "\r")):
        rows = rows[:-1]

    def split(row, d):
        return [f.strip() for f in (row.split() if d == " " else row.split(d))]

    best = (" ", 0, 0.0)
    for d in ("\t", ";", ",", " "):
        counts = {}
        for r in rows:
            counts[len(split(r, d))] = counts.get(len(split(r, d)), 0) + 1
        modal = max(counts, key=lambda k: (counts[k], k))
        share = counts[modal] / len(rows)
        if modal >= 2 and share >= 0.9:
            best = (d, modal, share)
            break
    else:
        counts = {}
        for r in rows:
            counts[len(split(r, " "))] = counts.get(len(split(r, " ")), 0) + 1
        modal = max(counts, key=lambda k: (counts[k], k))
        best = (" ", modal, counts[modal] / len(rows))
    d, C, share = best
    table = [split(r, d) for r in rows]
    R = len(table)
    consistent = share > 0.999
    numeric = all(number(f) for r in table for f in r)
    binary = numeric and all(f in ("0", "1") for r in table for f in r)
    plausible = set()
    first_reserved = RESERVED_ANYWHERE.search(" ".join(rows[0].split())) is not None or " ".join(rows[0].split()).lower() in ("dl",)
    adjacency_reserved = any(re.match(r"(\*vertices|\*arcs|\*edges|\*network|graph|digraph|dl|list|<graphml|<\?xml)", " ".join(r.split()), re.I) for r in rows[:11])
    two_reserved = any(RESERVED_ANYWHERE.search(" ".join(r.split())) for r in rows)
    header = (not numeric and consistent and C >= 2 and R >= 2 and all(not number(f) for f in table[0])
              and all(number(f) for r in table[1:] for f in r))
    if header:
        return "weak", set()
    if numeric and consistent and C >= 2:
        if not adjacency_reserved and (R == C or (cut and R < C)):
            plausible.add("adjacency")
        if not two_reserved and R != C:
            plausible.add("twomode")
        if not first_reserved and C == 3:
            plausible.add("edgelist_weighted")
        if not first_reserved:
            plausible.add("edgelist_simple")
    elif consistent and C == 3 and not first_reserved and all(number(r[2]) for r in table):
        plausible |= {"edgelist_weighted", "edgelist_simple"}
    elif consistent and C == 2 and not first_reserved:
        plausible.add("edgelist_simple")
    elif not first_reserved and R >= 2 and max(len(r) for r in table) >= 2:
        prose = sum(1 for r in table for f in r if f[-1:] in ".:!?,") * 10 > sum(len(r) for r in table) \
            or any(len(f) > 40 for r in table for f in r)
        if not prose:
            plausible.add("edgelist_simple")
    # A square numeric table with a few rows of another length: an adjacency matrix with a damaged row.
    ragged_adj = (numeric and not consistent and not cut and not adjacency_reserved and C >= 2 and R >= 3
                  and R == C and share >= 0.6)
    if ragged_adj:
        plausible.add("adjacency")
    if not plausible:
        return "weak", set()
    # Primary: the shape decides; the extension breaks ties between the formats it allows.
    ext = name.lower().rsplit(".", 1)[-1] if "." in name else ""
    by_ext = {"adj": "adjacency", "sm": "adjacency", "csv": "adjacency", "txt": "adjacency", "lst": "edgelist_simple",
              "list": "edgelist_simple", "wlst": "edgelist_weighted", "wlist": "edgelist_weighted", "2sm": "twomode",
              "aff": "twomode"}.get(ext)
    if numeric and R == C and C >= 2 and "adjacency" in plausible:
        primary = "adjacency"
        if C <= 3 and by_ext in plausible and by_ext != "adjacency":
            primary = by_ext
    elif "twomode" in plausible and (binary or C != 3) and not (C == 2 and binary):
        primary = "twomode"
    elif "edgelist_weighted" in plausible and not binary:
        primary = "edgelist_weighted"
    elif C == 3 and "edgelist_weighted" in plausible and R == 3:
        primary = "edgelist_weighted"
    else:
        primary = "edgelist_simple" if "edgelist_simple" in plausible else sorted(plausible)[0]
    if by_ext in plausible and numeric and not (R == C and C > 3):
        primary = by_ext if by_ext != "adjacency" or R == C else primary
    if ragged_adj:
        primary = by_ext if (by_ext in plausible and by_ext != "adjacency") else "adjacency"
    return primary, plausible


def variants(raw):
    out = {"utf8_bom": codecs.BOM_UTF8 + raw}
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError:
        text = None
    if text is not None:
        out["utf16le_bom"] = codecs.BOM_UTF16_LE + text.encode("utf-16-le")
        out["utf16be_bom"] = codecs.BOM_UTF16_BE + text.encode("utf-16-be")
        out["utf16le"] = text.encode("utf-16-le")
        out["utf16be"] = text.encode("utf-16-be")
        out["utf32le_bom"] = codecs.BOM_UTF32_LE + text.encode("utf-32-le")
        out["utf32be_bom"] = codecs.BOM_UTF32_BE + text.encode("utf-32-be")
    base = raw.replace(b"\r\n", b"\n")
    out["crlf"] = base.replace(b"\n", b"\r\n")
    out["cr"] = base.replace(b"\n", b"\r")
    return out


def run_cli(cli, args):
    r = subprocess.run([cli] + args, capture_output=True, text=True, timeout=300)
    kv = {}
    for line in r.stdout.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            kv.setdefault(k, v)
    return kv


def main():
    cli = os.environ.get("SOCNETV_CLI", "")
    if not cli or not os.access(cli, os.X_OK):
        print("ERROR: set SOCNETV_CLI to the socnetv-cli binary", file=sys.stderr)
        return 2
    rows = []
    with open(os.path.join(BASE, "manifest.tsv")) as fh:
        for line in fh:
            if line.strip() and not line.startswith("#"):
                p = line.rstrip("\n").split("\t")
                rows.append((p[0], p[1], [x for x in p[2].split(",") if x] if len(p) > 2 else []))
    with open(os.path.join(BASE, "format_detect__V12.json")) as fh:
        kernel = {e["file"]: e for e in json.load(fh)["manifest"]["entries"]}

    bad = 0
    contents = {}
    for name, label, ambiguous in rows:
        with open(os.path.join(DATA, name), "rb") as fh:
            raw = fh.read()
        contents[name] = raw
        primary, plausible = classify(raw, name)
        ok = primary == label or (ambiguous and label in plausible)
        k_top = kernel[name]["candidates"][0].split(":")[0] if kernel[name]["candidates"] else ""
        agree = k_top == primary or (ambiguous and k_top in plausible)
        if not ok:
            bad += 1
            print("DISAGREES WITH LABEL: %s label=%s classifier=%s %s" % (name, label, primary, sorted(plausible)))
        if not agree:
            bad += 1
            print("DISAGREES WITH KERNEL: %s kernel=%s classifier=%s %s" % (name, k_top, primary, sorted(plausible)))
    print("MANIFEST_FILES=%d" % len(rows))

    cases = 0
    if "--no-variants" not in sys.argv:
        jobs = []
        with tempfile.TemporaryDirectory() as td:
            for i, (name, label, ambiguous) in enumerate(rows):
                raw = contents[name]
                matrix = label in ("adjacency", "twomode", "edgelist_simple", "edgelist_weighted")
                items = list(variants(raw).items())
                for ext in (".csv", ".txt", ".xyz", ""):
                    items.append(("ext" + ext, raw))
                if matrix:
                    for ext in (".adj", ".lst", ".wlst", ".2sm"):
                        items.append(("ext" + ext, raw))
                for vname, data in items:
                    fname = ("renamed" + vname[3:]) if vname.startswith("ext") else name
                    path = os.path.join(td, "%d_%s_%s" % (i, vname, fname))
                    os.makedirs(os.path.dirname(path), exist_ok=True)
                    d2 = os.path.join(td, "%d_%s" % (i, vname))
                    os.makedirs(d2, exist_ok=True)
                    path = os.path.join(d2, fname)
                    with open(path, "wb") as fh:
                        fh.write(data)
                    jobs.append((name, label, ambiguous, matrix, vname, fname, data, path))
            with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
                futures = [pool.submit(run_cli, cli, ["--detect-format", "-i", j[7]]) for j in jobs]
                for j, fut in zip(jobs, futures):
                    name, label, ambiguous, matrix, vname, fname, data, path = j
                    cases += 1
                    primary, plausible = classify(data, fname)
                    k = fut.result()
                    kcands = [c.split(":")[0] for c in k.get("DETECT_CANDIDATES", "").split(",") if c]
                    # classifier against the label
                    ok_label = (label in plausible) if matrix else (primary == label)
                    # kernel (CLI) against the classifier
                    if matrix:
                        agree = label in kcands and label in plausible
                    else:
                        agree = bool(kcands) and kcands[0] == primary
                    if not ok_label or not agree:
                        bad += 1
                        print("VARIANT %s %s: label=%s classifier=%s cli=%s" % (name, vname, label, primary, kcands[:3]))
    print("VARIANT_CASES=%d" % cases)

    # Damaged matrices: every adjacency file with its second data row shortened by one field. The
    # classifier and the CLI must agree on the top format, and some of them must come out as adjacency.
    ragged_cases = ragged_adjacency = 0
    with tempfile.TemporaryDirectory() as td:
        for i, (name, label, ambiguous) in enumerate(rows):
            if label != "adjacency":
                continue
            try:
                text = contents[name].decode("utf-8")
            except UnicodeDecodeError:
                continue
            lines = text.split("\n")
            data_idx = [k for k, l in enumerate(lines) if l.strip() and not l.strip().startswith(COMMENT)]
            if len(data_idx) < 3:
                continue
            k = data_idx[1]
            parts = lines[k].rstrip("\r").rsplit(None, 1)
            if len(parts) < 2:
                continue
            lines[k] = parts[0]
            for ext in ("", ".txt", ".adj"):
                fname = os.path.splitext(name)[0] + "_ragged" + (ext or os.path.splitext(name)[1])
                d2 = os.path.join(td, "%d%s" % (i, ext or "x"))
                os.makedirs(d2, exist_ok=True)
                path = os.path.join(d2, fname)
                data = "\n".join(lines).encode("utf-8")
                with open(path, "wb") as fh:
                    fh.write(data)
                primary, plausible = classify(data, fname)
                kv = run_cli(cli, ["--detect-format", "-i", path])
                kcands = [c.split(":")[0] for c in kv.get("DETECT_CANDIDATES", "").split(",") if c]
                ragged_cases += 1
                ragged_adjacency += primary == "adjacency"
                if not kcands or kcands[0] != primary:
                    bad += 1
                    print("RAGGED %s: classifier=%s cli=%s" % (fname, primary, kcands[:3]))
    if ragged_adjacency == 0:
        bad += 1
        print("RAGGED: no damaged matrix was classified as adjacency")
    print("RAGGED_CASES=%d" % ragged_cases)
    print("RAGGED_AS_ADJACENCY=%d" % ragged_adjacency)
    print("DISAGREEMENTS=%d" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
