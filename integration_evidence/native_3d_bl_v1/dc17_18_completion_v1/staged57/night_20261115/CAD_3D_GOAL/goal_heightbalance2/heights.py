"""Recompute both variable M6 height fields with exhaustive nearest samples."""
from pathlib import Path
import math
import numpy as np

assert __debug__
def reconstruct(root,table,tri):
    src=np.loadtxt(root/"source.csv",delimiter=",",skiprows=1)
    assert src.shape==(19506,4)
    xyz=np.column_stack([table[k] for k in "xyz"])
    assert np.all(table["nominal"]==1.e-6)
    nearest=[]
    for i in range(0,len(table),64):
        block=xyz[i:i+64]
        dx,dy,dz=(block[:,k,None]-src[None,:,k] for k in range(3))
        d=dx*dx+dy*dy+dz*dz
        j=np.argmin(d,axis=1)
        value=src[j,3]
        tie=np.where(d==d[np.arange(len(block)),j,None])
        assert np.array_equal(value[tie[0]],src[tie[1],3])
        nearest.extend(value)
    # The frame sorts and deduplicates all undirected wall neighbors before filtering.
    adj=[[] for _ in table]
    for f in tri.tolist():
        for v,w in zip(f,f[1:]+f[:1]):
            x,y,z=xyz[w]-xyz[v]
            length=math.sqrt(x*x+y*y+z*z)
            assert length>1.e-12
            adj[v].append((w,length))
            adj[w].append((v,length))
    adj=[sorted(set(ring)) for ring in adj]
    raw=[min(max(h,1.e-6),5.e-5,max(1.e-6,.20*min(d for _,d in ring))) for h,ring in zip(nearest,adj)]
    median=[sorted([raw[v]]+[raw[w] for w,_ in ring])[(len(ring)+1)//2] for v,ring in enumerate(adj)]
    for k in ("h0_no_altitude","h0"):
        h=median.copy()
        if k=="h0":
            assert np.all(table["altitude"]>0)
            h=[min(y,max(1.e-6,.35*alt)) for y,alt in zip(h,table["altitude"])]
        for it in range(32):
            changed=False
            for v,ring in enumerate(adj):
                for w,d in ring:
                    cap=min(h[v]+.05*d,1.14*h[v])
                    if cap<h[w]*(1.-1.e-6):
                        h[w]=max(1.e-6,cap)
                        changed=True
            if not changed: break
        delta=np.flatnonzero(table[k]!=h)
        print(root,k,"sweeps",it+1,"range",min(h),max(h),"different",len(delta))
        assert not len(delta),(delta[0],h[delta[0]],table[k][delta[0]])
    return np.column_stack([nearest,raw,median])
