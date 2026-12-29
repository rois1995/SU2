"""One comparison of 689999 and 690000 on the rejected M6 redistribution."""
from pathlib import Path
import numpy as np
import sys
import filecmp

assert __debug__
before=Path("../goal_regrid1/m6")
after=Path("m6")
assert filecmp.cmp(before/"triangles.csv",after/"triangles.csv",shallow=False)
a,b=[np.loadtxt(p/"current.csv",delimiter=",") for p in (before,after)]
control=np.loadtxt(before/"control.csv",delimiter=",")
assert not np.array_equal(a,b)
assert np.array_equal(np.delete(a,[6,17],axis=1),np.delete(b,[6,17],axis=1))
changed=a[:,6]!=b[:,6]
tri=np.searchsorted(a[:,0],np.loadtxt(after/"triangles.csv",delimiter=",",usecols=(0,1,2)))
assert np.array_equal(a[:,1],control[a[:,0].astype(int),1])
src=Path("columns.py").read_text()
exec(src.split('def events(')[0])
exec(src[src.index("def metric("):src.index("def run(")])
def compare(c):
    ids,h,T,s=[c[:,k] for k in (1,5,6,10)]
    x=c[:,2:5]
    d=c[:,7:10]
    g=np.full(len(h),1.2)
    r1=d*s[:,None]
    end,history,_=trajectory(x,h,g,T,r1,d*np.minimum(s,2.85)[:,None],tri,np.linalg.inv(metric(c[:,11:17])))
    ratio=np.einsum("ni,nji->nj",normal(x[tri]),(r1*np.minimum(h,T)[:,None])[tri])/h[tri].mean(axis=1)[:,None]
    rank=first_order(tri,ids,ratio)
    total=0
    last=np.zeros(len(x),dtype=int)
    depth=np.zeros(len(x))
    delta=h.copy()
    bad=[]
    coordinates=[]
    for k in range(1,int(end.max())+1):
        active=end>=k
        inc=np.minimum(delta,T-depth)
        stamp=np.zeros_like(h) if k==1 else depth+.5*inc
        slots=np.lexsort((rank[tri],stamp[tri],~active[tri]),axis=1)
        f,a=np.nonzero(np.take_along_axis(active[tri],slots,axis=1))
        t=tri[f]
        ix=np.arange(len(t))
        col=slots[f,a]
        p=t[ix,col]
        bot=last[t]+(np.argsort(slots[f],axis=1)<a[:,None])
        assert (bot[ix,col]==k-1).all() and (bot<=end[t]).all()
        pts=np.concatenate([history[t,bot],history[p,k,None]],axis=1)
        caprow=(a==0)&(k==1)&(ratio[f,col]>1.08)
        assert not caprow.any()
        edges=pts[:,1:]-pts[:,:1]
        det=np.linalg.det(edges)
        for i in np.flatnonzero(det<=64*np.finfo(float).eps*np.linalg.norm(edges,axis=2).prod(axis=1)):
            if vol6(*pts[i])<=0:
                bad.append((total+i,k,f[i],int(ids[p[i]])))
                coordinates.append(pts[i])
        total+=len(pts)
        last+=active
        depth+=inc*active
        delta*=g
    print("steps, cells, nonpositive, first",end.sum(),total,len(bad),bad[:1])
    return np.array(bad),end,np.array(coordinates)
old,end0,x0=compare(a)
new,end1,x1=compare(b)
print("changed terminal counts",sum(end0!=end1),"changed emission indices",sum(old[:,0]!=new[:,0]))
assert np.array_equal(old[:,1:],new[:,1:]) and not ((end0!=end1)&~changed).any()
badfaces=np.unique(new[:,2])
vertices=np.unique(tri[badfaces])
print("affected faces, sites, changed T touching them",len(badfaces),len(vertices),sum(changed[vertices]))
print("nonpositive tets with different coordinates",np.any(x0!=x1,axis=(1,2)).sum())
for v in vertices[changed[vertices]]:
    print("affected T at shared sites", int(b[v,1]), a[v,6],b[v,6],end0[v],end1[v],new[np.any(tri[new[:,2]]==v,axis=1),1])
print("rows and counts",np.unique(new[:,1],return_counts=True))
for i in tri[new[0,2]]:
    j=int(b[i,0])
    angle=np.rad2deg(np.arccos(np.clip(control[j,7:10]@b[i,7:10],-1.,1.)))
    print("wall xyz displacement, direction change deg, old/new h0 T miter, end",int(b[i,1]),b[i,2:5],
          np.linalg.norm(control[j,2:5]-b[i,2:5]),angle,control[j,[5,6,10]],b[i,[5,6,10]],end1[i])
