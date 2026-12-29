"""Audit the published pre-length surface against independent STEP witnesses and the actual tetrahedral stars."""
from collections import Counter
import csv
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
from bindings import data
from check_prefix import verify
from stars import sidecar, vol6

assert __debug__
root=Path(sys.argv[1])
case=root/sys.argv[2]
trace=root/"goal_trace1"
before=root/"prebl1/input.bin"
after=case/"early.bin"
verify(after)
_,old,bulk=sidecar(before)
_,nodes,cells=sidecar(after)
assert np.array_equal(old,nodes[np.searchsorted(nodes["id"],old["id"])])
wall=np.loadtxt(trace/"initial.csv",delimiter=",",skiprows=1)
w=np.vstack([np.loadtxt(trace/f"coarse-{i}.csv",delimiter=",") for i in range(6)])
w=w[np.argsort(w[:,0])]
assert len(w)==len(wall)==77264 and np.array_equal(w[:,0],wall[:,0])
faces=wall[:,1:4].astype(int)
def key(pair):
    return tuple(sorted(map(int,pair)))

sites={}
for i in np.flatnonzero((w[:,3]>16*wall[:,-1])&(w[:,2]>=4)&(w[:,2]<=6)&(w[:,13]==0)):
    k=int(w[i,2])-4
    a,b=key([faces[i,k],faces[i,(k+1)%3]])
    if (a,b) not in sites or w[i,3]<w[sites[a,b],3]:
        sites[a,b]=i
assert len(sites)==430
verts,surface,sheets=data(after)
actual={key(pair) for f in surface for pair in combinations(f[:3],2)}
audit={}
results={}
for r in range(6):
    for line in csv.DictReader((case/f"chords-{r}.csv").open()):
        level,a,b,status,v=map(int,[line[n] for n in ("level","a","b","result","id")])
        e=key((a,b))
        if level!=1:
            results.setdefault((level,e),[]).append(status)
        if not status:
            assert e not in audit
            p=nodes[np.searchsorted(nodes["id"],v)]
            assert p["id"]==v and np.array_equal(p["xyz"],[float(line[n]) for n in "xyz"])
            delta=p["xyz"]-nodes["xyz"][np.searchsorted(nodes["id"],[a,b])].mean(axis=0)
            audit[e]=(level,p["xyz"],float(line["ratio"]),np.linalg.norm(delta))
assert len(audit)==len(nodes)-len(old)
assert not set(audit).intersection(actual)
def assess(e):
    return audit[e][0] if e in audit else tuple(results.get((16,e),[])),tuple(results.get((4,e),[])) if e not in audit else ()

print("Severe outcomes",Counter(assess(e) for e in sites))
for m in range(6):
    group={e:i for e,i in sites.items() if wall[i,13]==m}
    removed=[e for e in group if e not in actual]
    assert set(removed)==set(group).intersection(audit)
    d=[np.linalg.norm(audit[e][1]-w[group[e],10:13]) for e in removed]
    pending=[w[i,3]/wall[i,-1] for e,i in group.items() if e in actual]
    print("marker",m,"initial",len(group),"removed",len(removed),"remaining",len(pending),
          "max_left",max(pending,default=0.),"moved_vs_witness",sum(v>1.e-7 for v in d),"max_delta",max(d,default=0.))
for level in (16,4):
    print("Level",level,"outcomes",Counter(s for (l,e),v in results.items() if l==level for s in v))
    for m in range(6):
        tol=[.05,.02,.02,.005,.005,.01][m]
        rows=[(ratio,d/tol) for (a,b),(l,p,ratio,d) in audit.items() if l==level and (a,b) in sites
              and wall[sites[a,b],13]==m]
        if rows:
            print("  marker",m,"scored",len(rows),"overestimate",sum(a>b+1.e-5 for a,b in rows),"max_ratio_gap",max(a-b for a,b in rows))
# Compare the signs actually implied by the proposed independent foot, before and after the cuts it depends on.
focus=(8240,25525)
i=sites[focus]
foot=w[i,10:13]
def ring(label,ns,cs,cut=False):
    r=cs[np.all([(cs["v"]==a).any(axis=1) for a in focus],axis=0)]
    assert len(r)
    pts=dict(zip(map(int,ns["id"]),ns["xyz"]))
    pts[-1]=foot
    if cut: pts[-2]=audit[8241,25525][1]
    count=bad=0
    least=float("inf")
    for record in r:
        ids=[int(p) for p in record["v"]]
        if cut and 8241 in ids: ids[ids.index(8241)]=-2
        for end in focus:
            q=[pts[p] if p!=end else foot for p in ids]
            value=vol6(*q)
            count+=1
            if value<=0:
                bad+=1
                if bad==1: print("first inverted",label,record["id"],ids,end,float(value))
            least=min(least,float(value))
    print("ring",label,len(r),"trial",count,"nonpositive",bad,"min_volume6",least)
ring("original",old,bulk)
ring("after_8241",old,bulk,True)
if focus in actual:
    ring("published",nodes,cells)
else:
    assert focus in audit and not np.any((cells["v"]==focus[0]).any(axis=1)&(cells["v"]==focus[1]).any(axis=1))
    print("published removed focus",focus,"level",audit[focus][0])
for e in [(8236,25529),(8237,25528),(8240,25525),(8238,25527)]:
    parent=np.flatnonzero(np.all([(faces==a).any(axis=1) for a in e],axis=0))
    assert len(parent)==2
    print("policy",e,"markers",wall[parent,13],"supports_of_worst_samples",w[parent,1],"action",assess(e))
