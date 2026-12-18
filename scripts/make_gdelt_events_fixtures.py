#!/usr/bin/env python3
"""Regenerates the synthetic GDELT 2.0 Event fixtures used by the `gdelt` kernel (-f 11).

Run from the repository root:  python3 scripts/make_gdelt_events_fixtures.py

  src/data/GDELT_Events_Synthetic.export.CSV        the main fixture (61 tab-separated columns)
  src/data/GDELT_Events_Synthetic_part1.export.CSV  rows 1-12 of the fixture
  src/data/GDELT_Events_Synthetic_part2.export.CSV  rows 12 to the end (row 12 is in both parts)
  src/data/gdelt_event_slots/20261211180000.export.CSV.zip, 20261211181500.export.CSV.zip
                                                    the two parts, zipped and named like GDELT slots

The rows are made up. They cover, in one place: events in both directions between the same actors;
the same pair under different codes (USAGOV -> CHNGOV and USA -> CHN, merged at country level);
actors without a country; a mean Goldstein of exactly 0; an event with a missing actor, with the
same actor on both sides, with a repeated GlobalEventID, with a non-numeric Goldstein scale, tone
or NumMentions; root and non-root events; all four quad classes; one code with several names
(including a tie between two names); and a line with too few columns.
"""
import os
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

COLUMNS = 61


def event(eid, a1, a2, *, n1="", n2="", c1="", c2="", t1="", t2="", root="1", quad="1",
          gold="1.0", ment="1", tone="0.0", code="010", url=None):
    """One event row with the columns the builder reads filled in and the rest plausible."""
    row = [""] * COLUMNS
    row[0] = eid
    row[1] = "20261211"
    row[2] = "202612"
    row[3] = "2026"
    row[4] = "2026.9500"
    row[5], row[6], row[7], row[12] = a1, n1, c1, t1
    row[15], row[16], row[17], row[22] = a2, n2, c2, t2
    row[25] = root
    row[26] = code
    row[27] = code
    row[28] = code[:2]
    row[29] = quad
    row[30] = gold
    row[31] = ment
    row[32] = "1"
    row[33] = ment if ment.isdigit() else "1"
    row[34] = tone
    row[59] = "20261211180000"
    row[60] = url or "https://example.org/news/" + eid
    return "\t".join(row)


US, CN = dict(c1="USA", n1="UNITED STATES"), dict(c2="CHN", n2="CHINA")

