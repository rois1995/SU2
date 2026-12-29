"""Reassemble the protected side of the sealed reference by cell ID, including all MPI owners."""
from pathlib import Path
import re
import sys
import numpy as np
from stars import sidecar

assert __debug__
base=Path(sys.argv[1])
lines=Path("run.log").read_text()
_,p,c=sidecar(base/"front-protected.bin")
_,e,a=sidecar(Path("explicit.bin"))
assert (len(p),len(c))==(355871,2048219)
assert np.all(c["sensor"]==1) and np.all(c["id"][1:]>c["id"][:-1])
assert np.all(p["id"][1:]>p["id"][:-1])
seen=np.zeros(len(c),bool)
points=np.zeros(len(p),bool)
record=np.dtype([("id","<u8"),("v","<u4",4),("tri","<u4"),("layer","<u4")])
assert record.itemsize==32

def check_points(data):
    ids=np.searchsorted(p["id"],data["id"])
    assert np.unique(ids).size==len(ids)
    assert p[ids].tobytes()==data.tobytes()
    points[ids]=True

def claim(data):
    pos=np.searchsorted(c["id"],data["id"])
    assert np.all(pos[1:]>pos[:-1]) and not seen[pos].any()
    assert np.array_equal(c["id"][pos],data["id"])
    seen[pos]=True
    return pos

check_points(e)
assert c[claim(a)].tobytes()==a.tobytes()
T=np.loadtxt(base/"triangles.csv",delimiter=",",dtype=int)
info=np.genfromtxt(base/"columns.csv",names=True,delimiter=",")
assert (len(T),len(info))==(20902,10570) and np.all(info["layers"]>=1)
# The reference has no stellar cap. Order is layer, triangle and advance within triangle.
off=0
layer=np.empty(len(c),int)
parent=np.empty(len(c),int)
for k in range(1,int(info["layers"].max())+1):
    face=np.repeat(np.arange(len(T)),(info["layers"][T]>=k).sum(axis=1))
    part=slice(off,off+len(face))
    parent[part],layer[part]=face,k
    off+=len(face)
assert off==len(c)
nbytes=Path("explicit.bin").stat().st_size
for r in range(6):
    v=np.fromfile(f"vertices-{r}.bin",dtype=p.dtype)
    t=np.fromfile(f"interior-{r}.bin",dtype=record)
    assert len(v) and len(t)
    check_points(v)
    index=claim(t)
    rows=c[index]
    assert np.array_equal(rows["v"],v["id"][t["v"]])
    assert np.all(rows["mask"]==0) and np.all(rows["facets"]==0) and np.all(rows["owner"]==r)
    assert np.array_equal(t["tri"],parent[index]) and np.array_equal(t["layer"],layer[index])
    assert np.all(t["layer"]>1) and len(np.unique(t["v"]))==len(v)
    nbytes+=t.nbytes+v.nbytes
    print("owner",r,"interior",len(t),"vertices",len(v),"bytes",t.nbytes+v.nbytes)
assert seen.all() and points.all()
assert "LAYER_H9 pass=1 n=20902 failed=0" in lines
assert "LAYER_WALL fixed_equal=1 count=20902 columns=10570 samples=19506" in lines
print("protected",len(c),"vertices",len(p),"explicit",len(a),"bytes",nbytes,
      "baseline bytes",(base/"front-protected.bin").stat().st_size)
for stage in ("base","frame","growth","transition","saved"):
    stats=re.findall(rf"^LAYER_COST stage={stage} rank=(\d+) peak_kib=(\d+) sum_kib=(\d+) elapsed=([.e+0-9-]+)",lines,re.M)
    assert len(stats)==6 and set(int(v[0]) for v in stats)==set(range(6))
    peak=sum(int(v[1]) for v in stats)
    assert 0<peak<=19073*1024 and all(int(v[2])==peak and float(v[3])<=5400 for v in stats)
    print(stage,"sum KiB",peak,"seconds",max(float(v[3]) for v in stats))
