"""Measure the STEP break and its actual incidence. Select witnesses by position, never by cross-run ID."""
import csv
import hashlib
from pathlib import Path
import numpy as np

home=Path(__file__).resolve().parents[1]
src=(home/"gap_regions.py").read_bytes()
assert __debug__ and hashlib.sha256(src).hexdigest()=="b99eff5d0b7370cabc31f43ad0f20529dffffb7999a1f06535bddcf0478e6b8c"
src=src.decode()
exec(src[src.index("def closest("):src.index("g=np.genfromtxt")])
def read(path):
    return np.loadtxt(path,skiprows=1,delimiter=",")

def angle(dot):
    return np.rad2deg(np.arccos(np.minimum(1,abs(dot))))

data=read("profile.csv")
with open("changes.csv","w") as out:
    write=csv.writer(out,lineterminator="\n").writerow
    write("edge,a,b,old,total,valid,peak_deg,over_15,invalid_projection,max_separation,max_tolerance".split(","))
    for e in np.unique(data[:,0]):
        g=data[data[:,0]==e]
        ok=np.isfinite(g[:,10])
        a=angle(g[ok,10])
        write([*map(int,g[0,:4]),len(g),ok.sum(),max(a,default=-1),sum(a>15),sum(~np.isfinite(g[:,9])),
               max(g[ok,11],default=-1),g[0,12]])
pair=data[(np.minimum(data[:,1],data[:,2])==6)&(np.maximum(data[:,1],data[:,2])==17)]
assert len(pair)==4097 and np.all(pair[:,3]==1) and np.array_equal(pair[:,4],np.arange(4097)/4096)
assert np.all(np.isfinite(pair)) and np.all(pair[:,13]==1)
direct=angle(pair[:,10])
projected=angle(pair[:,9])
sharp=direct>15
print("edge",pair[0,0],"three projected",projected[[1024,2048,3072]],"direct",direct[[1024,2048,3072]])
print("max abs angle difference",max(abs(direct-projected)),"pcurve separation vs edge tolerance",max(pair[:,11]),pair[0,12])
curve=pair[:,6:9]
delta=np.diff(curve,axis=0)
arc=np.r_[0,np.cumsum(np.linalg.norm(delta,axis=1))]
for i,j in np.flatnonzero(np.diff(np.r_[False,sharp,False])).reshape(-1,2):
    k=i+direct[i:j].argmax()
    print("sharp",i,j-1,"parameters",pair[i,4],pair[j-1,4],"length sample",arc[j-1]-arc[i],
          "peak",direct[k],curve[k],"of",arc[-1])
# Interpolate only the dense reference profile. This distance does not certify CAD.
def locate(q):
    u=np.clip(np.sum((q-curve[:-1])*delta,axis=1)/np.sum(delta**2,axis=1),0.,1.)
    r=np.linalg.norm(curve[:-1]+u[:,None]*delta-q,axis=1)
    i=r.argmin()
    return r[i],(i+u[i])/4096,direct[i]+u[i]*(direct[i+1]-direct[i])

peaks=read(home/"gaps2/panels.csv")
last=np.loadtxt(home/"goal_surface2/inverse.csv",delimiter=",")
assert len(peaks)==13 and len(last)==4 and np.max(np.ptp(last[:,3:6],axis=0))<1e-10
witnesses=np.vstack((peaks[:,7:10],last[0,3:6]))
with open("incidence.csv","w") as out:
    write=csv.writer(out,lineterminator="\n").writerow
    write("mesh,peak,x,y,z,offset,fraction,angle,mesh_error,a,b,c,face,protected,frozen,da,db,dc".split(","))
    for name in ("original","prepared","rim","surface"):
        points=read(name+"-points.csv")
        points=points[np.argsort(points[:,0])]
        faces=read(name+"-faces.csv").astype(int)
        v=faces[:,:3]
        pos=np.searchsorted(points[:,0],v)
        assert np.array_equal(points[pos,0],v) and len(points)==len(np.unique(v))
        p=points[pos,1:4]
        exec(src[src.index("a,b,c=p.transpose"):src.index("def closest(")])
        if name in ("rim","surface"):
            saved=read("../goal_"+("rim1" if name=="rim" else "surface2")+"/prebl.csv")
            fus=saved[saved[:,13]==0]
            assert len(fus)==len(v)
            assert np.array_equal(points[np.searchsorted(points[:,0],fus[:,1:4]),1:4],fus[:,4:13].reshape(-1,3,3))
            assert set(map(tuple,np.sort(fus[:,1:4],axis=1)))==set(map(tuple,np.sort(v,axis=1)))
        seen=set()
        for k,q in enumerate(witnesses):
            j,d=closest(q,10.)
            if name=="rim" and k<len(peaks):
                assert set(peaks[k,4:7])==set(v[j]) and abs(d-peaks[k,10])<1e-8
                for m,r in zip((0,1,2),(1,2,0)):
                    seen.add(tuple(sorted((v[j,m],v[j,r])))+(faces[j,4+m],faces[j,7+m]))
            if name=="surface" and k==13: assert abs(d-last[0,2])<1e-8
            write([name,k,*q,*locate(q),d,*v[j],faces[j,3],sum(faces[j,4:7]),sum(faces[j,7:10]),*points[pos[j],9]])
        if seen:
            assert len(seen)==len(set(row[:2] for row in seen))
            print(name,"edges",len(seen),"feature",sum(r[2] for r in seen),"frozen",sum(r[3] for r in seen))
        along=[]
        for i in np.flatnonzero(sharp):
            j,d=closest(curve[i],10.)
            along.append([i,d,*v[j],faces[j,3],sum(faces[j,4:7]),sum(faces[j,7:10]),*points[pos[j],9]])
        along=np.array(along)
        near=points[(points[:,8]>=pair[sharp,5].min())&(points[:,8]<=pair[sharp,5].max())]
        print(name,"sharp samples",len(along),"over limit",sum(along[:,1]>.05),
              "distance",np.percentile(along[:,1],[50,95,100]),"peak at",curve[int(along[along[:,1].argmax(),0])],
              "near vertices",[(tol,sum(near[:,9]<=tol)) for tol in (pair[0,12],.05,.5)],
              "feature hits",sum(along[:,6]>0))
        np.savetxt(name+"-path.csv",along,delimiter=",",fmt="%.17g",header="sample,d,a,b,c,face,protected,frozen,da,db,dc",comments="")
