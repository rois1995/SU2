"""Re-use the early star audit on the prescribed authority and join both walls by global edge IDs."""
from collections import Counter, defaultdict
import csv
import hashlib
from pathlib import Path
import sys


def rows(p):
    with open(p) as stream:
        return list(csv.DictReader(stream))


def pair(r):
    return int(r["a"]),int(r["b"])


def checks(name):
    old_rows=rows("../goal_audit3/final-"+name+".csv")
    last=rows("final-"+name+".csv")
    old={pair(r) for r in old_rows}
    current=defaultdict(list)
    for r in last:
        current[pair(r)].append(r)
    assert old.issubset(current)
    print(name,"wall edges",len(old),"placement and reason",
          Counter((current[e][0]["refusal"],current[e][0]["why"]) for e in sorted(old)))
    for r,t in ((x,next(y for y in current[pair(x)] if x["facet"]==y["facet"])) for x in old_rows):
        for key in ["support","tol","trim","trace","frozen","chord","projected"]:
            assert r[key]==t[key],(pair(r),key,r[key],t[key])
    margin=Counter()
    for r in rows("../goal_audit2/links.csv"):
        if r["case"]!=name: continue
        data=[v for v in current[pair(r)] if v["support"]==r["original"]]
        margin["different facet" if not data else
               "within" if any(float(v["sheet"])<=float(v["tol"]) for v in data) else "outside"]+=1
    print(name,"secondary support",margin)
    assert sum(margin.values())=={"goal_pair2":115,"goal_direct1":105}[name]


assert __debug__
if sys.argv[1:]==["prepare"]:
    for name in ("goal_pair2","goal_direct1"):
        edges={tuple(map(int,s.split())) for s in Path("../goal_audit3/residual-"+name+".txt").read_text().splitlines()}
        edges.update(pair(r) for r in rows("../goal_audit2/links.csv") if r["case"]==name)
        with open("residual-"+name+".txt","x") as f:
            for a,b in sorted(edges):
                assert a<b
                print(a,b,file=f)
    sys.exit(0)

assert sys.argv[1:]==["..",Path.cwd().name]
assert Path("charts.csv").read_bytes()==Path("../goal_audit3/charts.csv").read_bytes()
for name in ("goal_pair2","goal_direct1"):
    checks(name)
audit_code=Path("early_check.py").read_text()
assert hashlib.sha256(audit_code.encode()).hexdigest()=="0d3e8c54f34513fb582b808e598093277d317cbe3c4192935983d12b5d3abab5"
audit_code=audit_code.replace("prebl1/input.bin","goal_pair2/input.bin").replace("if level!=1:","if level in (1,2):")
audit_code=audit_code.replace("(16,4)","(1,2)").replace("get((16,e)","get((1,e)").replace("get((4,e)","get((2,e)")
audit_code=audit_code.replace('ring("after_8241",old,bulk,True)','if (8241,25525) in audit: ring("after_8241",old,bulk,True)')
exec(compile(audit_code,"early_check.py","exec"))
for e in ((42,43),(459,461),(8239,25527),(8247,42450)):
    print("Chord",e,assess(e),"retained",e in actual)
    assert (e in actual)!=(e in audit)
