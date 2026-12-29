"""Verify the disk replacement against identical archived CAD points and the oriented mesh frontier."""
from collections import Counter
from pathlib import Path
import numpy as np
from stars import sidecar
from atlas import traces
from volume import measures

assert __debug__
before=Path("../goal_fresh2")
w,p,c=sidecar(before/"prebl.bin")
u,q,d=sidecar(Path("result.bin"))
assert w==u and np.array_equal(p,q)
assert traces(before/"prebl.bin")==traces(Path("result.bin"))
old=np.loadtxt(before/"prebl.csv",delimiter=",",skiprows=1)
new=np.loadtxt("prebl.csv",delimiter=",",skiprows=1)
keys=lambda table:{tuple(sorted(map(int,r[1:4]))):i for i,r in enumerate(table)}
src=keys(old)
dst=keys(new)
assert len(src)==w==len(dst)
lost=set(src)-set(dst)
added=set(dst)-set(src)
print("Surface change",len(lost),sorted(lost),"to",len(added),sorted(added))
assert len(lost)==len(added)>0 and all(tuple(sorted(map(int,old[i,1:4]))) in lost for i in [1441,167458])
def frontier(table,ids):
    result=Counter()
    for i in ids:
        v=tuple(map(int,table[i,1:4]))
        for a,b in zip(v,v[1:]+v[:1]):
            result[min(a,b),max(a,b)]+=1 if a<b else -1
    return {k:n for k,n in result.items() if n}
assert frontier(old,[src[k] for k in lost])==frontier(new,[dst[k] for k in added])
for k in set(src)&set(dst):
    assert np.array_equal(old[src[k],1:],new[dst[k],1:])
for cells in (c,d):
    ids=np.unique(np.array(list(lost)+list(added)))
    touch=cells[np.isin(cells["v"],ids).sum(axis=1)>=3]
    nodes=p[np.searchsorted(p["id"],touch["v"])]
    assert np.array_equal(nodes["id"],touch["v"])
    metrics=np.array(measures(nodes["xyz"],nodes["metric"]))
    print("Ring",len(touch),"measures",metrics.min(axis=0),metrics.max(axis=0))
gaps=np.loadtxt("gaps.csv",delimiter=",",skiprows=1,ndmin=2)
print("Global interior observations",len(gaps))
assert len(gaps) and (gaps[:,2]<2300).all()
p=new[:,4:13].reshape(-1,3,3)
code=Path("gap_regions.py").read_text()
exec(code[code.index("a,b,c=p.transpose"):code.index("g=np.genfromtxt")])
probes=np.loadtxt("../goal_newlinks1/gaps.csv",delimiter=",",skiprows=1)
assert len(probes)==13
peaks=[]
for i,tol,x,y,z,prior in probes:
    j,dist=closest(np.array([x,y,z]),1.)
    print("Probe",i,"now",j,"before",prior,"after",dist/tol)
    if x>2300:
        peaks.append(dist/tol)
    else:
        assert abs(prior-dist/tol)<1.e-6
assert len(peaks)==2 and max(peaks)<=1
