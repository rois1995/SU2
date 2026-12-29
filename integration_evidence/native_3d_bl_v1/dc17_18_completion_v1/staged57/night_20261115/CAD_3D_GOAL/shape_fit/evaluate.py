"""Audit curvature, heights and predicted displacement on both sides of the intended front."""
from pathlib import Path
import numpy as np
import sys
from stars import sidecar

assert __debug__
base,old=map(Path,sys.argv[1:])
def table(file):
    return np.genfromtxt(file,delimiter=",",names=True,dtype=None,encoding="ascii")

plan=table("plan-"+base.name+".csv")
r=table("frames.csv")
c=table(old/"columns.csv")
for k,kk in [("id","wall"),("x","x"),("y","y"),("z","z"),("h0","h0"),("alt","altitude"),("miter","miter"),
             ("dx","dx"),("dy","dy"),("dz","dz"),("T","target_T")]:
    assert np.array_equal(plan[k],c[kk]),k
for k,kk in [("id","id"),("T","old_T")]:
    assert np.array_equal(plan[k],r[kk]),k
assert np.array_equal(c["pred_actual"],r["old_rows"])
assert np.array_equal(c["pred_fixed"],r["old_nominal"])
assert np.all((r["T"]>=c["h0"]) & (r["T"]<=r["raw"]) & (r["nominal_T"]>=c["nominal"]))
change=(r["k1"]!=r["old_k1"])|(r["k2"]!=r["old_k2"])
same=(r["kind"]!=0)
assert not change[same].any()
assert np.all(r["k1"][change]>=r["k2"][change])
print("wall, derivatives, crease, changed curvature, changed with CAD, cap growth, cap decrease",len(c),sum(plan["diff"]),same.sum(),
      change.sum(),change[plan["diff"]>0].sum(),(r["T"]>r["old_T"]).sum(),(r["T"]<r["old_T"]).sum())
print("k_min, t_min before and after",r["old_k2"].min(),r["k2"].min(),r["old_T"].min(),r["T"].min())

tri=np.loadtxt("triangles.csv",delimiter=",",dtype=int)
assert np.array_equal(np.unique(tri),np.arange(len(c)))
nw,nodes,_=sidecar(base/"prebl.bin")
ix=np.searchsorted(nodes["id"],c["wall"])
assert len(tri)==nw and np.array_equal(c["wall"],nodes["id"][ix])
x=nodes["xyz"][ix]
d=np.column_stack([c["d"+axis] for axis in "xyz"])
miter=c["miter"]
first=d*miter[:,None]
ray=d*np.minimum(miter,2.85)[:,None]
source=Path("../columns.py").read_text()
exec(source[source.index("def metric("):source.index("def skin_profile(")])
exec(source[source.index("def trajectory("):source.index("def run(")])
m=metric(nodes["metric"][ix])
inv=np.linalg.inv(m)

def predict(label,h,T):
    n,geom,term=trajectory(x,h,c["growth"],T,first,ray,tri,inv)
    top=geom[np.arange(len(h)),n]
    def lengths(metric):
        q=top[tri]
        u=np.roll(q,-1,axis=1)-q
        def size(t):
            return np.sqrt(np.einsum("nki,nkij,nkj->nk",u,metric[t],u))
        a,b=size(tri),size(np.roll(tri,-1,axis=1))
        z=np.minimum(a,b)/np.maximum(a,b)
        return (np.maximum(a,b)*(2./3.)*(1+z+z*z)/(1+z)).max(axis=1)
    free,full=lengths(m),lengths(m+term)
    assert np.isfinite(full).all()
    patch=int(full.argmax())
    jump=np.ptp(n[tri],axis=1)
    print(label,"rows, minimum, p10, median, maximum, sum",*np.percentile(n,[0,10,50,100]),int(n.sum()))
    print(label,"jump maximum, displaced and interface >1.8, longest, panel, ids",jump.max(),(free>1.8).sum(),(full>1.8).sum(),
          full[patch],patch,*c["wall"][tri[patch]])
    return n,full

for label,h,T0,T1 in (("fixed",c["nominal"],plan["fixed_T"],r["nominal_T"]),("local",c["h0"],plan["T"],r["T"])):
    before,L0=predict(label+"-old",h,T0)
    after,L1=predict(label+"-new",h,T1)
    print(label,"more, fewer, recovered long, new long",sum(after>before),sum(after<before),sum((L0>1.8)&(L1<=1.8)),sum((L1>1.8)&(L0<=1.8)))

# Inspect singular configurations with their complete tangent-space data.
normal=np.column_stack([r["n"+s] for s in "xyz"])
watch=np.union1d(np.argsort(plan["T"]/r["T"])[:6],np.flatnonzero(np.isin(c["wall"],[226333,272294])))
for v in watch:
    incident=(tri==v).any(axis=1)
    adj=np.setdiff1d(tri[incident],v)
    n=normal[v]
    e=np.cross(n,[1.,0.,0.] if abs(n[0])<.8 else [0.,1.,0.])
    e/=np.linalg.norm(e)
    P=np.column_stack((e,np.cross(n,e)))
    step=(x[adj]-x[v])@P
    length=np.linalg.norm(step,axis=1)
    assert length.min()>1.e-12
    U=step/length[:,None]
    V=(normal[adj]-n)@P/length[:,None]
    D=np.vstack([np.column_stack((U[:,0],U[:,1],np.zeros(len(U)))),
                 np.column_stack((np.zeros(len(U)),U[:,0],U[:,1]))])
    fit,_,rank,_=np.linalg.lstsq(D,V.T.ravel(),rcond=None)
    k=np.linalg.eigvalsh([[fit[0],fit[1]],[fit[1],fit[2]]])
    if change[v] and rank==3:
        assert np.allclose(k,[r["k2"][v],r["k1"][v]],atol=1.e-11,rtol=1.e-10)
    mixed=((U[:,0]*U[:,1])**2).sum()
    print("sample wall, point, diff, mixed, rank, k_min old/new, T old/new, rows old/new",c["wall"][v],*x[v],plan["diff"][v],mixed,rank,
          r["old_k2"][v],r["k2"][v],plan["T"][v],r["T"][v],before[v],after[v])
    if c["wall"][v] in (226333,272294):
        for j in np.flatnonzero(incident):
            print("  panel, ids, old/new length",j,*c["wall"][tri[j]],L0[j],L1[j])
