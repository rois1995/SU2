"""Separate trim, projection and chord requests on reconstructed subdivisions."""
from collections import Counter, defaultdict
from pathlib import Path
import csv
import math
from stars import sidecar

assert __debug__
by=defaultdict(list)
for rank in range(6):
    with open(f"chain-{rank}.csv") as stream:
        for record in csv.DictReader(stream):
            row={k:float(v) for k,v in record.items()}
            key=tuple(int(row[k]) for k in ("i","j","a","b"))
            by[key].append(row)
            assert math.isclose(.7*row["hausd"],row["limit"],rel_tol=1.e-13)
assert by
counts=Counter()
roots=Counter()
families=Counter()
example=(25790,25791)
example_rows=[]
for key,pair in sorted(by.items()):
    assert len(pair)==2 and [r["side"] for r in pair]==[0,1]
    a,b=pair
    assert all(a[k]==b[k] for k in ("mid","move","inserted","depth","len"))
    limit=min(a["limit"],b["limit"])
    d=key[:2]
    leaf=not a["inserted"]
    if not leaf and a["mid"]: roots[d]+=1
    if d==example: example_rows.extend(pair)
    if not leaf and not a["mid"]:
        counts["split but midpoint not recovered"]+=1
        continue
    stage="kept" if leaf else "bisected"
    counts[stage]+=1
    if a["move"]>limit: counts[stage,"chord"]+=1
    if a["sample"]<0 or b["sample"]<0: counts[stage,"missing third"]+=1
    for r in pair:
        direct=min(r["projection"] if r["projection"]>=0 else math.inf,r["trim"])
        if r["sample"]>r["limit"]:
            counts[stage,"sample request"]+=1
            if direct<=r["limit"]:
                counts[stage,"closer point in range"]+=1
                families[int(r["face"]),stage]+=1
            if r["trim"]<=r["limit"]: counts[stage,"trim in range"]+=1
            if r["trim"]>r["limit"] and r["projection"]>r["limit"]:
                counts[stage,"both miss"]+=1
print("mixed seam parents",sum(k[:2]==k[2:] for k in by),"split trees",len(roots),"depth",max(r[0]["depth"] for r in by.values()))
print(counts)
print("closer by face and status",families)
print("most cuts",roots.most_common(5))
keys=list(example_rows[0])
with open("chain.csv","w") as out:
    table=csv.DictWriter(out,fieldnames=keys)
    table.writeheader()
    table.writerows(example_rows)
for r in example_rows:
    if r["a"]==example[0]:
        print("child",int(r["b"]),"face",int(r["face"]),"L, limit, move, surface, trim, sampled, ends",
              *("%.9g"%r[k] for k in ("len","limit","move","projection","trim","sample","da","db")))
assert roots[example]==6 and sum(1 for r in example_rows if not r["inserted"])==14
_,points,_=sidecar(Path("../goal_fresh2/prebl.bin"))
for r in example_rows:
    if not r["inserted"]: continue
    child=int(r["mid"])
    subkey=(*example,*sorted([int(r["a"]),child]))
    assert subkey in by
    index=points["id"].searchsorted(child)
    assert points[index]["id"]==child

audit=[i.split() for i in Path("run.log").read_text().splitlines() if i.startswith("ASSOCIATION rank=")]
assert sorted(i[1] for i in audit)==[f"rank={i}" for i in range(6)]
for i in audit:
    assert i[3:]==["trim=93","topo=2","vertices=38764","facets=c92de09711c7ae92","points=7cbf7d419bb9069c"],i