ROWS = [
    # 1-4: USA -> CHN, mixed quad classes, one without a tone, one non-root
    event("1001", "USA", "CHN", **US, **CN, quad="3", gold="-4.0", ment="3", tone="-2.5", code="130"),
    event("1002", "USA", "CHN", **US, **CN, quad="3", gold="-2.0", ment="1", tone="-3.0", root="0", code="111"),
    event("1003", "CHN", "USA", c1="CHN", n1="CHINA", c2="USA", n2="UNITED STATES",
          quad="1", gold="3.0", ment="2", tone="1.0", code="040"),
    event("1004", "USA", "CHN", **US, **CN, quad="2", gold="4.0", ment="5", tone="", code="070"),
    # 5-6: the same countries under role codes
    event("1005", "USAGOV", "CHNGOV", c1="USA", n1="PRESIDENT", t1="GOV", c2="CHN", n2="PREMIER", t2="GOV",
          quad="1", gold="1.0", ment="4", tone="0.5", code="036"),
    event("1006", "USAGOV", "CHNGOV", c1="USA", n1="WHITE HOUSE", t1="GOV", c2="CHN", n2="PREMIER", t2="GOV",
          quad="3", gold="-1.0", ment="2", tone="-1.5", code="112"),
    # 7-8: roles with no country; the mean Goldstein is exactly 0
    event("1007", "GOV", "LEG", n1="MINISTER", t1="GOV", n2="PARLIAMENT", t2="LEG",
          quad="1", gold="2.0", ment="1", tone="1.0", code="051"),
    event("1008", "GOV", "LEG", n1="MINISTER", t1="GOV", n2="PARLIAMENT", t2="LEG",
          quad="3", gold="-2.0", ment="1", tone="-1.0", root="0", code="114"),
    # 9-10: a missing actor; the same actor on both sides
    event("1009", "FRA", "", c1="FRA", n1="FRANCE", quad="1", gold="3.0", ment="1", tone="0.0"),
    event("1010", "FRA", "FRA", c1="FRA", n1="FRANCE", c2="FRA", n2="PARIS", quad="1", gold="1.0"),
    # 11: a repeated GlobalEventID (different content): ignored
    event("1001", "USA", "CHN", **US, **CN, quad="4", gold="-9.0", ment="9", tone="-9.0", code="190"),
    # 12: DEU -> FRA, one code with several names (GERMANY twice, BERLIN once)
    event("1012", "DEU", "FRA", c1="DEU", n1="GERMANY", c2="FRA", n2="FRANCE",
          quad="2", gold="6.0", ment="2", tone="2.0", code="060"),
    # 13-14: a non-numeric Goldstein scale; a non-numeric NumMentions
    event("1013", "DEU", "FRA", c1="DEU", n1="BERLIN", c2="FRA", n2="FRANCE",
          quad="2", gold="n/a", ment="3", tone="1.0", code="060"),
    event("1014", "DEU", "FRA", c1="DEU", n1="GERMANY", c2="FRA", n2="FRANCE",
          quad="2", gold="5.0", ment="many", tone="x", code="060"),
    # 15-16: an international organization and a conflict; a name tie (ALPHA vs BETA)
    event("1015", "UNO", "SYR", c1="", n1="UNITED NATIONS", t1="IGO", c2="SYR", n2="SYRIA",
          quad="4", gold="-8.0", ment="7", tone="-6.0", code="190"),
    event("1016", "UNO", "SYR", n1="UN COUNCIL", t1="IGO", c2="SYR", n2="SYRIA",
          quad="3", gold="-5.0", ment="1", tone="-4.0", code="172"),
    event("1017", "SYR", "UNO", c1="SYR", n1="SYRIA", n2="ALPHA", t2="IGO",
          quad="1", gold="1.0", ment="1", tone="0.0", code="030"),
    event("1018", "SYR", "UNO", c1="SYR", n1="SYRIA", n2="BETA", t2="IGO",
          quad="1", gold="1.0", ment="1", tone="0.0", code="030"),
    # 19: a single event, for the minimum-events filter
    event("1019", "CHN", "RUS", c1="CHN", n1="CHINA", c2="RUS", n2="RUSSIA",
          quad="2", gold="7.0", ment="1", tone="2.0", code="061"),
    # 20: an unreadable line (too few columns); the file goes on
    "this line has far too few columns\tat all",
    # 21: a non-root event with a country on one side only
    event("1021", "RUS", "UKR", c1="RUS", n1="RUSSIA", c2="", n2="UKRAINIAN", t2="GOV",
          quad="4", gold="-10.0", ment="20", tone="-8.0", root="0", code="193"),
]


def main():
    data_dir = os.path.join(ROOT, "src", "data")
    slots_dir = os.path.join(data_dir, "gdelt_event_slots")
    os.makedirs(slots_dir, exist_ok=True)

    lines = [r + "\n" for r in ROWS]
    full = "".join(lines).encode("utf-8")
    part1 = "".join(lines[:12]).encode("utf-8")
    part2 = "".join(lines[11:]).encode("utf-8")

    def build(entry, payload):
        import io
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
            info = zipfile.ZipInfo(entry, date_time=(2026, 12, 11, 18, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, payload)
        return buf.getvalue()

    outputs = {
        os.path.join(data_dir, "GDELT_Events_Synthetic.export.CSV"): full,
        os.path.join(data_dir, "GDELT_Events_Synthetic_part1.export.CSV"): part1,
        os.path.join(data_dir, "GDELT_Events_Synthetic_part2.export.CSV"): part2,
        os.path.join(slots_dir, "20261211180000.export.CSV.zip"): build("20261211180000.export.CSV", part1),
        os.path.join(slots_dir, "20261211181500.export.CSV.zip"): build("20261211181500.export.CSV", part2),
    }
    for path, payload in outputs.items():
        with open(path, "wb") as f:
            f.write(payload)
        print("wrote", os.path.relpath(path, ROOT))


if __name__ == "__main__":
    main()
