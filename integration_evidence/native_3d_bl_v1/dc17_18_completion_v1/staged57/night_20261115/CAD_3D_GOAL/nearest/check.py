"""Audit the paired nearest-triangle search and separate work from collective elapsed time."""
from pathlib import Path
import math
import sys
import re

assert __debug__
home=Path(sys.argv[1])
s=(home/"run.log").read_text()
assert "triangle controls=15012" in s and "nearest mismatch" not in s
record,=[line for line in s.splitlines() if line.startswith("event=")]
event=dict(re.findall(r"(\w+)=([^ ]+)",record))
assert event["event"]=="2" and event["passed"]=="1" and event["covered"]=="27"
assert all(event[k]=="0" for k in ("m2s_failed","s2m_failed","unproved_forward","unproved_reverse","projection_failed"))
assert int(event["samples"])>0 and int(event["tiles"])==865537
pct=[]
for rank in range(6):
    path,=home.glob(f"cost-*-{rank}.txt")
    header,values=path.read_text().splitlines()
    row=dict(zip(header.split(),map(float,values.split())))
    assert all(math.isfinite(x) and x>=0 for x in row.values())
    assert row["event"]==2 and row["rank"]==rank and row["different"]==0
    assert row["indices"]>=255987 and row["bytes"]>0
    assert row["total"]>=row["forward"]+row["reverse"]
    assert row["reverse"]>=row["scan_s"]+row["tree_s"]+row["build_s"]
    pct.append(row)
assert len({(r['indices'],r['bytes'],r['largest']) for r in pct})==1
peaks=[int((home/f"peak-{i}.kib").read_text()) for i in range(6)]
assert all(p>=r["KiB"]>0 for p,r in zip(peaks,pct))
print(record)
print("peak sum KiB",sum(peaks))
for key in ("indices","largest","bytes","build_s","queries","different","scan_s","tree_s","forward","reverse","total"):
    q=[r[key] for r in pct]
    print(key,"ranks",*[round(v,5) for v in q],"sum",sum(q),"max",max(q))
print("paired work reduction across ranks",sum(r["scan_s"]-r["tree_s"]-r["build_s"] for r in pct))
print("difference of maxima for isolated lookups",max(r["scan_s"] for r in pct)-max(r["tree_s"]+r["build_s"] for r in pct))
print("Neither quantity includes the other per-rank work of an uninstrumented certification.")
