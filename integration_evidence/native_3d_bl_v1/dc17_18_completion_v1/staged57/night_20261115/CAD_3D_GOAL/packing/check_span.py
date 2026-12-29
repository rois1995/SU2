"""Identify the longest side and estimate the surface density required by an aligned straight stack."""
from pathlib import Path
import math
import heapq
import re
import sys
import numpy as np
from itertools import combinations

assert __debug__
home=Path(sys.argv[1])
source=(Path(__file__).parent.parent/"columns.py").read_text()
exec(source[source.index("def normal("):source.index("def events(")])
exec(source[source.index("def metric("):source.index("def skin_profile(")])
exec(source[source.index("def trajectory("):source.index("def run(")])

def data(label,key):
    return np.loadtxt(home/(key+"-"+label+".csv"),delimiter=",",skiprows=1)

with (home/"plan.dat").open("rb") as f:
    nv,nt,ne=map(int,f.readline().split())
    raw=np.fromfile(f,dtype=float,sep=" ")
assert len(raw)==25*nv+5*nt+2*ne
table=raw[:25*nv].reshape(nv,25)
initial=raw[25*nv:25*nv+5*nt].reshape(nt,5)[:,:3].astype(int)
names=data("initial","facets")[:,:3].astype(int)
ids=np.full(nv,-1)
ids[initial]=names
assert np.array_equal(ids[initial],names) and (ids>=0).all() and len(np.unique(ids))==nv
by_id=np.argsort(ids)
lines=(home/"check.log").read_text().splitlines()

def endpoint_lengths(points,field,i,j):
    delta=points[i]-points[j]
    a,b=sorted(math.sqrt(delta@field[k]@delta) for k in (i,j))
    return (2./3.)*(a*a+a*b+b*b)/(a+b)

