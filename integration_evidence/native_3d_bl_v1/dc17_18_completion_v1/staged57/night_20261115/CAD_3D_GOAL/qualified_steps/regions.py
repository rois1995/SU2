"""Join the protected volume to the same 689905 triangle keys used for the 689921 STEP probes."""
from pathlib import Path
import sys
import csv
import numpy as np

assert __debug__
root,base,probes=map(Path,sys.argv[1:])
def table(file):
    return np.loadtxt(file,delimiter=",",skiprows=1)

def key(tri):
    s=np.sort(tri.astype("<u8"),axis=1)
    assert np.all(s[:,0]<s[:,1]) and np.all(s[:,1]<s[:,2])
    return np.ascontiguousarray(s).view("V24").ravel()

def ordered(reference,other):
    actual=key(other[:,:3])
    ix=np.argsort(actual)
    assert np.array_equal(actual[ix],np.sort(reference)) and len(np.unique(actual))==len(actual)
    result=other[ix[np.argsort(np.argsort(reference))]]
    assert np.array_equal(key(result[:,:3]),reference)
    return result

skin=table(base/"prebl.csv")
assert len(skin)==168649 and np.array_equal(skin[:,0],np.arange(len(skin)))
tri=skin[:,1:4].astype("u8")
reference=key(tri)
q=ordered(reference,table(root/"quality-step.csv"))
wall=ordered(reference,table(root/"wall-step.csv"))
c=table(root/"columns.csv")
c=c[np.argsort(c[:,0])]
assert len(c)==84545 and np.all(np.diff(c[:,0])>0)
ix=np.searchsorted(c[:,0],tri)
assert np.array_equal(c[ix,0],tri) and np.array_equal(c[ix,2:5],skin[:,4:13].reshape(-1,3,3))
ratio=np.minimum(1,c[:,10]*(c[:,21]**c[:,13]-1)/(c[:,21]-1)/c[:,12])
assert abs(np.min(ratio)-.036278281000765807)<1.e-12
first=q[:,3:].sum(axis=0).astype(int)
assert np.array_equal(first,table(root/"layers-step.csv")[:,2:].sum(axis=0))
print("protected q,J,L,any",first)
print("marker panels area_in2 Lwall>1.8 Ltop>1.8 Linterface>1.8 bad_stacks bad_tets columns below90pct frac_min,p10,50 h0_min,50,max_in rows_min,50,max")
def describe(name,mask):
    p=np.unique(ix[mask])
    print(name,int(mask.sum()),round(wall[mask,6].sum(),5),*np.sum(wall[mask,9:12]>1.8,axis=0),
          np.sum(q[mask,6]>0),int(q[mask,6].sum()),len(p),np.sum(ratio[p]<.9),
          *np.percentile(ratio[p],[0,10,50]),*np.percentile(c[p,10],[0,50,100]),*np.percentile(c[p,13],[0,50,100]))
describe("all",np.ones(len(skin),bool))
for m in np.unique(skin[:,13]):
    describe("spec-"+str(int(m)),skin[:,13]==m)
with (probes/"tracked.csv").open() as f:
    pts=list(csv.DictReader(f))
assert len(pts)==52
for group in sorted({p["source"] for p in pts}):
    chosen=[int(p["tri"]) for p in pts if p["source"]==group]
    describe(group,np.isin(skin[:,0],chosen))
arc=table(probes/"goal_traceends2-links.csv")
crease=(arc[:,0]==70)&(arc[:,6]>15)
assert crease.sum()==942 and np.all(arc[crease,10]>0)
strip=np.isin(skin[:,0],arc[crease,7])
describe("sharp70",strip)
describe("incident70",np.any(np.isin(tri,np.unique(tri[strip])),axis=1))
for m in np.unique(skin[:,13]):
    p=np.unique(ix[skin[:,13]==m])
    j=p[np.argmin(ratio[p])]
    print("shortest spec wall x y z h0 T layers fraction",int(m),int(c[j,0]),*c[j,2:5],c[j,10],c[j,12],int(c[j,13]),ratio[j])

# Compare surface population with the area of equilateral triangles in the assigned metric.
from stars import sidecar
nw,nodes,_=sidecar(base/"prebl.bin")
pos=np.searchsorted(nodes["id"],tri)
assert nw==len(tri) and np.array_equal(nodes["id"][pos],tri)
tensor=nodes["metric"][pos].mean(axis=1)[:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)
x=nodes["xyz"][pos]
e=x[:,1:]-x[:,0:1]
gram=e@tensor@e.transpose(0,2,1)
metric_area=np.sqrt(np.linalg.det(gram))*.5
assert np.all(metric_area>0) and np.allclose(np.linalg.norm(np.cross(e[:,0],e[:,1]),axis=1)*.5,wall[:,6],rtol=1.e-10,atol=0.)
for m in [None,*np.unique(skin[:,13])]:
    k=np.ones(len(skin),bool) if m is None else skin[:,13]==m
    nominal=metric_area[k].sum()*4/np.sqrt(3.)
    print("centroid metric spec, faces, unit equivalents, ratio, area p10/p50/p90",m,int(k.sum()),nominal,k.sum()/nominal,*np.percentile(metric_area[k],[10,50,90]))
for label,k in [("conflict on wall",wall[:,9]>1.8),("long after displacement",wall[:,10]>1.8),
                ("long on interface",wall[:,11]>1.8),("short termination",np.min(ratio[ix],axis=1)<.9)]:
    print(label,int(k.sum()),"failures",int(q[k,-1].sum()),"length",int(q[k,5].sum()),"q",int(q[k,3].sum()),"J",int(q[k,4].sum()))
# Follow the shared point IDs through both outer saves, including H8.
from volume import measures
for file in ("outer.bin","after.bin"):
    _,mesh,cells=sidecar(root/file)
    order=np.argsort(c[:,1])
    v=np.searchsorted(mesh["id"],c[order,1])
    assert np.array_equal(mesh["id"][v],c[order,1])
    assert np.array_equal(mesh["xyz"][v],c[order,14:17])
    for cell in ((4202697,4202703,2169046) if file=="outer.bin" else (4202697,23099125)):
        t=cells[np.searchsorted(cells["id"],cell)]
        assert t["id"]==cell
        j=np.searchsorted(mesh["id"],t["v"])
        assert np.array_equal(mesh["id"][j],t["v"])
        r=mesh[j]
        print(file,"cell owner q J L",cell,t["owner"],*measures(r["xyz"][None],r["metric"][None])[0])
        for node in r:
            col=np.searchsorted(c[order,1],node["id"])
            field=node["metric"][[0,1,2,1,3,4,2,4,5]].reshape(3,3)
            print("  node xyz metric_lengths",node["id"],*node["xyz"],*(np.linalg.eigvalsh(field)**-.5))
            if col<len(order) and c[order[col],1]==node["id"]:
                k=order[col]
                print("    column h0 T rows frac",int(c[k,0]),c[k,10],c[k,12],int(c[k,13]),ratio[k])
