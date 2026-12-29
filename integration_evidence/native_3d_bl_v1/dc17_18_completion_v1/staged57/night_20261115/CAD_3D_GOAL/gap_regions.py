"""Re-evaluate the highest interior probe of each nearest wall panel on the double precision wall."""
import csv
from pathlib import Path
import sys
import numpy as np
from volume import audit
from stars import sidecar

root,work = map(Path,sys.argv[1:])
assert __debug__
table=np.loadtxt(root/"prebl.csv",delimiter=",",skiprows=1)
count,nodes,cells=sidecar(root/"result.bin")
assert count==len(table) and np.array_equal(table[:,0],np.arange(count))
v=table[:,1:4].astype("u8")
p=table[:,4:13].reshape(-1,3,3)
assert np.array_equal(nodes["xyz"][np.searchsorted(nodes["id"],v)],p)
h=np.genfromtxt(root/"plan-goal_curve1.csv",names=True,delimiter=",")
h=h[h["id"].argsort()]
assert np.array_equal(h["id"],np.unique(v))
assert np.array_equal(np.column_stack([h[i] for i in "xyz"]), nodes["xyz"][np.searchsorted(nodes["id"],h["id"])])
a,b,c=p.transpose(1,0,2)
n=np.cross(b-a,c-a)
area=np.linalg.norm(n,axis=1)*.5
assert area.min()>0
n/=2*area[:,None]
lo,hi=p.min(axis=1),p.max(axis=1)


def closest(q,limit):
    # All triangles outside the box have Euclidean distance greater than the candidate upper bound.
    idx=np.flatnonzero(((lo<=q+limit)&(hi>=q-limit)).all(axis=1))
    u,w,z=p[idx].transpose(1,0,2)
    d=np.full(len(idx),np.inf)
    inside=np.ones(len(idx),dtype=bool)
    def dot(l,r): return np.einsum("ni,ni->n",l,r)
    for x,y in ((u,w),(w,z),(z,u)):
        e=y-x
        t=np.clip(dot(q-x,e)/dot(e,e),0,1)
        d=np.minimum(d,np.linalg.norm(q-x-t[:,None]*e,axis=1))
        inside&=dot(n[idx],np.cross(e,q-x))>=0
    d[inside]=abs(dot(q-u[inside],n[idx[inside]]))
    j=d.argmin()
    assert d[j]<limit
    return idx[j],d[j]


g=np.genfromtxt(work/"leaves.csv",names=True,delimiter=",")
assert np.all(np.isfinite(g.view(float))) and set(g["kind"])=={0,1}
print("face kind count nearest_faces median p95 max_of_leaf_peaks")
for face in np.unique(g["face"]):
    for typ in (0,1):
        r=g[(g["face"]==face)&(g["kind"]==typ)]
        if len(r): print(int(face),typ,len(r),len(np.unique(r["tri"])),*np.percentile(r["d"],[50,95,100]))
inner=g[g["kind"]==1]
print("interior count",len(inner),"uncertain",len(g)-len(inner))
keys=np.unique(inner["tri"]).astype(int)
ranks=set()
affected=set()
with (work/"panels.csv").open("w") as out:
    write=csv.writer(out,lineterminator="\n").writerow
    write("face,marker,tri,owner,a,b,c,x,y,z,d,tol,ratio,beyond_reserve,area,altitude,max_dihedral_deg,normal_offset,min_h0,max_h0".split(","))
    for j in keys:
        d=inner[inner["tri"]==j]
        r=d[d["d"].argmax()]
        point=np.array([r[i] for i in "xyz"])
        i,dist=closest(point,r["d"]+r["reserve"])
        assert abs(r["d"]-dist)<r["reserve"]
        tol=table[i,-1]
        assert abs(tol-r["tol"])<1e-8
        edge=np.linalg.norm(p[i]-np.roll(p[i],1,axis=0),axis=1)
        group=np.isin(v,v[i]).sum(axis=1)>=2
        angle=np.rad2deg(np.arccos(np.clip(n[group]@n[i],-1,1))).max()
        owner,=cells["owner"][(np.isin(cells["v"],v[i]).sum(axis=1)==3)]
        ranks.add(int(owner))
        heights=h["h0"][np.searchsorted(h["id"],v[i])]
        affected.add(i)
        write([int(r["face"]),int(table[i,-2]),i,owner,*v[i],*point,dist,tol,dist/tol,
               int(dist>tol+r["reserve"]+r["error"]),area[i],2*area[i]/max(edge),angle,
               abs((point-a[i])@n[i]),heights.min(),heights.max()])
print("unique panels",len(affected),"area",area[list(affected)].sum(),"owners",sorted(ranks))
audit(root/"result.bin",root/"prebl.csv",work/"panels.csv")