def screen(label):
    fac=data(label,"facets")
    wall=data(label,"wall")
    bad=data(label,"quality")
    assert np.array_equal(fac[:,:3],wall[:,:3]) and np.array_equal(wall[:,:3],bad[:,:3])
    z=by_id[np.searchsorted(ids[by_id],fac[:,:3])]
    use,tri=np.unique(z,return_inverse=True)
    tri=tri.reshape(-1,3)
    assert np.array_equal(ids[use[tri]],fac[:,:3])
    sites=table[use]
    x=sites[:,:3]
    m=metric(sites[:,13:19])
    h,g,T,end=sites[:,[7,8,9,11]].T
    end=end.astype(int)
    # P1 face-average metric area. In the planar constant-field limit a full normal step costs one.
    a,b,c=x[tri].transpose(1,0,2)
    U=np.stack((b-a,c-a),axis=1)
    A=U@m[tri].mean(axis=1)@U.transpose(0,2,1)
    area=.5*np.sqrt(np.linalg.det(A))
    assert np.isfinite(area).all() and (area>0).all()
    cap=np.sqrt(1.8**2-1.)
    want=area/(np.sqrt(3)/4*cap**2)
    print(label,"faces, metric area, planar aligned equilateral faces, steps",len(z),area.sum(),want.sum(),.5*(want*end[tri].mean(axis=1)).sum())
    for name,p in (("strip",wall[:,3]>0),("near",wall[:,4]>0),("smooth",wall[:,3]+wall[:,4]==0)):
        severe=p&(bad[:,6]>0)
        print(name,"total, bad stacks, bad tets, in wall budget, side over P1 reserve, displaced >1.8, front >1.8",
              int(p.sum()),int(severe.sum()),int(bad[p,6].sum()),int((p&(wall[:,9]<=cap)).sum()),
              int((severe&(wall[:,9]>cap)).sum()),int((severe&(wall[:,10]>1.8)).sum()),int((severe&(wall[:,11]>1.8)).sum()))
    # Locate the worst side using the stored layer census and the actual time order at this layer.
    summary,=[line for line in lines if line.startswith(label+" with interface cells ")]
    assert int(summary.split("extrema")[0].split()[-1])==int(bad[:,6].sum())
    worst,loc=re.findall(r"\(([^, ]+), (\d+)\)",summary)[-1]
    layers=data(label,"layers").astype(int)
    total=np.cumsum(layers[:,1])
    pos=np.searchsorted(total,int(loc),side="right")
    k=pos+1
    offset=int(loc)-(int(total[pos-1]) if pos else 0)
    count=(end[tri]>=k).sum(axis=1)
    if k==1: count+=3*(fac[:,4]>1.08)
    assert count.sum()==layers[pos,1]
    i=np.searchsorted(count.cumsum(),offset,side="right")
    step=offset-count[:i].sum()
    assert k>1 or fac[i,4]<=1.08
    d=sites[:,3:6]
    ray=d*np.minimum(sites[:,6,None],2.85)
    r=d*sites[:,6,None]
    inv=np.linalg.inv(m)
    stops,path,_=trajectory(x,h,g,T,r,ray,tri,inv)
    assert np.array_equal(end,stops)
    top=path[np.arange(len(sites)),end]
    u,v,w=top[tri].transpose(1,0,2)
    n=np.zeros_like(x)
    for vertex in tri.T: np.add.at(n,vertex,np.cross(v-u,w-u))
    n/=np.linalg.norm(n,axis=1)[:,None]
    dual=np.einsum("ni,nij,nj->n",n,inv,n)
    size=np.maximum(2*h*g**(end-1),5e-4)
    term=np.maximum(0,1/size**2-1/dual)[:,None,None]*np.einsum("ni,nj->nij",n,n)
    raised=r[tri]*h[tri,None]
    ratio=np.einsum("ni,nji->nj",normal(x[tri]),raised)/h[tri].mean(axis=1)[:,None]
    rank=first_order(tri,ids[use],ratio)
    t=tri[i]
    depth=np.zeros(3)
    dh=h[t].copy()
    for j in range(1,k):
        depth+=np.minimum(dh,T[t]-depth)*(end[t]>=j)
        dh*=g[t]
    time=depth+.5*np.minimum(dh,T[t]-depth) if k>1 else np.zeros(3)
    order=np.lexsort((rank[t],time,end[t]<k))
    p=t[order[step]]
    level=np.minimum(k-1,end[t])
    level[order[:step]]+=1
    index=np.r_[t,p]
    level=np.r_[level,k]
    points=path[index,level]
    mid=(dh-h[t])/(g[t]-1)+.5*dh
    off=r[t]*np.minimum(h[t],mid)[:,None]+ray[t]*np.maximum(0,mid-h[t])[:,None]
    axis=normal((x[t]+off)[None])[0]
    D=np.einsum("i,kij,j->k",axis,inv[t],axis)
    row=m[t]+np.maximum(0,1/dh**2-1/D)[:,None,None]*np.outer(axis,axis)
    row=row[[0,1,2,order[step]]]
    plus=term[index]*(level==end[index])[:,None,None]
    old=metric(sites[index,19:])*(level==end[index])[:,None,None]
    L,a,b=max((endpoint_lengths(points,row+plus,a,b),a,b) for a,b in combinations(range(4),2))
    assert np.isclose(L,float(worst),rtol=1.e-10,atol=0.)
    print("worst",loc,"k",k,"patch",int(fac[i,3]),"face",ids[use[t]].tolist(),"end",end[t].tolist(),"T",T[t].tolist())
    print("side",ids[use[index[[a,b]]]].tolist(),"levels",level[[a,b]].tolist(),"from",x[index[a]].tolist(),"to",x[index[b]].tolist())
    print("lengths at skin and displaced, row, row+old normals, row+new normals",endpoint_lengths(x[index],m[index],a,b) if index[a]!=index[b] else 0.,
          *[endpoint_lengths(points,F,a,b) for F in (m[index],row,row+old,row+plus)])
    print("terminal normal angles",np.degrees(np.arccos(np.clip(n[index[[a,b]]]@axis,-1.,1.))).tolist())

for name in ("initial","packed"):
    screen(name)
