"""Measure the same HLPW5 forward witnesses and internal folds on the saved walls."""
from collections import Counter
import csv
from pathlib import Path
import re
import sys
import numpy as np
from stars import sidecar

assert __debug__
staged=Path("../goal_pair2")
initial=Path("../goal_trace1")
markers="Fuselage WingLower WingUpper WingTEIB WingTEOB WingTip".split()
tol=np.array([.05,.02,.02,.005,.005,.01])
codes="success border ineligible walk protected feature trace duplicate outward size validity topology memory entity near".split()


def read_parts(parent,name):
    files=[parent/f"{name}-{r}.csv" for r in range(6)]
    rows=[np.loadtxt(path,delimiter=",",ndmin=2) for path in files if path.stat().st_size]
    return np.concatenate(rows) if rows else np.empty((0,17))


def table(filename):
    t=np.loadtxt(filename,delimiter=",",skiprows=1)
    assert np.array_equal(t[:,0],np.arange(len(t)))
    m=t[:,13].astype(int)
    assert np.array_equal(tol[m],t[:,14])
    return t[:,1:4].astype(int),t[:,4:13].reshape(-1,3,3),m


def references():
    with (staged/"initial.native_ref").open() as stream:
        assert stream.readline().strip()=="SU2_NATIVE_REFERENCE_3D 9"
        nm,nf=map(int,stream.readline().split()[:2])
        tags=[stream.readline().strip().strip('"') for i in range(nm)]
        assert tags==["Farfield","Symmetry"]+markers
        fids={}
        for i in range(nf):
            a,b=map(int,stream.readline().split(maxsplit=2)[:2])
            assert a not in fids
            fids[a]=b-2
    return fids


def stage(level):
    x=read_parts(staged,f"wall-{level}")
    fids=references()
    m=np.array([fids[int(k)] for k in x[:,1]])
    assert m.min()>=0 and np.array_equal(tol[m],x[:,17])
    ids=x[:,5:17:4].astype(int)
    assert np.array_equal(np.sort(ids,axis=1),np.sort(x[:,2:5],axis=1))
    p=x[:,5:17].reshape(-1,3,4)[:,:,1:]
    order=np.lexsort(np.sort(ids,axis=1)[:,::-1].T)
    return ids[order],p[order],m[order],x[order,0].astype(int)


def prepare():
    ids,xyz,m=table(initial/"initial.csv")
    nw,base,_=sidecar(staged/"input.bin")
    index=np.searchsorted(base["id"],ids)
    assert nw==len(ids)==77264 and np.array_equal(base["id"][index],ids) and np.array_equal(base["xyz"][index],xyz)
    support={int(k):float(t) for k,t in re.findall(r"^face (\d+) ready 1 tol ([\d.e+-]+)",Path("../goal_chord1/screen.log").read_text(),re.M)}
    assert len(support)==27 and set(support)==set(read_parts(initial,"coverage_file")[:,0])
    with open("supports.txt","x") as f:
        for i,t in sorted(support.items()):
            print(i,t,file=f)
    for level in (16,4):
        ids,xyz,m,cf=stage(level)
        assert set(cf)==set(support)
        data=np.column_stack([cf,tol[m],xyz.reshape(len(ids),9)])
        np.savetxt(f"stage-{level}.txt",data,fmt="%.17g")
    # A rejected diagonal can outlive its assigned support. Only test edges still in the saved wall.
    pattern=re.compile(r"^NATIVE3D_CAD_LINK rank=\d+ edge=(\d+),(\d+) support=(\d+) opposite=\d+,\d+ ratio=([\d.e+-]+) status=(\w+)",re.M)
    with open("links.txt","x") as f:
        for case in (staged,Path("../goal_direct1")):
            requests=set()
            for rank in range(6):
                requests.update(pattern.findall((case/f"ranks/1/rank.{rank}/stdout").read_text()))
            ids,xyz,marker=table(case/"prebl.csv")
            chords=set()
            for hit in read_parts(case,"witness"):
                i,j=int(hit[0]),int(hit[6])
                if j<0 or hit[5]<=tol[marker[i]]: continue
                assert 0<=j<3
                chords.add(tuple(sorted((ids[i,j],ids[i,(j+1)%3]))))
            with open("residual-"+case.name+".txt","x") as edges_out:
                for a,b in sorted(chords):
                    print(a,b,file=edges_out)
            edges={(int(a),int(b)) for a,b,*_ in requests}
            found=set()
            for i,j in [(0,1),(1,2),(2,0)]:
                for k,edge in enumerate(zip(np.minimum(ids[:,i],ids[:,j]),np.maximum(ids[:,i],ids[:,j]))):
                    if edge not in edges: continue
                    found.add(edge)
                    s=marker[k]
                    faces=np.unique(cf[m==s])
                    for a,b,support_id,ratio,reason in sorted(requests):
                        if edge!=(int(a),int(b)) or int(support_id) not in faces: continue
                        q=.5*(xyz[k,i]+xyz[k,j])
                        print(case.name,a,b,markers[s],support_id,ratio,reason,tol[s],*q,len(faces),*faces,file=f)
                    edges.remove(edge)
            print(case.name,"sampled diagonal edges",len(edges)+len(found),"retained",len(found))


