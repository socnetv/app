#!/usr/bin/env python3
"""Labels the format_detect manifest objectively (WS8 W8.7).

For every file in src/tools/baselines/format_detect/labels.tsv, loads the file with socnetv-cli
once per file type (1..11, with the option combinations the format needs) and records which loads
succeed with at least one node. The hand-assigned label must be among them; every other format that
also loads is the file's "ambiguous" entry, so ambiguity means what the parsers accept.

  SOCNETV_CLI=/path/to/socnetv-cli python3 -I scripts/format_detect_loads_as.py          # write manifest.tsv
  SOCNETV_CLI=/path/to/socnetv-cli python3 -I scripts/format_detect_loads_as.py --check  # compare with the committed one

Exit status: 0 on success, 1 if a label is not among the formats that load, or --check differs.
"""
import concurrent.futures
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "src", "data")
DIR = os.path.join(ROOT, "src", "tools", "baselines", "format_detect")

# FileType number -> registry id, as in src/graph/io/format_registry.cpp
IDS = {1: "graphml", 2: "pajek", 3: "adjacency", 4: "graphviz", 5: "ucinet", 6: "gml",
       7: "edgelist_weighted", 8: "edgelist_simple", 9: "twomode", 10: "gdelt_gkg", 11: "gdelt_events"}
# Extra options some formats need to load at all: adjacency with and without a label row,
# two-mode in each mode.
OPTIONS = {3: [["-l", "0"], ["-l", "1"]], 9: [["-m", "1"], ["-m", "2"]]}


def kv(text):
    out = {}
    for line in text.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            out.setdefault(k, v)
    return out


def loads(cli, path, number):
    """Returns (ok, nodes, options used) of the first option combination that loads."""
    for extra in OPTIONS.get(number, [[]]):
        try:
            r = subprocess.run([cli, "-i", path, "-f", str(number)] + extra, capture_output=True,
                               text=True, timeout=120)
        except subprocess.TimeoutExpired:
            continue
        values = kv(r.stdout)
        if values.get("LOAD_OK") == "1" and int(values.get("N", "0")) > 0:
            return True, int(values["N"]), " ".join(extra)
    return False, 0, ""


def read_labels():
    labels = []
    with open(os.path.join(DIR, "labels.tsv")) as fh:
        for line in fh:
            line = line.rstrip("\n")
            if line and not line.startswith("#"):
                name, fmt = line.split("\t")
                labels.append((name, fmt))
    return labels


def main():
    cli = os.environ.get("SOCNETV_CLI", "")
    if not cli or not os.access(cli, os.X_OK):
        print("ERROR: set SOCNETV_CLI to the socnetv-cli binary", file=sys.stderr)
        return 2
    labels = read_labels()
    jobs = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
        for name, _ in labels:
            for number in IDS:
                jobs[(name, number)] = pool.submit(loads, cli, os.path.join(DATA, name), number)
    failures = 0
    manifest = ["# file\texpected format\tother formats whose parser also loads the file\n"]
    print("%-70s %-18s %s" % ("file", "label", "also loads as"))
    for name, label in labels:
        ok = {IDS[n] for n in IDS if jobs[(name, n)].result()[0]}
        if label not in ok:
            failures += 1
            print("LABEL NOT LOADABLE: %s labelled %s, loads as %s" % (name, label, sorted(ok)))
        others = sorted(ok - {label})
        print("%-70s %-18s %s" % (name, label, ",".join(others) or "-"))
        manifest.append("%s\t%s\t%s\n" % (name, label, ",".join(others)))
    text = "".join(manifest)
    path = os.path.join(DIR, "manifest.tsv")
    if "--check" in sys.argv:
        with open(path) as fh:
            if fh.read() != text:
                print("MANIFEST DIFFERS from the committed manifest.tsv")
                failures += 1
    else:
        with open(path, "w") as fh:
            fh.write(text)
    print("FILES=%d LABEL_FAILURES=%d" % (len(labels), failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
