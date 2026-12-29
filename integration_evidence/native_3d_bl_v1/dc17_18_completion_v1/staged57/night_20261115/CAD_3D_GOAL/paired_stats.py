"""Extract phase rows from each MPI process before the launcher interleaves them."""
from collections import Counter
import csv
from pathlib import Path
import re
import sys

assert __debug__
path=Path(sys.argv[1])
writer=csv.writer(sys.stdout,lineterminator="\n")
keys=("cells_in cells_out bad_out seconds faces_in faces_out splits_length splits_distance left_distance samples "
      "samples_unconverged refused_walk refused_valid refused_near seconds_length seconds_distance seconds_samples").split()
writer.writerow(["group","pass","rank",*keys])
inventory=None
peaks={}
totals=set()
for rank in range(6):
    seen=Counter()
    rows={}
    for line in (path/f"ranks/1/rank.{rank}/stdout").read_text().splitlines():
        if line.startswith("NATIVE3D rank="):
            entry=dict(re.findall(r"(\w+)=([\d.e+-]+)(?: |$)",line))
            r=int(entry["rank"])
            assert r not in peaks and entry["complete"]=="0" and entry["ranks"]=="6"
            peaks[r]=int(entry["process_peak_rss"])
            totals.add(int(entry["job_peak_rss"]))
            print("rank",r,"seconds",entry["total"],"CPU",entry["cpu"],"peak bytes",peaks[r],file=sys.stderr)
        hit=re.match(r"NATIVE3D_LOCAL_(CORE|SURFACE) rank=(\d+) stage=0 pass=(\d+) ",line)
        if not hit:
            continue
        kind,r,p=hit.groups()
        assert int(r)==rank
        seen[kind,p]+=1
        data=rows.setdefault((seen[kind,p],int(p)),{})
        values=dict(re.findall(r"(\w+)=([\d.e+-]+)(?: |$)",line))
        for key in keys[:4] if kind=="CORE" else keys[4:]:
            assert key not in data
            data[key]=values[key]
    assert rows and (inventory is None or inventory==seen)
    inventory=seen
    for (group,p),data in sorted(rows.items()):
        writer.writerow([group,p,rank,*[data[key] for key in keys]])
assert set(peaks)==set(range(6)) and min(peaks.values())>0 and totals=={sum(peaks.values())}
print("aggregate peak MiB",sum(peaks.values())/2**20,file=sys.stderr)
assert sum(peaks.values())<=19073*2**20
