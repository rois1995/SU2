"""Preserve individual M6 stages even if SGE stops before the last restart."""
import csv
import hashlib
import math
from pathlib import Path
import re
import sys

assert __debug__
case = Path(sys.argv[1])
text = (case / "run.log").read_text(errors="replace")
with (case / "history.csv").open() as f:
    names, *data = csv.reader(f, skipinitialspace=True)
assert all(len(row) == len(names) and all(math.isfinite(float(x)) for x in row) for row in data)
for cycle, expected in enumerate((20, 500, 500)):
    group = [int(row[names.index("Inner_Iter")]) for row in data if int(row[names.index("Adap_Cycle")]) == cycle]
    assert group == list(range(len(group))) and 0 < len(group) <= expected
    print("CFD", cycle, len(group), "/", expected)
    if cycle != 2:
        assert len(group) == expected
assert [int(row[names.index("Adap_Iter")]) for row in data] == list(range(len(data)))
summary = "NATIVE3D_TIMER_SUMMARY root=remesh boundary=final "
parts = text.replace(summary, "\n" + summary).split("Cycle 1 of 2:")
assert len(parts) == 2 and "Cycle 2 of 2:" in parts[1]
peak = [0] * 6
for stage, name in zip(parts, ("fresh", "memory")):
    def rows(prefix):
        return [dict(re.findall(r"(\w+)=([^ ]+)", line)) for line in stage.splitlines() if line.startswith(prefix)]

    native, timers = rows("NATIVE3D rank="), rows(summary)
    for group in (native, timers):
        assert sorted(int(row["rank"]) for row in group) == list(range(6))
    for row in native + rows("NATIVE3D_STAGE "):
        if "process_peak_rss" in row:
            rank = int(row["rank"])
            peak[rank] = max(peak[rank], int(row["process_peak_rss"]))
    rss = sum(int(row["process_peak_rss"]) for row in native)
    assert all(int(row["job_peak_rss"]) == rss and row["complete"] == "1" for row in native)
    wall = max(float(row["total"]) for row in native)
    fraction = min(float(row["coverage"]) for row in timers)
    assert all(row["fixedstorage"] == "4120" for row in timers)
    assert wall <= 5400 and fraction >= .95 and rss <= 19073 * 2**20
    bl, = rows("NATIVE3D_LOCAL_BL stage=")
    assert bl["base_source"] == name and bl["h9_passed"] == "1" and bl["h9_failed"] == "0"
    assert stage.count("Distributed conservative transfer on 6 rank(s)") == 1
    assert stage.count("States not admissible after the projection (stage 1 predicate, k_lo floor with SST): 0;") == 1
    print(name, "native s", wall, "MiB", rss / 2**20, "coverage", fraction,
          "cells", native[0]["final"], "H9", bl["h9_faces"], "layers", bl["layers"])
    print("sampled rank peaks through replacement MiB", sum(peak) / 2**20)
assert sum(peak) <= 19073 * 2**20
success = "Exit Success (SU2_CFD)" in text
print("solver success", success, "history rows", len(data))
baseline = (case / "baseline.sha256").read_text().splitlines()
assert len(baseline) == 8
payload = case / ("payloads.sha256" if success else "partial.sha256")
actual = {f: h for h, f in map(str.split, payload.read_text().splitlines())}
for file in ("history.csv", "run.log"):
    assert hashlib.sha256((case / file).read_bytes()).hexdigest() == actual[file]
for h, f in map(str.split, baseline):
    print(f, "missing" if f not in actual else "same" if actual[f] == h else "different")
if not success or len(data) != 1020:
    sys.exit("Incomplete run")
