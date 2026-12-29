"""Cross-check the MPI motion, orient the shared boundary and count both sets of exterior defects."""
from pathlib import Path
import re
import numpy as np
from stars import sidecar
from volume import audit

assert __debug__
control=Path("../goal_layers2")
log=Path("run.log").read_text()
assert len(re.findall(r"^LAYER_COST stage=H8 rank=",log,re.M))==6
counts=np.array(re.findall(r"^(before|after) cells=(\d+) shape=(\d+) long=(\d+) any=(\d+)",log,re.M))
assert counts.shape==(4,5)
def keys(faces):
    s=np.sort(faces,axis=1)
    assert np.all(s[:,0]<s[:,1]) and np.all(s[:,1]<s[:,2])
    return np.ascontiguousarray(s,dtype="<u8").view("V24").ravel()

assert np.array_equal(counts[:2,1:].astype(int),[[224656,7925,56462,57127],[270202,3104,11125,11546]])
for i,(root,post) in enumerate(((control,"previous.bin"),(Path("."),"after.bin"))):
    t=np.loadtxt(root/"triangles.csv",dtype=int,delimiter=",")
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
prev=Path("../goal_balance1")
saved=np.genfromtxt(prev/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
for name in table.dtype.names:
    if name not in ("layers","front","top_x","top_y","top_z"):
        assert np.array_equal(table[name],saved[name]),name
for name in ("source.csv","triangles.csv"):
    assert Path(name).read_bytes()==(prev/name).read_bytes()
ends=np.genfromtxt("exits.csv",delimiter=",",names=True,dtype=None,encoding="ascii")
assert np.array_equal(ends["wall"],table["wall"]) and np.array_equal(ends["requested"],table["target_T"])
h,g,T=(table[k] for k in ("h0","growth","target_T"))
height=np.zeros_like(h)
step=h.copy()
cap=np.zeros_like(ends["planned"])
for k in range(48):
    rem=T-height
    use=(rem>1.e-15)&(rem>=.25*step)
    height[use]+=np.minimum(step,rem)[use]
    cap+=use
    step*=g
assert np.array_equal(cap,ends["max_steps"]) and np.array_equal(height,ends["available"])
plan=ends["planned"]
used=table["layers"]
assert (used>=1).all() and (used<=plan).all() and (plan<=cap).all()
def progress(n):
    return np.minimum(T,h*(g**n-1)/(g-1))
assert np.allclose(ends["selected"],progress(plan),atol=0,rtol=32*np.finfo(float).eps)
for name,n in (("cap",cap),("planned",plan),("prior",saved["layers"]),("actual",used)):
    print(name,n.sum(),"missing",np.count_nonzero(n<cap),"fraction",np.percentile(progress(n)/T,[0,10,50,90,100]))
mask=plan!=cap
print("affected",mask.sum(),"max drop",max(cap-plan),"actual loss",np.sum(used<saved["layers"]),"gain",np.sum(used>saved["layers"]))
assert mask.any()
previous=Path("../goal_balanced1")
for file in ("layers-step.csv","quality-step.csv","wall-step.csv"):
    old,new=(np.genfromtxt(path/file,names=True,delimiter=",") for path in (previous,Path(".")))
    if file.startswith("layers"):
        print("first",int(old["any"][0]),int(new["any"][0]))
        assert np.array_equal(old[0],new[0])
    else:
        for name in "abc":
            assert np.array_equal(old[name],new[name])
        if file.startswith("wall"):
            for name in ("Lmin","Lmax","area","altitude"):
                assert np.array_equal(old[name],new[name])
            for name,threshold in (("Ltop",1.8),("Linterface",1.8),("jump",1.)):
                print(name,*[(int(np.sum(q[name]>threshold)),float(np.max(q[name]))) for q in (old,new)])
        else:
            assert old["any"].sum()==39281
            print("interior affected",*[(k,int(old[k].sum()),int(new[k].sum())) for k in ("q","J","L","any")])
            print("interior any plus exterior",int(39281+9054),int(new["any"].sum())+int(counts[-1,-1]))
