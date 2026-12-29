"""Reconcile the protected parent intervals with the earlier whole-chain survey."""
from collections import Counter
import csv
from pathlib import Path
import numpy as np
from atlas import traces
from bindings import data

def verify(root):
    contour=Path("../goal_contour1")
    before=traces(Path("../goal_fresh2/prebl.bin"))[0]
    after=traces(root/"prebl.bin")[0]
    all_edges=traces(root/"input.bin")[0]
    trim=set()
    original=set()
    for rank in range(6):
        with (contour/f"chain-{rank}.csv").open() as stream:
            for r in csv.DictReader(stream):
                if (r["i"],r["j"])!=(r["a"],r["b"]): continue
                edge=tuple(sorted(map(int,(r["i"],r["j"]))))
                original.add(edge)
                if r["face"]=="30" and float(r["sample"])>float(r["limit"])>=float(r["trim"])>=0:
                    trim.add(edge)
    assert len(original)==2560 and original<=all_edges and (25790,25791) in trim
    for name,pairs in (("mixed",original),("closer trim",trim),("other",original-trim)):
        print(name,len(pairs),"kept old/new",len(pairs&before),len(pairs&after),
              "restored",len(pairs&after-before),"new cuts",len(pairs&before-after))
    print("25790-25791 kept",(25790,25791) in after)
    for name in (Path("../goal_fresh2"),root):
        tags=data(name/"prebl.bin")[0]
        direct=tags[tags["version"]==100]
        print(name,"dimensions",Counter(direct["dim"]),"new vertices",sorted(direct["feature"][direct["dim"]==0]))
    with (contour/"endpoint-0.csv").open() as stream:
        targets={(int(row["a"]),int(row["b"])):row for row in csv.DictReader(stream)}
    assert len(targets)==8 and set(targets)<=all_edges
    offers={e:[] for e in targets}
    for path in sorted(root.glob("chords-*.csv")):
        with path.open() as stream:
            for r in csv.DictReader(stream):
                e=int(r["a"]),int(r["b"])
                if e in targets: offers[e].append((int(r["level"]),int(r["result"]),int(r["id"])))
    recovered=0
    for e,r in targets.items():
        dim,feature=int(r["dim"]),int(r["feature"])
        target=np.array([float(r[k]) for k in "xyz"])
        rows=direct[(direct["dim"]==dim)&(direct["feature"]==feature)]
        dist=np.linalg.norm(rows["xyz"]-target,axis=1)
        close=rows[dist<1e-8]
        print("proposal",e,"offers",offers[e],"kept",e in after,"CAD",dim,feature,
              "nearest",min(dist,default=None),"coincident",close["id"])
        assert len(close)<=1 and all(code!=7 for _,code,_ in offers[e])
        if len(close):
            vertex=int(close[0]["id"])
            assert e not in after and sum(vertex in edge for edge in after)>=2
            recovered+=1
    print("insertions at predicted foot",recovered,"of",len(targets))

if __name__=="__main__":
    import sys
    verify(Path(sys.argv[1]))
