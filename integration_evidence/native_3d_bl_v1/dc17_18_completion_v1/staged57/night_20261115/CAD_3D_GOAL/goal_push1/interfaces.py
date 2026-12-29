"""Locate long H8 edges by the actual set of cells and constrained facets in their star."""
from itertools import combinations
import numpy as np
from stars import sidecar
from volume import measures

def report_edges(root,expected):
    _,p,b=sidecar(root/"after.bin")
    assert len(b)==expected[0] and np.all(b["sensor"]==1)
    idx=np.searchsorted(p["id"],b["v"])
    assert np.array_equal(b["v"],p["id"][idx])
    front=np.loadtxt(root/"columns.csv",delimiter=",",skiprows=1,usecols=1,dtype="u8")
    tri=np.loadtxt(root/"triangles.csv",delimiter=",",dtype=int)
    assert p["id"].size and np.all(np.isin(front,p["id"]))
    assert len(np.unique(front))==len(front) and np.array_equal(np.unique(tri),np.arange(len(front)))
    parts=[]
    for i in range(0,len(b),50000):
        j=idx[i:i+50000]
        parts.append(measures(p["xyz"][j],p["metric"][j]))
    q,J,L=np.vstack(parts).T
    shape=(q<.2)|(J<.05)
    assert np.array_equal([len(b),sum(shape),sum(L>1.8),sum(shape|(L>1.8))],expected)

    def edges(v):
        return {tuple(sorted((int(r[i]),int(r[j])))) for r in v for i,j in combinations(range(3),2)}
    skin=edges(front[tri])
    physical=set()
    for i in range(4):
        physical.update(edges(np.delete(b["v"][b["mask"] & (1<<i)!=0],i,axis=1)))
    long={}
    hits=np.zeros(len(b),dtype="u1")
    rows=np.flatnonzero(L>1.8)
    for i,j in combinations(range(4),2):
        ends=idx[rows][:,[i,j]]
        d=p["xyz"][ends[:,0]]-p["xyz"][ends[:,1]]
        m=p["metric"][ends][:,:,[0,1,2,1,3,4,2,4,5]].reshape(len(ends),2,3,3)
        a,c=np.sqrt(np.einsum("ni,nkij,nj->nk",d,m,d)).T
        hi=np.maximum(a,c)
        r=np.minimum(a,c)/hi
        length=hi*(2./3.)*(1+r+r*r)/(1+r)
        for k in np.flatnonzero(length>1.8):
            row=rows[k]
            key=tuple(sorted(map(int,p["id"][ends[k]])))
            long.setdefault(key,[]).append((row,length[k]))
    groups=("front","physical","partition","interior")
    for key,star in long.items():
        owners={b["owner"][i] for i,_ in star}
        group=0 if key in skin else 1 if key in physical else 2 if len(owners)>1 else 3
        long[key]=(group,max(x for _,x in star))
        for i,_ in star:
            hits[i]|=1<<group
    assert np.array_equal(hits!=0,L>1.8)
    print(root,"H8 long",len(rows),"shape_only",sum(shape&(hits==0)),"edges",len(long))
    for k,name in enumerate(groups):
        lengths=[(x,e) for e,(g,x) in long.items() if k==g]
        print(name,len(lengths),"cells",sum((hits&(1<<k))!=0),"only",sum(hits==(1<<k)),
              "max",max(lengths,default=None))
    return long
