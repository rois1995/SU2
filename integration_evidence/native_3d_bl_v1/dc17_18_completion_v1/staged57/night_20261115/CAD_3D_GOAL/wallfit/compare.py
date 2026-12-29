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
previous=Path("../goal_motion1")
prior=np.genfromtxt(previous/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
pairs=np.loadtxt("moves.csv",delimiter=",",skiprows=1,usecols=(0,1),ndmin=2,dtype="u8")
back={new:old for old,new in pairs}
index={v:i for i,v in enumerate(prior["wall"])}
rows=np.array([index[back.get(v,v)] for v in table["wall"]])
assert np.array_equal(np.sort(rows),np.arange(len(prior)))
old_t=np.loadtxt(previous/"triangles.csv",delimiter=",",dtype=int)
assert np.array_equal(np.sort(keys(rows[t])),np.sort(keys(old_t)))
from heights import reconstruct
old=reconstruct(previous,prior,old_t)[rows]
new=reconstruct(Path("."),table,t)
prior=prior[rows]
fixed=prior["wall"]==table["wall"]
for k in ["x","y","z","nominal","growth"]:
    assert np.array_equal(prior[k][fixed],table[k][fixed]),k
for k in ("pred_fixed","pred_sampled","pred_actual","h0_no_altitude","h0","layers"):
    delta=table[k]-prior[k]
    print(k,"shorter/same/taller",*[np.count_nonzero(i) for i in (delta<0,delta==0,delta>0)],"change",delta.sum())
print("control versus measured",counts[3], "control after H8", 9675)
assert np.array_equal(old[fixed,0],new[fixed,0])
for mask in [fixed,~fixed]:
    print("different nearest/limited/median/no_altitude/final",int(mask.sum()),np.sum(old[mask]!=new[mask],axis=0),
          *[int(np.count_nonzero(prior[k][mask]!=table[k][mask])) for k in ("h0_no_altitude","h0")])
w=np.flatnonzero(fixed&(prior["h0_no_altitude"]!=table["h0_no_altitude"]))
if len(w):
    i=w[0]
    print("fixed equality FAILED",len(w),table["wall"][i],prior["h0_no_altitude"][i],table["h0_no_altitude"][i])
def stacks(root,file):
    aliases={int(b):int(a) for a,b in np.loadtxt(root/"moves.csv",delimiter=",",skiprows=1,usecols=(0,1),ndmin=2,dtype="u8")}
    rows=np.loadtxt(file,delimiter=",",dtype=int,skiprows=1)
    result={tuple(sorted(aliases.get(v,v) for v in r[:3])):r[-1] for r in rows}
    assert len(result)==len(rows)==20902
    return result
old=stacks(Path("../goal_balance1"),Path("../goal_balanced1/quality-step.csv"))
new=stacks(Path("."),Path("quality-step.csv"))
example=(18372,142678,152219)
assert old.keys()==new.keys() and old[example]==114 and sum(old.values())==39281
print("stack",example,old[example],new[example])
print("increased/equal/decreased",sum(new[k]>v for k,v in old.items()),sum(new[k]==v for k,v in old.items()),sum(new[k]<v for k,v in old.items()))
print("total before/after",39281+9054,sum(new.values())+int(counts[-1,-1]))
from interfaces import report_edges
report_edges(Path("../goal_balance1"),[259136,1540,8790,9054])
report_edges(Path("."),counts[-1,1:].astype(int))
