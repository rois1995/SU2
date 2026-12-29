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
from heights import reconstruct
from interfaces import report_edges
previous=Path("../goal_push3")
prior=np.genfromtxt(previous/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
old_t=np.loadtxt(previous/"triangles.csv",delimiter=",",dtype=int)
dropped=np.loadtxt("drops.csv",usecols=0,skiprows=1,delimiter=",",dtype="u8",ndmin=1)
assert np.array_equal(np.setdiff1d(prior["wall"],table["wall"]),np.sort(dropped))
index={v:i for i,v in enumerate(prior["wall"])}
rows=np.array([index[v] for v in table["wall"]])
old=reconstruct(previous,prior,old_t)[rows]
new=reconstruct(Path("."),table,t)
assert np.array_equal(old[:,0],new[:,0])
prior=prior[rows]
for k in ["x","y","z","nominal","growth"]:
    assert np.array_equal(prior[k],table[k]),k
for k in ("pred_fixed","pred_sampled","pred_actual","h0_no_altitude","h0","layers"):
    delta=table[k]-prior[k]
    print(k,"shorter/same/taller",*[np.count_nonzero(i) for i in (delta<0,delta==0,delta>0)],"change",delta.sum())

def stacks(file,total):
    rows=np.loadtxt(file,delimiter=",",dtype=int,skiprows=1)
    result={tuple(sorted(r[:3])):r[-1] for r in rows}
    assert len(result)==len(rows)==total
    return result
new=stacks(Path("quality-step.csv"),len(t))
example=(1000000554,1000001535,1000001576)
for origin,protected,exterior,counts0 in ((previous,37676,6874,[251956,654,6674,6874]),
                                         (Path("../goal_balanced1"),39281,9054,[259136,1540,8790,9054])):
    old=stacks(origin/"quality-step.csv",20902)
    assert old[example]==114 and sum(old.values())==protected
    print(origin,"stack",example,old[example],new.get(example,"removed"))
    both=old.keys()&new.keys()
    print("increased/equal/decreased",*[sum(np.sign(new[k]-old[k])==n for k in both) for n in (1,0,-1)])
    for current in (old,new):
        changed=current.keys()-both
        print("changed stacks",len(changed),"violations",sum(current[k] for k in changed))
    print("total before/after",protected+exterior,sum(new.values())+int(counts[-1,-1]))
    report_edges(previous if origin==previous else Path("../goal_balance1"),counts0)
report_edges(Path("."),counts[-1,1:].astype(int))
