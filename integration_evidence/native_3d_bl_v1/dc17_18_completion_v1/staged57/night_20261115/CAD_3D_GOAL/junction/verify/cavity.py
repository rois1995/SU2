"""Compare complete input states, then replay each terminal directed validity refusal on the saved star."""
from pathlib import Path
from itertools import combinations
import csv
import re
import sys
import numpy as np
from stars import sidecar,vol6
from bindings import data
from atlas import traces

assert __debug__
root=Path(sys.argv[1])
old=Path("../goal_crease1/updated.bin")
base=root/"input.bin"
def compare():
    w,a,x=sidecar(old)
    m,b,y=sidecar(base)
    assert w==m and len(a)==len(b) and len(x)==len(y)
    for left,right in ((a,b),(x,y)):
        for field in left.dtype.names:
            print("input differences",field,np.count_nonzero(left[field]!=right[field]))
    p,s,ids=data(old)
    q,t,other=data(base)
    print("original binding changes",np.sum(p!=q),"facets",np.sum(s!=t),"sheets",np.sum(ids!=other))
    orig,corners=traces(old)
    extra,junctions=traces(base)
    print("added trace",extra-orig,"removed",orig-extra,"new corners",junctions-corners,"unlocked",corners-junctions)
    assert not orig-extra and extra-orig=={(600,601)}
    assert sorted(corners-junctions)==[600,601] and not junctions-corners
    assert np.array_equal(a,b) and np.array_equal(x,y) and np.array_equal(p,q) and np.array_equal(s,t)

def identity():
    target=np.array([890.437147395,44.5658870419,107.571018853])
    for name in ("input.bin","prebl.bin"):
        rows=data(root/name)[0]
        hits=rows[(rows["dim"]==0)&(rows["feature"]==63)&(rows["uv"]==0).all(axis=1)]
        distances=np.linalg.norm(rows["xyz"]-target,axis=1)
        print(name,"keys",hits,"nearest",distances.min(),"id",rows["id"][distances.argmin()])
        mapped=hits[hits["version"]==7]
        assert len(mapped)==1 and mapped[0]["id"]==63
        assert np.linalg.norm(mapped[0]["xyz"]-target)>830
        assert len(hits)==1 and distances.min()>1e-6
    logs=[]
    for path in sorted(root.glob("chords-*.csv")):
        with path.open() as f:
            for row in csv.DictReader(f):
                if (row["a"],row["b"])==("600","601"):
                    logs.append(tuple(int(row[k]) for k in ("level","feature","result")))
    print("bridge chord offers",logs)
    assert sorted(logs)==[(1,1,7),(2,1,7)]
    assert (600,601) in traces(root/"prebl.bin")[0]

def geometry(t):
    vol=float(vol6(*t))
    L=max(np.linalg.norm(a-b) for a,b in combinations(t,2))
    A=max(np.linalg.norm(np.cross(a-c,b-c)) for a,b,c in combinations(t,3))
    return vol/6.,abs(vol)/(A*L)

def rejected():
    trials={}
    for path in sorted(root.glob("ranks/1/rank.*/stdout")):
        previous=None
        for line in path.read_text().splitlines():
            if line.startswith("REFILL "): previous=line
            if line.startswith("WALL_OFFER "):
                values=dict(i.split("=") for i in line.split()[1:])
                if values["reason"]=="10":
                    a,b=int(values["a"]),int(values["b"])
                    assert previous and previous.startswith(f"REFILL {a} {b} ")
                    pair=(a,b,float(values["frac"]))
                    trials[pair]=(previous,line)
                previous=None
    return trials

def replay():
    trials=rejected()
    if not trials:
        print("No directed validity rejection")
        return
    _,nodes,cells=sidecar(root/"prebl.bin")
    print("Distinct directed refusals",len(trials))
    keys={v for a,b,_ in trials for v in (a,b)}
    near=cells[np.isin(cells["v"],list(keys)).any(axis=1)]
    for (a,b,f),(hint,line) in trials.items():
        print(hint)
        print(line)
        X=np.array(hint.split(" x=")[1].split(","),float)
        ring=near[((near["v"]==a).any(axis=1))&((near["v"]==b).any(axis=1))]
        print("saved ring",len(ring),"cells",ring["id"],"owners",ring["owner"])
        if len(ring)!=int(re.search(r"in=(\d+)",hint)[1]):
            print("No matching ring size")
            continue
        def at(ids):
            ix=np.searchsorted(nodes["id"],ids)
            assert np.array_equal(nodes["id"][ix],ids)
            return nodes["xyz"][ix]
        pos=at(ring["v"])
        before=np.array([geometry(t) for t in pos])
        gate=min(.004,before[:,1].min())
        P,Q=at([a,b])
        print("original",P,Q,"length",np.linalg.norm(P-Q),"displacement",np.linalg.norm(X-P-f*(Q-P)),"ratio floor",gate)
        assert before[:,0].min()>0
        for cell,t in zip(ring,pos):
            for end in (a,b):
                k,=np.nonzero(cell["v"]==end)[0]
                child=t.copy()
                child[k]=X
                volume,ratio=geometry(child)
                msg="inverted" if volume<=0 else "thin" if ratio<gate else "valid"
                face=np.delete(cell["v"],k)
                other=near[np.isin(near["v"],face).sum(axis=1)==3]
                print("cell",cell["id"],"replace",end,"volume",volume,"ratio",ratio,msg,
                      "opposite",face,"boundary",int(cell["mask"])>>int(k)&1,"both ids",other["id"],"owners",other["owner"])
identity()
replay()
compare()
