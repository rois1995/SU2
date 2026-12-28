"""Audit per-rank phases and separate coarse-pass residuals from the actual certificate."""
from collections import Counter
import csv
import math
from pathlib import Path
import re
import sys

assert __debug__
assert sys.argv[2:] == ["--seam-rejection"]
root = Path(sys.argv[1])
log=(root/"run.log").read_text()
assert "Native3D rejected event: Native 3D adaptation changed a frozen marker seam." in log
assert "PREBL_HAUSDORFF_CERT" not in log and "before_focus.bin" not in log
assert not (root/"prebl.bin").exists()
surface_fields = ("faces_in faces_out splits_length splits_distance left_distance samples samples_unconverged "
                  "refused_walk refused_valid refused_near seconds_length seconds_distance seconds_samples").split()
core_fields = "cells_in cells_out bad_out seconds".split()
reasons = "Limit Border Refused Short NeighborLocked".split()
refusals = ("None Border Ineligible Walk Protected Feature Trace Duplicate Outward Size "
            "Validity Topology Memory Entity Near").split()
groups = {}
for rank in range(6):
    path, = list((root/"ranks").glob("*/rank."+str(rank)+"/stdout"))
    counts = Counter()
    for line in path.read_text().splitlines():
        hit = re.match(r"NATIVE3D_LOCAL_(CORE|SURFACE) rank=(\d+) stage=0 pass=(\d+) ", line)
        if not hit:
            continue
        kind, r, p = hit.groups()
        assert int(r)==rank
        counts[kind,p]+=1
        key = counts[kind,p],int(p)
        fields = core_fields if kind=="CORE" else surface_fields
        row = dict(re.findall(r"(\w+)=([\d.e+-]+)(?: |$)", line))
        dst = groups.setdefault(key,{}).setdefault(rank,{})
        dst.update((k,float(row[k])) for k in fields)
    assert sum(counts["CORE",str(k)] for k in range(1,7))==6
assert set(groups)=={(i,p) for i in [1] for p in range(1,7)}
writer=csv.writer(sys.stdout,lineterminator="\n")
writer.writerow(["group","pass","rank",*core_fields,*surface_fields,"above_target","unknown","max_ratio",
                 "max_dihedral","dihedral_over_90","reason","refusal"])
for (group,p),entries in sorted(groups.items()):
    assert len(entries)==6
    for rank,row in sorted(entries.items()):
        stats = [""]*7
        if p<=4:
            n=missing=folds=0
            maximum=0.
            angle=-1.
            remaining=Counter()
            rejected=Counter()
            with (root/f"residual-{group}-{p}-{rank}.csv").open() as stream:
                for v in csv.DictReader(stream):
                    ratio=float(v["error"])/float(v["tol"])
                    if int(v["unconverged"]) or not math.isfinite(ratio):
                        missing+=1
                        continue
                    assert ratio>1
                    n+=1
                    maximum=max(maximum,ratio)
                    angle=max(angle,float(v["dihedral"]))
                    folds+=float(v["dihedral"])>90
                    i,j=int(v["reason"]),int(v["refusal"])
                    remaining[reasons[i] if i>=0 else "not_chosen"]+=1
                    if j>=0: rejected[refusals[j]]+=1
            stats=[n,missing,maximum,angle,folds,dict(remaining),dict(rejected)]
        writer.writerow([group,p,rank,*(row[k] for k in core_fields),*(row.get(k,"") for k in surface_fields),*stats])
peaks=[dict(re.findall(r"(\w+)=([\d.e+-]+)",line)) for line in log.splitlines() if line.startswith("NATIVE3D rank=")]
assert sorted(int(row["rank"]) for row in peaks)==list(range(6))
total=sum(int(row["process_peak_rss"]) for row in peaks)
assert all(int(row["job_peak_rss"])==total for row in peaks)
print("Peak bytes",total,"MiB",total/2**20,"Max wall time",max(float(row["total"]) for row in peaks),file=sys.stderr)
