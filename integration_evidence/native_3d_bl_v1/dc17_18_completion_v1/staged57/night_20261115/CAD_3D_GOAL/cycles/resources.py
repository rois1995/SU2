"""Report nested timings, cumulative process peaks and per-field transfer results."""
from collections import defaultdict
import csv
from pathlib import Path
import re
import sys

assert __debug__
path = Path(sys.argv[1])
text = (path/"run.log").read_text(errors="replace")
stages = defaultdict(lambda: defaultdict(list))
for match in re.finditer(r"NATIVE3D(?:_STAGE stage=(\w+))? rank=(\d+) [^\n]*", text):
    stage, rank = match.groups()
    row = dict(re.findall(r"(\w+)=([^ ]+)", match[0]))
    assert int(row["ranks"]) == 6 and int(row["rank"]) == int(rank)
    stages[stage or "remesh"][int(rank)].append(row)
with (path/"resources.csv").open("w") as stream:
    out = csv.writer(stream, lineterminator="\n")
    out.writerow(["stage", "occurrence", "max_s", "sum_s", "sum_of_peaks_MiB",
                  "tracked_MiB", "geometry_s", "solver_init_s", "transfer_s", "finalize_s"])
    for stage, groups in stages.items():
        assert sorted(groups) == list(range(6))
        assert len(set(map(len, groups.values()))) == 1
        for n, rows in enumerate(zip(*groups.values()), 1):
            total = [float(r['total']) for r in rows]
            peak = sum(int(r["process_peak_rss"]) for r in rows)
            tracked = ""
            if stage == "remesh":
                assert all(int(r["job_peak_rss"]) == peak and r["complete"] == "1" for r in rows)
                tracked = sum(int(r["tracked_bytes"]) for r in rows)/2**20
            times = [max(float(r[k]) for r in rows) if stage == "replace" else ""
                     for k in ("geometry", "solver", "transfer", "finalize")]
            out.writerow([stage, n, max(total), sum(total), peak/2**20, tracked, *times])
    peaks = [int((path/f"peak-{rank}.kib").read_text()) for rank in range(6)]
    assert min(peaks) > 0
    out.writerow(["CFD_exit", 1, "", "", sum(peaks)/1024] + [""]*5)

delta = text.split("Change of the integrals (sum of value x control volume),")
limits = re.findall(r"Turbulence values limited to the bounds of the solver: (\d+) .*?bounds steps: (\S+)\.", text)
fields = ["Density", "Momentum-x", "Momentum-y", "Momentum-z", "Energy", "Nu_Tilde"]
assert len(limits) == len(delta)-1 == len(stages["remesh"][0])
with (path/"transfer.csv").open("w") as stream:
    out = csv.writer(stream, lineterminator="\n")
    out.writerow(["event", *fields, "limited", "bounds_effect"])
    for n, block in enumerate(delta[1:], 1):
        diff = dict(line.strip().split(": ") for line in block.splitlines()[1:7])
        assert set(diff) == set(fields)
        out.writerow([n, *(float(diff[name]) for name in fields), *limits[n-1]])
