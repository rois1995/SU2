"""Allow tangential motion in a sealed M6 stack and solve on the joint post-H8 volume."""
import ctypes as ct
import hashlib
from pathlib import Path
import sys
import numpy as np
from stars import sidecar
from volume import measures,report

assert __debug__
helper=Path(sys.argv[2])/"front_paths.py"
assert hashlib.sha256(helper.read_bytes()).hexdigest()=="2dffbe10cec0d47bac3dd649de1ed4856b6b100f5628c1de5e2014bb483e45da"
exec(helper.read_text().split("def inputs(")[0].replace("__file__","str(helper)"))
lib=ct.CDLL("./tangent.so")
assert lib.check()==0
root=Path(sys.argv[1])/"first"
c=np.genfromtxt(root/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
tri=np.loadtxt(root/"triangles.csv",delimiter=",",dtype=int)
_,base,_=sidecar(root/"prebl.bin")
_,stack,inner=sidecar(root/"front-protected.bin")
nw,p,mesh=sidecar(root/"after_h9.bin")
assert nw==len(tri) and len(inner)==c["layers"][tri].sum()
assert (mesh["sensor"]==1).all()
def indices(ids,query):
    u=np.searchsorted(ids,query)
    assert np.array_equal(ids[u],query)
    return u

ip=indices(p["id"],stack["id"])
ic=indices(mesh["id"],inner["id"])
assert np.array_equal(mesh["v"][ic],inner["v"])
outside=np.ones(len(mesh),bool)
outside[ic]=False
skin=indices(p["id"],c["front"])
joint=indices(stack["id"],c["front"])
assert np.array_equal(p["metric"][skin],stack["metric"][joint])
t=indices(p["id"],mesh["v"]).astype(np.int32)
x=p["xyz"].copy()
original=x.copy()
pinned=np.zeros(len(p),dtype=np.uint8)
for i in range(4):
    pinned[t[mesh["mask"]&(1<<i)!=0][:,np.arange(4)!=i]]=1
wall=indices(p["id"],c["wall"])
h,g,end=[c[i] for i in ("h0","growth","layers")]
d=np.column_stack([c["d"+i] for i in "xyz"])
assert np.max(np.abs(np.linalg.norm(d,axis=1)-1))<1e-12
first=d*c["miter"][:,None]
ray=d*np.minimum(c["miter"],2.85)[:,None]
normals=np.zeros_like(x)
column=np.full(len(p),-1)
level=np.zeros(len(p),int)
previous=np.full(len(p),-1)
last=wall.copy()
column[wall]=np.arange(len(wall))
off=len(c)
assert pinned[wall].all()
for k in range(1,end.max()+1):
    active=np.flatnonzero(k<=end)
    ids=ip[off:off+len(active)]
    if k==1: pinned[ids]=1
    column[ids]=active
    level[ids]=k
    normals[ids]=d[active]
    previous[ids]=last[active]
    last[active]=ids
    off+=len(ids)
assert np.array_equal(last,skin) and off==len(ip)
# The H9 refresh can rebind the open symmetry rim. Compare every interior bit and pin the rebound rim.
pairs=np.sort(np.vstack([tri[:,[i,(i+1)%3]] for i in range(3)]),axis=1)
keys,incidence=np.unique(pairs,axis=0,return_counts=True)
assert np.all((incidence==1)|(incidence==2))
rim=np.unique(keys[incidence==1])
shift=np.linalg.norm(p["xyz"][ip]-stack["xyz"],axis=1)
moved=ip[shift>0.]
assert "NATIVE3D_LOCAL_BL param_refresh_ok" in (root/"run.log").read_text()
assert np.isin(column[moved],rim).all() and pinned[moved].all() and shift.max()<=1.e-4
assert np.array_equal(x[wall],base["xyz"][indices(base["id"],c["wall"])])
print("rebound",len(moved),"max shift",shift.max())
assert len(np.intersect1d(t[outside],ip))==len(skin)
print("rows, outer cells, active interface",len(inner),int(outside.sum()),int((pinned[skin]==0).sum()))
m=metric(base["metric"][indices(base["id"],c["wall"])])
inv=np.linalg.inv(m)
term=metric(p["metric"][skin])-m
field=np.empty((len(mesh),4,6))
field[outside]=p["metric"][t[outside]]
delta=h.copy()
for k in range(1,end.max()+1):
    # The advancing column owns the fourth node of the archived oriented tetrahedron.
    rows=ic[level[t[ic,3]]==k]
    ids=t[rows]
    u=column[ids]
    a=u[:,:3]
    assert np.all(u>=0) and np.all((u[:,3:]==a).sum(axis=1)==1)
    assert np.all(level[ids].max(axis=1)==k)
    dh=delta[a]
    mid=(dh-h[a])/(g[a]-1)+.5*dh
    off=first[a]*np.minimum(h[a],mid)[:,:,None]+ray[a]*np.maximum(0,mid-h[a])[:,:,None]
    n=normal(x[wall[a]]+off)
    dual=np.einsum("ni,nkij,nj->nk",n,inv[u],n)
    gain=np.maximum(0,1/delta[u]**2-1/dual)
    R=m[u]+gain[:,:,None,None]*np.einsum("ni,nj->nij",n,n)[:,None]+term[u]*(level[ids]==end[u])[:,:,None,None]
    field[rows]=R.reshape(len(rows),4,9)[:,:,[0,1,2,4,5,8]]
    delta*=g

def audit(stage):
    stats=np.empty((len(mesh),3))
    for k in range(0,len(mesh),50000):
        sl=slice(k,k+50000)
        stats[sl]=measures(x[t[sl]],field[sl])
    selected=[]
    for label,idx in [("inner",ic),("outer",outside),("first",ic[level[t[ic,3]]==1])]:
        selected.append(report(stage+" "+label,stats[idx],mesh["id"][idx])[-1])
    q,j,L=stats.T
    misses=(q<.2)|(j<.05)|(L>1.8)
    affected=np.isin(t,skin).any(axis=1)
    for part in [~outside,outside]:
        bad=np.flatnonzero(misses&part)
        print(stage,"first",mesh["id"][bad[:1]],stats[bad[:1]],"near front",affected[bad].sum())
    return selected,misses

initial,was=audit("initial")
assert initial==[64588,11540,2846]
assert t.shape==(len(mesh),4) and t.flags.c_contiguous
args=[x,t,field,normals,pinned]
assert all(a.flags.c_contiguous for a in args)
rc=lib.improve(len(p),len(mesh),*(ct.c_void_p(a.ctypes.data) for a in args),int(sys.argv[3]))
assert rc==0,rc
assert np.array_equal(x[pinned>0],original[pinned>0])
normal_error=np.abs(((x-original)*normals).sum(axis=1)).max()
print("maximum axial error",normal_error)
assert normal_error<=32*np.finfo(float).eps
v=np.flatnonzero(previous>=0)
w=previous[v]
old=original[v]-original[w]
new=x[v]-x[w]
ratio=np.linalg.norm(new,axis=1)/np.linalg.norm(old,axis=1)
print("length factors min median p95 p99 max",np.percentile(ratio,[0,50,95,99,100]))
final,bad=audit("final")
print("cleared",np.sum(was&~bad),"introduced",np.sum(bad&~was))
assert final[2]==initial[2]
np.save("position.npy",x)
