"""Cross-check MPI edits against the independent global-connectivity audit."""
from pathlib import Path
import csv
import re
assert __debug__
checks=Path("check.log").read_text()
result=Path("apply.log").read_text()
old,after,points=([int(i) for i in re.findall(pattern,checks,re.M)] for pattern in
                  (r"^TOTAL old_any (\d+)$",r"^TOTAL any (\d+)$",r"^ADDED points, shared between owners (\d+) "))
counts,=re.findall(r"^APPLIED points=(\d+) removed=(\d+) inserted=(\d+) before=(\d+) after=(\d+) unmeasured=0$",result,re.M)
rows=list(csv.DictReader(Path("effect.csv").open()))
retired,inserted=(sum(int(e[k]) for e in rows) for k in ("retired","new"))
assert tuple(map(int,counts))==(points[0],retired,inserted,old[0],after[0])
height,=re.findall(r"^MATCHED h9=(\d+) min=([^ ]+) max=(\S+)$",result,re.M)
assert int(height[0])==Path("triangles.bin").stat().st_size//12 and .9<=float(height[1])<=float(height[2])<=1.1
for stage in ("loaded","remesh","compared","H9"):
    times=re.findall(r"^COST "+stage+r" rank=(\d+) kib=(\d+) sum=(\d+) elapsed=(\S+)$",result,re.M)
    assert len(times)==6 and set(int(t[0]) for t in times)==set(range(6))
    peak=sum(int(t[1]) for t in times)
    assert all(int(t[2])==peak and float(t[3])<=5400 for t in times)
    print(stage,peak,max(float(t[3]) for t in times))
print("H9",*height,"before",old[0],"after",after[0],"points",points[0],"retired",retired,"inserted",inserted)