def surface(ids,xyz,m):
    assert (ids>=0).all() and len(np.unique(np.sort(ids,axis=1),axis=0))==len(ids)
    u,v,w=xyz.transpose(1,0,2)
    normal=np.cross(v-u,w-u)
    area=.5*np.linalg.norm(normal,axis=1)
    assert (area>0).all()
    normal/=2*area[:,None]
    a,b=ids.ravel(),np.roll(ids,-1,axis=1).ravel()
    edge=np.minimum(a,b)*(ids.max()+1)+np.maximum(a,b)
    order=np.argsort(edge)
    twin=np.diff(edge[order])==0
    assert not (twin[1:]&twin[:-1]).any()
    i,j=order[:-1][twin],order[1:][twin]
    # Compare normals with opposite directions along the common edge, even in an unordered facet table.
    sign=np.where(a[i]==b[j],1,-1)
    i,j=i//3,j//3
    cos=sign*np.einsum("ni,ni->n",normal[i],normal[j])
    internal=m[i]==m[j]
    return area,i[internal],j[internal],np.degrees(np.arccos(cos[internal].clip(-1,1)))


def report(label,data,hits,complete=True):
    ids,xyz,m=data
    area,i,j,angle=surface(ids,xyz,m)
    hits=hits[np.argsort(hits[:,0])]
    tri=hits[:,0].astype(int)
    if complete:
        assert np.array_equal(tri,np.arange(len(ids)))
    assert len(tri)==len(np.unique(tri)) and (tri>=0).all() and (tri<len(ids)).all()
    ratio=hits[:,3]/tol[m[tri]]
    if label=="initial":
        assert (ratio>1).sum()==16554 and hits[:,3].max()==4.2414797818629744
    if label in ("16","4"):
        text=Path("measure.log").read_text()
        rec=re.search(r"^level="+label+r" tris=(\d+) violations=(\d+) max=([\d.e+-]+) missing=0 ",text,re.M)
        assert [float(x) for x in rec.groups()]==[len(ids),int((ratio>1).sum()),hits[:,3].max()]
    if not complete:
        assert np.all(ratio>1)
    print(label,"faces",len(ids),"vertices",len(np.unique(ids)),"internal edges over 90",int((angle>90).sum()),
          "violations 16/4/1",*(int((ratio>k).sum()) for k in (16,4,1)),"impacted area in2",area[tri[ratio>1]].sum())
    for k,tag in enumerate(markers):
        here=m[tri]==k
        bad=here&(ratio>1)
        steep=(m[i]==k)&(angle>90)
        r=ratio[bad]
        stats=list(np.percentile(r,[50,95,100])) if len(r) else [0]*3
        writer.writerow([label,tag,int((m==k).sum()),int(steep.sum()),angle[m[i]==k].max(),
                         *[int((ratio[here]>v).sum()) for v in (16,4,1)],area[tri[bad]].sum(),*stats,
                         max(r,default=0)*tol[k],int((hits[here,4]>tol[k]).sum()),int((hits[here,5]>tol[k]).sum())])
    if label in ("16","4"):
        edges=set()
        for a,b in zip(ids.T,np.roll(ids,-1,axis=1).T):
            edges.update(zip(np.minimum(a,b),np.maximum(a,b)))
        outcomes=Counter()
        for rank in range(6):
            with (staged/f"chords-{rank}.csv").open() as f:
                for row in csv.DictReader(f):
                    if row["level"]!=label:
                        continue
                    a,b=sorted([int(row["a"]),int(row["b"])])
                    result=codes[int(row["result"])]
                    if result=="success":
                        assert (a,b) not in edges and int(row["id"])>=0
                    outcomes[result]+=1
        print(label,"outcomes",sorted(outcomes.items()))


if sys.argv[1:]==["prepare"]:
    prepare()
else:
    assert sys.argv[1:]==["report"]
    with open("links.csv") as f:
        counts=Counter()
        for row in csv.DictReader(f):
            reported,original,nearest=map(float,(row["reported"],row["replayed"],row["nearest_ratio"]))
            assert nearest<=original
            same=np.isfinite(original) and abs(reported-original)<=1e-12*reported
            if same and nearest<=1: assert row["nearest_face"]!=row["original"]
            status="different or missing" if not same else ("within on another face" if nearest<=1 else "remains above")
            counts[row["case"],status]+=1
        print("Saved links",sorted(counts.items()))
    with open("error.csv","x") as f:
        writer=csv.writer(f,lineterminator="\n")
        writer.writerow("level marker triangles internal_over90 internal_max_deg fail16 fail4 fail1 area_in2 ratio50_bad ratio95_bad ratio_max max_exceeding_in vertex chord".split())
        report("initial",table(initial/"initial.csv"),read_parts(initial,"coarse"))
        for level in ("16","4"):
            report(level,stage(level)[:3],read_parts(Path("."),"sample-"+level))
        for label,base in (("staged",staged),("direct",Path("../goal_direct1"))):
            report(label,table(base/"prebl.csv"),read_parts(base,"witness"),False)
