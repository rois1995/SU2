"""Track the same CAD coordinates across rebuilt surfaces, without sharing triangle IDs."""
import csv
import hashlib
from pathlib import Path
import sys
import numpy as np
from stars import sidecar
from volume import measures

home=Path(__file__).resolve().parent.parent/"goal_links1"
code=(home/"gap_regions.py").read_bytes()
assert __debug__ and hashlib.sha256(code).hexdigest()=="b99eff5d0b7370cabc31f43ad0f20529dffffb7999a1f06535bddcf0478e6b8c"
code=code.decode()
exec(code[code.index("def closest("):code.index("g=np.genfromtxt")])
root=Path(sys.argv[1])
count,nodes,cells=sidecar(root/"prebl.bin")
table=np.loadtxt(root/"prebl.csv",delimiter=",",skiprows=1)
assert count==len(table) and np.array_equal(table[:,0],np.arange(count))
v=table[:,1:4].astype("u8")
p=table[:,4:13].reshape(-1,3,3)
ids=np.searchsorted(nodes["id"],v)
assert np.array_equal(nodes["id"][ids],v) and np.array_equal(nodes["xyz"][ids],p)
exec(code[code.index("a,b,c=p.transpose"):code.index("def closest(")])
affected=set()
with open("tracked.csv","w") as out:
    write=csv.writer(out,lineterminator="\n").writerow
    write("source,probe,tri,marker,x,y,z,tol,prior_ratio,d,ratio,relative,area,normal_offset,dihedral_deg,min_altitude".split(","))
    for source,size in (("loaded",2),):
        probes=np.genfromtxt(Path("../goal_links1/gaps.csv"),delimiter=",",names=True)
        assert len(probes)==size and np.all(probes["ratio"]>1)
        for sample in probes:
            q=np.array([sample[k] for k in "xyz"])
            i,d=closest(q,1.)
            tol=sample["tol"]
            lengths=np.linalg.norm(p[i]-np.roll(p[i],1,axis=0),axis=1)
            neighbors=np.isin(v,v[i]).sum(axis=1)>=2
            angle=np.rad2deg(np.arccos(np.clip(n[neighbors]@n[i],-1,1))).max()
            affected.add(i)
            write([source,int(sample["tri"]),i,int(table[i,-2]),*q,tol,sample["ratio"],d,d/tol,d/max(lengths),
                   area[i],abs((q-a[i])@n[i]),angle,2*area[i]/max(lengths)])
data=np.genfromtxt("tracked.csv",delimiter=",",names=True,dtype=None,encoding="ascii")
for source in ("loaded",):
    for marker in np.unique(data["marker"]):
        r=data[(data["source"]==source)&(data["marker"]==marker)]
        if len(r):
            print(source,"marker",marker,"samples",len(r),"over",sum(r["ratio"]>1),"old maximum",r["prior_ratio"].max(),
                  "new p50 p95 max",np.percentile(r["ratio"],[50,95,100]),"maximum relative",r["relative"].max())
star=cells[np.isin(cells["v"],v[sorted(affected)]).any(axis=1)]
ix=np.searchsorted(nodes["id"],star["v"])
assert np.array_equal(nodes["id"][ix],star["v"])
q,j,L=measures(nodes["xyz"][ix],nodes["metric"][ix]).T
print("unique panels",len(affected),"area",area[sorted(affected)].sum(),"owners",np.unique(star["owner"]),
      "incident",len(star),"q/J/L misses",np.sum((q<.2)|(j<.05)|(L>1.8)),"extrema",q.min(),j.min(),L.max())
for i in sorted(affected):
    owner,=cells["owner"][(np.isin(cells["v"],v[i]).sum(axis=1)==3)]
    print(i,"vertices",v[i],"owner",owner)
assert affected=={154993,161577}
