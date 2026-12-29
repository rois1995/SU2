"""Audit signed saved H8 inputs, migration, cut, outer boundary and both closure alternatives."""
from pathlib import Path
import re
import sys
import numpy as np
from stars import sidecar
from volume import audit
from interfaces import report_edges

assert __debug__
source=Path("../goal_disk1")
tri=np.loadtxt(source/"triangles.csv",delimiter=",",dtype=int)
info=np.genfromtxt(source/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
front=info["front"]
assert len(np.unique(front))==len(front) and np.array_equal(np.unique(tri),np.arange(len(front)))
skin=front[tri]
_,points,cells=sidecar(source/"after.bin")
assert len(cells)==249611 and len(skin)==20420 and np.all(cells["sensor"]==1)
assert np.all(points["id"][1:]>points["id"][:-1]) and np.all(cells["id"][1:]>cells["id"][:-1])
initial=np.array([249611,569,506,652,6591,6784])

if sys.argv[1:]==["prepare"]:
    _,p,b=sidecar(source/"outer.bin")
    high=int(points["id"].max())
    last=int(cells["id"].max())
    _,v,t=sidecar(source/"explicit.bin")
    high=max(high,int(v["id"].max()),int(p["id"].max()))
    last=max(last,int(t["id"].max()),int(b["id"].max()))
    record=np.dtype([("id","<u8"),("v","<u4",4),("tri","<u4"),("layer","<u4")])
    for rank in range(6):
        part=np.memmap(source/f"vertices-{rank}.bin",mode="r",dtype=points.dtype)
        high=max(high,int(part["id"].max()))
        protected=np.memmap(source/f"interior-{rank}.bin",mode="r",dtype=record)
        last=max(last,int(protected["id"].max()))
    assert np.array_equal(audit(source/"after.bin"),initial)
    np.savetxt("fixed.txt",np.sort(skin,axis=1),fmt="%d",header=str(len(skin)),comments="")
    np.savetxt("limits.txt",4*np.bincount(b["owner"],minlength=6)+1000,fmt="%d")
    Path("ids.txt").write_text(f"{high} {last}\n")
    print("cells",len(cells),"protected interface",len(skin),"bounds",high,last)
    sys.exit()

assert len(sys.argv)==1
_,shifted,rows=sidecar(Path("shifted.bin"))
assert np.array_equal(shifted,points)
for f in rows.dtype.names:
    if f!="owner": assert np.array_equal(rows[f],cells[f]),f
changed=(rows["owner"]!=cells["owner"]).sum()
assert changed>0
print("Migration",changed,"unchanged other fields",len(rows))

def oriented(v):
    start=np.argmin(v,axis=1)
    return v[np.arange(len(v))[:,None],(start[:,None]+np.arange(3))%3]

def keys(a):
    return np.ascontiguousarray(a,dtype="<u8").view("V24").ravel()

def check_boundary(p,b):
    # Positive tetrahedra induce opposite orientations on every ordinary interior face.
    f=np.vstack([b["v"][:,slot] for slot in [[1,2,3],[0,3,2],[0,1,3],[0,2,1]]])
    physical=np.hstack([(b["mask"]&(1<<i))!=0 for i in range(4)])
    facets=b["facets"].T.ravel()
    v=oriented(f)
    order=np.argsort(keys(np.sort(v,axis=1)))
    v=v[order]
    k=keys(np.sort(v,axis=1))
    pair=k[1:]==k[:-1]
    assert not np.any(pair[1:]&pair[:-1])
    assert np.array_equal(v[:-1][pair],v[1:][pair][:,[0,2,1]])
    border=~(np.r_[False,pair]|np.r_[pair,False])
    wall=physical[order]
    assert np.all(border[wall])
    assert np.array_equal(np.sort(keys(v[border&~wall])),np.sort(keys(oriented(skin[:,::-1]))))
    boundary=np.column_stack([v[wall],facets[order][wall]])
    ids=np.unique(v[border])
    current=p[np.searchsorted(p["id"],ids)]
    assert np.array_equal(current["id"],ids)
    assert np.array_equal(current,points[np.searchsorted(points["id"],ids)])
    return boundary

external=check_boundary(points,cells)
groups=[report_edges(source,initial[[0,3,4,5]])]
for label in ("local","moved"):
    root=Path(label)
    log=(root/"run.log").read_text()
    assert len(re.findall(r"^WORK rank=",log,re.M))==6
    assert len(re.findall(r"^SPLIT rank=",log,re.M))==6
    assert len(re.findall(r"^PULL rank=",log,re.M))==(0 if label=="local" else 12)
    path=root/"after.bin"
    _,p,b=sidecar(path)
    assert np.all(b["sensor"]==1) and np.array_equal(check_boundary(p,b),external)
    assert np.all(np.bincount(b["owner"],minlength=6)<=np.loadtxt("limits.txt"))
    print(label,"oriented skin",len(skin),"physical",len(external),"verified")
    stats=np.array(audit(path))[[0,3,4,5]]
    native,=re.findall(r"^after cells=(\d+) shape=(\d+) long=(\d+) any=(\d+)",log,re.M)
    assert np.array_equal(stats,np.array(native,dtype=int))
    groups.append(report_edges(root,stats))
for i,g in enumerate(groups[1:]):
    before=groups[0]
    for j in range(4):
        old={k for k,(kind,_) in before.items() if kind==j}
        print(i,j,"old",len(old),"removed",len(old-set(g)),"retained",len(old&set(g)))
    print("introduced",len(set(g)-set(before)))
