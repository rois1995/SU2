"""Reassemble the indexed protected cells, including ownership and the H8 interface."""
import hashlib
from pathlib import Path
import re
import sys
import numpy as np
from stars import sidecar
from volume import report,measures

assert __debug__
case=Path(sys.argv[1])
m6=sys.argv[2]=="M"
assert m6 or sys.argv[2]=="IN"
samples=19506 if m6 else 41594
lines=Path("run.log").read_text()
_,p,b=sidecar(case/"prebl.bin")
_,e,a=sidecar(Path("explicit.bin"))
_,q,z=sidecar(Path("outer.bin"))
tri=np.loadtxt("triangles.csv",delimiter=",",dtype=int)
info=np.genfromtxt("columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
end=info["layers"]
nw=len(tri)
assert end.max()<=48 and np.array_equal(np.unique(tri),np.arange(len(info)))
assert f"LAYER_H9 pass=1 n={nw} failed=0" in lines
assert f"LAYER_WALL fixed_equal=1 count={nw} columns={len(info)} samples={samples}" in lines
for stage in ("base","frame","growth","transition","heights","saved","H8","H8"):
    stats=re.findall(rf"^LAYER_COST stage={stage} rank=(\d+) peak_kib=(\d+) sum_kib=(\d+) elapsed=([.e+0-9-]+)",lines,re.M)
    assert len(stats)==6 and set(int(v[0]) for v in stats)==set(range(6))
    peak=sum(int(v[1]) for v in stats)
    assert 0<peak<=6*24*1024*1024 and all(int(v[2])==peak and float(v[3])<=5400 for v in stats)
    print(stage,"sum KiB",peak,"elapsed",stats[0][3])
for tag in ("id","owner","sensor"):
    assert np.array_equal(z[tag],b[tag])
assert np.all(z["sensor"]==1) and np.all(a["sensor"]==1)
ids=info["wall"]
def indices(keys,query):
    v=np.searchsorted(keys,query)
    assert np.array_equal(keys[v],query)
    return v

mapped=p["id"].copy()
mapped[indices(mapped,ids)]=info["front"]
stats=[]
for i in range(0,len(z),50000):
    part=slice(i,i+50000)
    assert np.array_equal(mapped[indices(p["id"],b["v"][part])],z["v"][part])
    local=indices(q["id"],z["v"][part])
    stats.append(measures(q["xyz"][local],q["metric"][local]))
report("exterior before H8",np.concatenate(stats),z["id"])
del stats
if m6:
    baseline=Path("../goal_layers2")
    for filename in ("triangles.csv","source.csv"):
        assert (case/filename).read_bytes()==Path(filename).read_bytes()==(baseline/filename).read_bytes()
    prior=np.genfromtxt(baseline/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
    for field in info.dtype.names:
        if field not in ("front","layers","top_x","top_y","top_z"):
            assert np.array_equal(prior[field],info[field]),field
    wall=prior["wall"][tri]
else:
    wall=np.loadtxt(case/"prebl.csv",delimiter=",",skiprows=1,usecols=(1,2,3),dtype=int)
def canonical(t):
    return np.ascontiguousarray(np.sort(t,axis=1),dtype="<u8").view("V24").ravel()
assert np.array_equal(np.sort(canonical(ids[tri])),np.sort(canonical(wall)))
record=np.dtype([("id","<u8"),("v","<u4",4),("tri","<u4"),("layer","<u4")])
assert record.itemsize==32
def load(rank):
    return np.fromfile(f"vertices-{rank}.bin",dtype=p.dtype), np.memmap(f"interior-{rank}.bin",mode="r",dtype=record)

def reassemble():
    total=int(re.search(r"LAYER_H9 .* emitted=(\d+)",lines)[1])
    first=int(b["id"].max())+11
    all_nodes=[e]
    for r in range(6):
        v,t=load(r)
        all_nodes.append(v)
        assert np.all(t["id"][1:]>t["id"][:-1])
    data=np.concatenate(all_nodes)
    del all_nodes
    data.sort(order="id",kind="quicksort")
    repeated=np.r_[False,data["id"][1:]==data["id"][:-1]]
    assert np.array_equal(data[repeated],data[np.flatnonzero(repeated)-1])
    nodes=data[~repeated]
    del data
    assert np.array_equal(nodes[indices(nodes["id"],info["front"])],q[indices(q["id"],info["front"])])
    assert np.array_equal(np.intersect1d(nodes["id"],q["id"]),np.sort(info["front"]))
    delta=total-int(end[tri].sum())
    assert delta>=0 and delta%3==0 and len(nodes)==len(info)+end.sum()+delta//3
    cells=np.empty(total,dtype=[("id","<u8"),("v","<u8",4)])
    cells["id"]=np.arange(first,first+total,dtype=np.uint64)
    seen=np.zeros(total,bool)
    def claim(rows):
        ix=rows["id"].astype(int)-first
        assert np.all((0<=ix)&(ix<total)) and (np.diff(ix)>0).all() and not seen[ix].any()
        seen[ix]=True
        return ix
    cells["v"][claim(a)]=a["v"]
    base=int((end[tri]>=1).sum())+delta
    start=[base]
    for k in range(2,end.max()+1):
        start.append(start[-1]+int((end[tri]>=k).sum()))
    assert start[-1]==total
    minimum=int(p["id"].max())+10
    for r in range(6):
        v,t=load(r)
        assert (v["id"]>minimum).all() and len(np.unique(t["v"]))==len(v)
        offset=claim(t)
        assert (offset>=base).all()
        cells["v"][offset]=v["id"][t["v"]]
        for k in range(2,len(start)+1):
            lo,hi=np.searchsorted(offset,start[k-2:k])
            part=t[lo:hi]
            parent=np.repeat(np.arange(len(tri)),(end[tri]>=k).sum(axis=1))
            assert (part["layer"]==k).all() and np.array_equal(part["tri"],parent[offset[lo:hi]-start[k-2]])
        print("rank",r,"interior",len(t),"vertices",len(v),"bytes",t.nbytes+v.nbytes)
    assert seen.all()
    print("cells",total,"explicit",len(a),"protected vertices",len(nodes),"caps",delta//3,"columns without a row",sum(end==0))
    return nodes,cells


def checked(name,digest):
    raw=Path(name).read_bytes()
    assert hashlib.sha256(raw).hexdigest()==digest
    return raw.decode()

nodes,cells=reassemble()
del q,z,a,b,e
code=checked("columns.py","a348831e6bfea1f1d46665edf2cfb4ef0ce8a23efff514a8c54f0486d9516adf")
if not m6:
    code=code.replace('area mm2','area in2').replace('.5e6*twice','.5*twice').replace('altitude um','altitude in').replace('altitude[mask]*1e6','altitude[mask]')
# Preserve the order of the scalar products used in the geometry driver, including the terminal increment.
code=code.replace('(first if k==1 else ray)*step[:,None]','d*((s if k==1 else np.minimum(s,2.85))*step)[:,None]')
exec(code.split('def events(')[0])
exec(code[code.index('def metric('):code.index('def run(')])
code=checked("check_collar.py","2f0962e40f988ec7ebd2c485bf091d738a6a5d1280d14339f96afaf3741f54f4")
code=code[code.index('def row_check('):code.index('row_check("built",')]
if not m6:
    code=code.replace('thickness um','thickness in').replace('1e6*thick','thick')
d=np.column_stack([info["d"+axis] for axis in "xyz"])
s=info["miter"]
# Retain a single contiguous allocation per set of quality values.
assert code.count("np.vstack(after)")==2 and code.count("np.vstack(before)")==1
code=code.replace("np.vstack(after)", "after").replace("np.vstack(before)", "before")
code=code.replace("    before=[]\n    after=[]", "    before=np.empty((len(cells),3))\n    after=np.empty_like(before)")
code=code.replace("before.append(evaluate(M))","before[total:total+len(pts)]=evaluate(M)")
code=code.replace("after.append(result)","after[total:total+len(pts)]=result")
from row_metric import Census,verify
census=Census()
needle='        np.add.at(seen,faces,'
assert code.count(needle)==1
exec(code.replace(needle,'        census.add(actual,faces,k,bad)\n'+needle))
row_check("step",info,tri,p,nodes,cells)

verify(census)
