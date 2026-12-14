"""Summarise `hornet run --pacetest` windows (D0007 step 6): the 60 Hz player's pace against the original rate's.

    py -I tools/port/pace_summary.py RUN_DIR [RUN_DIR ...]

Each RUN_DIR holds a pacetest.tsv. Pace over all windows is weighted by distance (sum of the thirds' advance along the
original's move / sum of the original's move), the measure that maps to lap time; it is also given by contact class
(wall fields in neither window, the original's only, the 60 one's only, both), with a standard error from the windows'
spread. The across sign count says whether the 60 car ends on one side more often (a steering bias).
"""
import csv
import math
import sys


def load(dirs):
    rows = []
    for d in dirs:
        with open(f"{d}/pacetest.tsv", newline="") as f:
            rows += list(csv.DictReader(f, delimiter="\t"))
    return rows


def weighted(rows):
    dist = sum(float(r["dist"]) for r in rows)
    if dist <= 0:
        return float("nan"), float("nan")
    pace = sum(float(r["along"]) for r in rows) / dist
    # The standard error of a ratio of sums, from the windows' residuals.
    n = len(rows)
    if n < 2:
        return pace, float("nan")
    mean_d = dist / n
    res = [float(r["along"]) - pace * float(r["dist"]) for r in rows]
    var = sum(x * x for x in res) / (n - 1)
    return pace, math.sqrt(var / n) / mean_d


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    rows = load(sys.argv[1:])
    classes = {
        "all": rows,
        "no contact": [r for r in rows if r["walls_orig"] == "0" and r["walls_60"] == "0"],
        "original only": [r for r in rows if r["walls_orig"] != "0" and r["walls_60"] == "0"],
        "60 only": [r for r in rows if r["walls_orig"] == "0" and r["walls_60"] != "0"],
        "both": [r for r in rows if r["walls_orig"] != "0" and r["walls_60"] != "0"],
    }
    print(f"{'class':<14} {'windows':>7} {'pace':>8} {'se':>7} {'wall fields orig/60':>20}")
    for name, sel in classes.items():
        pace, se = weighted(sel)
        wo = sum(int(r["walls_orig"]) for r in sel)
        w6 = sum(int(r["walls_60"]) for r in sel)
        print(f"{name:<14} {len(sel):>7} {pace:>8.4f} {se:>7.4f} {wo:>9}/{w6:<9}")
    neg = sum(1 for r in rows if float(r["across"]) < -100000)
    pos = sum(1 for r in rows if float(r["across"]) > 100000)
    print(f"across beyond 100000: {neg} negative, {pos} positive")
    return 0


if __name__ == "__main__":
    sys.exit(main())
