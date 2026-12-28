"""Assess six geometry proposals together. This does not assign CAD labels across disconnected faces."""
from pathlib import Path
import csv
import numpy as np
from itertools import combinations
import rim_support as test
import m6_region as mesh
from m6_region import key
from neighbors_m6 import merge, canonical
from rim_inward import contacts
from supports import atlas

assert __debug__
path=Path("m6free/prebl.bin")
_,regions,physical=test.setup("M6",path)
nodes,cells=test.volume.nodes,test.cells
_,traces=atlas(path,nodes,cells)
points=np.full((int(nodes["id"][-1])+1,3),np.nan)
points[nodes["id"]]=nodes["xyz"]
plans={}
with open("m6plans/expanded/proposals.dat") as f:
    def read(n):
        return [tuple(map(int,next(f).split())) for _ in range(n)]
    assert int(next(f))==3
    for _ in range(3):
        tag,_,n,m,r,a=read(1)[0]
        plans[str(tag)]=(read(n),read(m),set(map(key,read(r))),[t[::-1] for t in read(a)])
    assert not f.read().strip()

all_old=set()
all_new=[]
replaced={}
for tag,_,tol,group,loop,selected,original,fixed,base,_ in regions:
    if tag in plans:
        old,fresh,remove,added=plans[tag]
        assert remove==group
    else:
        added,=[p for p in mesh.triangulations(loop) if not group.intersection(map(key,p))]
        if tag=="5972":
            with open("m6free/5972.bounded") as f:
                assert read(1)[0]==(0,4,3)
                old,fresh=read(4),read(3)
                assert old[:3]==original and not f.read().strip()
        else:
            old,fresh=original,[]
            test.volume.check(added,fixed,selected,old,test.stars,physical,cells,fresh)
            assert fresh
    assert len(old)<=64 and len(fresh)<=128 and not set(map(key,old))&all_old
    all_old.update(map(key,old))
    all_new.extend(fresh)
    ids=sorted({v for c in old for v in c})
    mesh.point.update(zip(ids,points[ids]))
    assert all(mesh.signed(t)>0 for t in old+fresh)
    assert min(map(mesh.shape,fresh))>=mesh.prebl_floor(old)
    a,b=merge([],old),merge([],fresh)
    assert set(map(key,a-b))==group and set(map(canonical,added))==b-a
    assert set(map(key,b-a)).isdisjoint(physical)
    assert {v for f in group for v in f}=={v for f in added for v in f}
    old_edges={e for f in group for e in combinations(f,2)}
    new_edges={e for f in added for e in combinations(key(f),2)}
    assert not (old_edges-new_edges)&traces
    assert len(added)==len(group)
    for before,after in zip(sorted(group),added):
        replaced[before]=after
    print(tag,"cells",len(old),len(fresh),"tris",len(added),"max_13pt_mm",max(base[key(t)] for t in added)*tol*1000)
assert len(replaced)==18 and len(set(map(key,all_new)))==len(all_new)
assert len(set(map(key,replaced.values())))==18

import os
os.chdir("m6free")
with open("wall.csv") as f,open("changed.dat","x") as out:
    count=0
    for i,r in enumerate(csv.DictReader(f)):
        t=tuple(int(r['v'+str(j)]) for j in range(3))
        assert int(r["tri"])==i and float(r["hausd"])==.0001
        if key(t) in replaced:
            count+=1
            t=replaced[key(t)]
        print(*points[list(t)].ravel(),file=out)
    assert count==18 and i+1==15833
contacts(all_old,all_new,cells,points)
