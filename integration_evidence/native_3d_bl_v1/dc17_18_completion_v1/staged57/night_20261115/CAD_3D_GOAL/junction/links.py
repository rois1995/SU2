"""Measure the sealed CAD profile against the complete walls and trace the original supports."""
from pathlib import Path
from collections import defaultdict
import hashlib
import csv
import sys
import numpy as np

from stars import sidecar,vol6
from volume import measures,report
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
edge70=seams[seams[:,4]==70,:2].astype(int)
assert len(edge70)==83 and np.array_equal(edge70[1:,0],edge70[:-1,1])
original=set(edge70.ravel())
s=np.r_[0,np.cumsum(np.linalg.norm(np.diff(p70[:,6:9],axis=0),axis=1))]
assert 996<s[-1]<997


def trial():
    # The B-Rep vertex and the limits of the three trimmed curves need not coincide.
    model = Path(Path("step.sha256").read_text().split()[1])
    points = {}
    with model.open(encoding="latin-1") as step:
        for row in step:
            if row.startswith(("#2486=", "#3261=")):
                key, raw = row.split("=CARTESIAN_POINT('Vertex',(")
                points[int(key[1:])] = np.array([float(x) for x in raw.split(")")[0].split(",")])
    assert len(points)==2
    path=Path("../goal_crease1/updated.bin")
    _,nodes,cells=sidecar(path)
    edges,_=traces(path)
    for i,j,ref,vid in [(600,601,-1,2486),(684,685,0,3261)]:
        assert (i,j) not in edges
        hit=cells[(cells["v"]==i).any(axis=1)&(cells["v"]==j).any(axis=1)]
        assert len(hit)>0
        vi=np.searchsorted(nodes["id"],hit["v"])
        assert np.array_equal(nodes["id"][vi],hit["v"])
        a,b=nodes["xyz"][np.searchsorted(nodes["id"],[i,j])]
        v=points[vid]
        difference=np.linalg.norm(v-p70[ref,6:9])
        print("vertex",vid,v,"distance to edge end",difference)
        assert v.shape==(3,) and 0<difference<p70[ref,12]
        d=b-a
        u=(v-a)@d/(d@d)
        assert 0<u<1
        print("junction",i,j,"fraction",u,"gap",np.linalg.norm(v-a-u*d),"cells",len(hit))
        children=[]
        tensors=[]
        for old in (i,j):
            x=nodes["xyz"][vi]
            M=nodes["metric"][vi]
            mask=hit["v"]==old
            M[mask]=(1-u)*M[hit["v"]==i]+u*M[hit["v"]==j]
            x[mask]=v
            children.extend(x)
            tensors.extend(M)
        positive=np.array([vol6(*x)>0 for x in children])
        print("candidate signed volumes",positive.sum(),len(children))
        if positive.all():
            report("interpolated",measures(np.array(children),np.array(tensors)),np.arange(len(children)))


def path_stats(path):
    tags,_,_=data(path)
    edges,corners=traces(path)
    new=tags[(tags["version"]==100)&(tags["dim"]==1)&(tags["feature"]==70)]
    allowed=set(new["id"])|original
    adj=defaultdict(list)
    for u,v in edges:
        if u in allowed and v in allowed:
            adj[u].append(v)
            adj[v].append(u)
    route=[int(edge70[0,0])]
    if route[0] not in adj:
        print("traces",len(edges),"new dim1 on 70",len(new),"no path from first anchor")
        return edges
    while route[-1]!=edge70[-1,1]:
        nxt=[v for v in adj[route[-1]] if v not in route]
        if len(nxt)!=1: break
        route.append(nxt[0])
    ids=np.searchsorted(tags["id"],route)
    assert np.array_equal(tags["id"][ids],route)
    ref=seams[seams[:,4]==70]
    param={int(row[i]):row[5+i] for row in ref for i in [0,1]}
    param.update({int(v):uv[0] for v,uv in zip(new["id"],new["uv"])})
    t=np.array([param[i] for i in route])
    print("traces",len(edges),"new dim1 on 70",len(new),"traversed",len(route)-1,"nodes off path",
          len(allowed-set(route)),"missed original",len(original-set(route)),"bad order",sum(np.diff(t)>=0))
    if len(route)>1:
        arc=np.interp(t,p70[:,5],s)
        print("curve length, covered between anchors, unsupported ends",s[-1],arc[0]-arc[-1],arc[-1],s[-1]-arc[0])
    return edges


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


trial()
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
    sample(root.name,table,path_stats(source))
