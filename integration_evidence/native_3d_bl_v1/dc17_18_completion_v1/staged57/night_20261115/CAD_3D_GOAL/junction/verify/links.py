"""Measure the sealed CAD profile against the complete walls and trace the original supports."""
from pathlib import Path
import hashlib
import csv
import sys
import numpy as np

from stars import sidecar
from bindings import data
from atlas import traces

assert __debug__
helper=Path(__file__).with_name("gap_regions.py").read_bytes()
assert hashlib.sha256(helper).hexdigest()=="b99eff5d0b7370cabc31f43ad0f20529dffffb7999a1f06535bddcf0478e6b8c"
helper=helper.decode()
exec(helper[helper.index("def closest("):helper.index("g=np.genfromtxt")])
profile=np.loadtxt("../goal_seam1/profile.csv",skiprows=1,delimiter=",")
p70=profile[profile[:,0]==70]
assert len(p70)==4097 and np.all(p70[:,1:3]==[6,17])
seams=np.loadtxt("../goal_crease1/recovered.csv",skiprows=1,delimiter=",")

def path_stats(path):
    tags,_,_=data(path)
    edges,corners=traces(path)
    joint=tags[(tags["version"]==100)&(tags["dim"]==0)]
    target=[890.437147395,44.5658870419,107.571018853]
    joint=joint[np.linalg.norm(joint["xyz"]-target,axis=1)<1e-6]
    print("B-Rep vertices at the junction",joint)
    assert len(joint)<=1 and (joint["feature"]==63).all()
    v=int(joint[0]["id"]) if len(joint) else None
    print("original bridge intact",(600,601) in edges)
    assert ((600,601) in edges)==(v is None)
    total=0
    for eid,count in ((69,4),(70,83)):
        ref=seams[seams[:,4]==eid]
        assert len(ref)==count and np.array_equal(ref[1:,0],ref[:-1,1])
        new=tags[(tags["version"]==100)&(tags["dim"]==1)&(tags["feature"]==eid)]
        param={int(row[i]):row[5+i] for row in ref for i in [0,1]}
        original=set(param)
        param.update({int(i):uv[0] for i,uv in zip(new["id"],new["uv"])})
        trace=profile[profile[:,0]==eid]
        if v is not None: param[v]=trace[0 if eid==69 else -1,5]
        route=sorted(param,key=param.get,reverse=True)
        adj={tuple(sorted((a,b))) for a,b in zip(route,route[1:])}
        missing=adj-edges
        t=np.array([param[i] for i in route])
        to_cad=np.r_[0,np.cumsum(np.linalg.norm(np.diff(trace[:,6:9],axis=0),axis=1))]
        arc=np.interp(t,trace[:,5],to_cad)
        print("curve",eid,"anchors",len(original),"new dim1",len(new),"traversed",len(adj)-len(missing),
              "uncovered",sorted(missing)[:10],"repeated parameters",sum(np.diff(t)>=0))
        print("length, covered, unsupported at start/end",to_cad[-1],arc[0]-arc[-1],arc[-1],to_cad[-1]-arc[0])
        total+=len(adj)
        assert not missing and (np.diff(t)<0).all()
        if v is not None: assert route[-1 if eid==69 else 0]==v
    print("continuous edges on both curves",total,"traces on wall",len(edges))
    return edges,v


def sample(name,table,edges):
    global p,n,lo,hi
    t=table[:,1:4].astype("u8")
    triangles=table[:,4:13].reshape(-1,3,3)
    records=[]
    # Restrict the spatial index independently on each short arc. closest verifies the enclosure.
    for eid in (69,70,71):
        r=profile[profile[:,0]==eid]
        for k in range(0,len(r),32):
            part=r[k:k+32]
            bounds=part[:,6:9]
            box=((mins<=bounds.max(axis=0)+1)&(maxs>=bounds.min(axis=0)-1)).all(axis=1)
            candidates=np.flatnonzero(box)
            p=triangles[box]
            n=normal[box]
            lo,hi=mins[box],maxs[box]
            for row in part:
                j,d=closest(row[6:9],1.)
                panel=candidates[j]
                assert table[panel,-1]==.05
                q=t[panel]
                locks=sum(tuple(sorted([q[i],q[(i+1)%3]])) in edges for i in range(3))
                records.append([eid,row[4],row[5],*row[6:9],np.degrees(np.arccos(min(1.,abs(row[10])))),
                                panel,d,d/.05,locks])
    with open(name+"-links.csv","w") as out:
        put=csv.writer(out,lineterminator="\n").writerow
        put("edge,f,t,x,y,z,angle,panel,d,ratio,protected".split(","))
        for row in records: put(row)
    for e in (69,70,71):
        part=np.array([r for r in records if r[0]==e])
        for kind,idx in [("all",part[:,1]>=0),("discontinuous",part[:,6]>15)]:
            if not idx.any(): continue
            rows=part[idx]
            worst=rows[rows[:,8].argmax()]
            print(e,kind,len(rows),"over",sum(rows[:,9]>1),"normalized",np.percentile(rows[:,9],[50,95,100]),
                  "fraction at max",worst[1],"gap at ends",rows[[0,-1],8],"touch protected",sum(rows[:,10]>0))


for directory in sys.argv[1:]:
    root=Path(directory)
    source=root/("result.bin" if (root/"result.bin").exists() else "prebl.bin")
    print(root.name)
    count,nodes,cells=sidecar(source)
    table=np.loadtxt(root/"prebl.csv",delimiter=",",skiprows=1)
    assert count==len(table) and np.array_equal(table[:,0],np.arange(count))
    v=table[:,1:4].astype("u8")
    ids=np.searchsorted(nodes["id"],v)
    triangles=table[:,4:13].reshape(-1,3,3)
    assert np.array_equal(nodes["id"][ids],v) and np.array_equal(nodes["xyz"][ids],triangles)
    a,b,c=triangles.transpose(1,0,2)
    normal=np.cross(b-a,c-a)
    normal/=np.linalg.norm(normal,axis=1)[:,None]
    mins,maxs=triangles.min(axis=1),triangles.max(axis=1)
    edges,junction=path_stats(source)
    sample(root.name,table,edges)
    assert junction is not None,"CAD junction absent after remeshing"
