"""Report nested timings, cumulative process peaks and per-field transfer results."""
from collections import defaultdict
import csv
from pathlib import Path
import re
import sys

assert __debug__
path = Path(sys.argv[1])
text = (path/"run.log").read_text(errors="replace")
# MPI stdout can insert complete timer records inside total or next to its trailing space.
# Join only the two matching fragments and retain the original timer records.
text, joined = re.subn(r"^(NATIVE3D_STAGE stage=\w+ rank=\d+ ranks=\d+ time_iter=\d+ total=[0-9.eE+-]+ ?)"
                       r"((?:NATIVE3D_TIMER(?:_SUMMARY)? root=[^\n]+\n)+)"
                       r"([0-9.eE+-]* ?other=\S+ cpu=\S+ cpu_other=\S+ process_peak_rss=\d+[^\n]*\n)",
                       r"\1\3\2", text, flags=re.MULTILINE)
if joined:
    print("stage records rejoined across timer output", joined)
stages = defaultdict(lambda: defaultdict(list))
for match in re.finditer(r"NATIVE3D(?:_STAGE stage=(\w+))? rank=(\d+) [^\n]*", text):
    stage, rank = match.groups()
    row = dict(re.findall(r"(\w+)=([^ ]+)", match[0]))
    assert int(row["ranks"]) == 6 and int(row["rank"]) == int(rank)
    stages[stage or "remesh"][int(rank)].append(row)
incomplete = []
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
            name = stage
            if stage == "remesh":
                assert all(int(r["job_peak_rss"]) == peak for r in rows)
                status, = {r["complete"] for r in rows}
                assert status in ("0", "1")
                if status == "0":
                    name = "remesh_incomplete"
                    incomplete.append(n)
                tracked = sum(int(r["tracked_bytes"]) for r in rows)/2**20
            times = [max(float(r[k]) for r in rows) if stage == "replace" else ""
                     for k in ("geometry", "solver", "transfer", "finalize")]
            out.writerow([name, n, max(total), sum(total), peak/2**20, tracked, *times])
    peaks = [(path/f"peak-{rank}.kib").read_text().strip() for rank in range(6)]
    if not all(peaks):
        assert incomplete and "MPI_ABORT was invoked" in text
        print("Missing exit peaks after MPI abort", [i for i, p in enumerate(peaks) if not p])
    else:
        values = list(map(int, peaks))
        assert min(values) > 0
        out.writerow(["CFD_exit", 1, "", "", sum(values)/1024] + [""]*5)

delta = text.split("Change of the integrals (sum of value x control volume),")
limits = re.findall(r"Turbulence values limited to the bounds of the solver: (\d+) .*?bounds steps: (\S+)\.", text)
fields = ["Density", "Momentum-x", "Momentum-y", "Momentum-z", "Energy", "Nu_Tilde"]
assert len(limits) == len(delta)-1
with (path/"transfer.csv").open("w") as stream:
    out = csv.writer(stream, lineterminator="\n")
    out.writerow(["event", *fields, "limited", "bounds_effect"])
    for n, block in enumerate(delta[1:], 1):
        diff = dict(line.strip().split(": ") for line in block.splitlines()[1:7])
        assert set(diff) == set(fields)
        out.writerow([n, *(float(diff[name]) for name in fields), *limits[n-1]])

assert not incomplete, ("incomplete remeshing events", incomplete)
assert len(limits) == len(stages["remesh"][0])
