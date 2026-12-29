"""Cross-check the MPI motion, orient the shared boundary and count both sets of exterior defects."""
from pathlib import Path
import re
import sys
import numpy as np
from stars import sidecar
from volume import audit

assert __debug__
control=Path("../goal_layers2")
_,inner,cells=sidecar(control/"expanded/front-protected.bin")
_,bulk,tets=sidecar(control/"outer.bin")
if sys.argv[1]=="ids":
    np.savetxt("ids.txt",[max(inner["id"].max(),bulk["id"].max()),max(cells["id"].max(),tets["id"].max())],fmt="%d")
    sys.exit()

assert sys.argv[1]=="check"
log=Path("run.log").read_text()
assert len(re.findall(r"^LAYER_COST stage=H8 rank=",log,re.M))==6
attempts=np.array(re.findall(r"^MOTION layer=(\d+) retry=(\d+) sweep=(\d+) bad=(\d+)",log,re.M),dtype=int)
assert attempts.shape[1]==4 and tuple(attempts[0])==(17,0,0,1)
final=np.r_[np.any(attempts[:-1,:2]!=attempts[1:,:2],axis=1),True]
blocked=attempts[final,-1].sum()
failures=np.array(re.findall(r"^CAD4A_RETRY .* bad_vol=(\d+) bad_pos=(\d+) bad_ratio=(\d+) bad_nowall=(\d+) newly_stopped=(\d+)",log,re.M),int).reshape(-1,5)
assert failures[:,0].sum()==blocked and (failures[:,0]==failures[:,1:3].sum(axis=1)).all()
print("motions attempted, fully resolved, linearizations",final.sum(),(final&(attempts[:,3]==0)).sum(),attempts[final,2].sum())
print("tet failures before, after, inverted, low ratio, no wall, columns stopped",attempts[attempts[:,2]==0,3].sum(),*failures.sum(axis=0))
t=np.loadtxt("triangles.csv",dtype=int,delimiter=",")
counts=np.array(re.findall(r"^(before|after) cells=(\d+) shape=(\d+) long=(\d+) any=(\d+)",log,re.M))
assert counts.shape==(4,5)
def keys(faces):
    s=np.sort(faces,axis=1)
    assert np.all(s[:,0]<s[:,1]) and np.all(s[:,1]<s[:,2])
    return np.ascontiguousarray(s,dtype="<u8").view("V24").ravel()

for i,(root,post) in enumerate(((control,"previous.bin"),(Path("."),"after.bin"))):
    table=np.genfromtxt(root/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
    front=table["front"]
    skin=keys(front[t])
    assert len(np.unique(skin))==len(t)
    for j,path in enumerate((root/"outer.bin",Path(post))):
        stats=audit(path)
        assert np.array_equal(np.array(stats)[[0,3,4,5]],counts[2*i+j,1:].astype(int))
        _,p,b=sidecar(path)
        ix=np.searchsorted(p["id"],front)
        assert np.array_equal(p["id"][ix],front)
        assert np.array_equal(p["xyz"][ix],np.column_stack([table["top_"+a] for a in "xyz"]))
        if j==0:
            previous=p[ix]
        else:
            assert np.array_equal(previous,p[ix])
        # Each top triangle has precisely one opposite incidence in the exterior.
        faces=np.vstack([b["v"][:,f] for f in [[1,2,3],[0,3,2],[0,1,3],[0,2,1]]])
        used=faces[np.isin(keys(faces),skin)]
        assert len(used)==len(t)
        order=np.argsort(keys(used))
        oriented=used[order]
        wall=front[t][np.argsort(skin)]
        def oriented_key(v):
            offset=np.argmin(v,axis=1)
            return v[np.arange(len(v))[:,None],(offset[:,None]+np.arange(3))%3]
        assert np.array_equal(oriented_key(oriented),oriented_key(wall[:,::-1]))
        print("oriented skin",path,len(used))
    if not i:
        prior=table
    else:
        delta=table["layers"]-prior["layers"]
        print("layer delta shorter/same/taller",*[np.count_nonzero(k) for k in (delta<0,delta==0,delta>0)],"steps",delta.sum())
        for height in ("pred_fixed","pred_sampled","pred_actual","layers"):
            print(height,np.percentile(table[height],[0,10,50,90,100]),int(table[height].sum()))
