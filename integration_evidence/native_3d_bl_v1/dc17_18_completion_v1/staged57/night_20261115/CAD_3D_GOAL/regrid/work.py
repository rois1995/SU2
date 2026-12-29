"""Plan whole stacks on two sealed wall meshes. The comparison never replaces the volume."""
from pathlib import Path
import struct
import subprocess
import sys
import numpy as np
from stars import sidecar
from atlas import traces

assert __debug__
home=Path(__file__).resolve().parent
kind=sys.argv[1]
src=(home/"columns.py").read_text()
exec(src.split('def events(')[0])
profile=src[src.index("def metric("):src.index("def run(")]
if kind=="hlp":
    profile=profile.replace("area mm2","area in2").replace(".5e6*twice",".5*twice")
    profile=profile.replace("altitude um","altitude in").replace("altitude[mask]*1e6","altitude[mask]")
exec(profile)
exec((home/"input.py").read_text())

def table(path):
    return np.genfromtxt(path,delimiter=",",names=True,dtype=None,encoding="ascii")

def schedules(c,tri,base):
    ids,h,g,T,s=[c[k] for k in ("wall","h0","growth","target_T","miter")]
    v=np.searchsorted(base["id"],ids)
    x=base["xyz"][v]
    d=np.column_stack([c["d"+axis] for axis in "xyz"])
    assert np.array_equal(ids,base["id"][v]) and np.array_equal(x,np.column_stack([c[k] for k in "xyz"]))
    r=d*s[:,None]
    m=metric(base["metric"][v])
    inv=np.linalg.inv(m)
    end,history,_=trajectory(x,h,g,T,r,d*np.minimum(s,2.85)[:,None],tri,inv)
    top=history[np.arange(len(x)),end]
    u,vv,w=top[tri].transpose(1,0,2)
    n=np.zeros_like(x)
    for j in tri.T:
        np.add.at(n,j,np.cross(vv-u,w-u))
    length=np.linalg.norm(n,axis=1)
    assert np.all(length>0)
    n/=length[:,None]
    dual=np.einsum("ni,nij,nj->n",n,inv,n)
    size=np.maximum(2*h*g**(end-1),5e-4)
    term=np.maximum(0,1/size**2-1/dual)[:,None,None]*np.einsum("ni,nj->nij",n,n)
    ratio=np.einsum("ni,nji->nj",normal(x[tri]),(r*h[:,None])[tri])/h[tri].mean(axis=1)[:,None]
    rank=first_order(tri,ids,ratio)
    return np.column_stack((x,d,s,h,g,T,rank,end)),base["metric"][v],term.reshape(-1,9)[:,[0,1,2,4,5,8]]

def write_plan(vertices,tri,attributes,edges):
    with open("plan.dat","w") as out:
        print(len(vertices),len(tri),len(edges),file=out)
        assert np.isfinite(vertices).all() and vertices.shape==(len(vertices),25)
        np.savetxt(out,vertices,fmt="%.17g")
        np.savetxt(out,np.column_stack((tri,attributes)),fmt="%d %d %d %d %.17g")
        if edges:
            np.savetxt(out,sorted(edges),fmt="%d %d")
    subprocess.run([str(home/"plan")],check=True)
    return np.atleast_2d(np.loadtxt("triangles.csv",delimiter=","))

def incidence(tri):
    directed=np.stack((tri,np.roll(tri,-1,axis=1)),axis=2).reshape(-1,2)
    ordered=np.sort(directed,axis=1)
    ends,ix,count=np.unique(ordered,axis=0,return_inverse=True,return_counts=True)
    assert count.max()==2
    sign=np.bincount(ix.ravel(),weights=np.where(directed[:,0]<directed[:,1],1,-1))
    assert np.all(sign[count==2]==0)
    assert len(np.unique(np.sort(tri,axis=1),axis=0))==len(tri)
    return {tuple(e) for e in ends},[tuple(e) for e in directed[count[ix.ravel()]==1]]

def example():
    tri=np.array([[4,0,1],[4,1,2],[4,2,3],[4,3,0]])
    v=np.zeros((5,25))
    v[:,:2]=[[0,0],[1,0],[1,1],[0,1],[.5,.5]]
    v[:,5:10]=[1,1,.1,1.2,.22]
    v[:,10]=np.arange(5)
    v[:,11]=2
    v[:,[13,16,18]]=1
    attr=np.tile([0.,.001],(4,1))
    for pinned,z,expected in [(False,0.,2),(True,0.,4),(False,.0011,4)]:
        v[4,12]=int(pinned)
        v[4,2]=z
        out=write_plan(v,tri,attr,[])
        assert len(out)==expected
        assert set(incidence(out[:,:3].astype(int))[1])==set(incidence(tri)[1])
    print("Flat removable centre, fixed point and excessive lift verified")

def setup(basefile,path,skin,frames):
    nw,nodes,cells=sidecar(basefile)
    c=table(path/"columns.csv")
    tri=np.loadtxt(path/"triangles.csv",delimiter=",",dtype=int)
    assert len(tri)==nw and np.array_equal(np.unique(tri),np.arange(len(c)))
    if frames is not None:
        r=table(frames)
        assert np.array_equal(r["id"],c["wall"]) and np.array_equal(c["target_T"],r["old_T"])
        c["target_T"]=r["T"]
    labels=np.loadtxt(skin,delimiter=",",skiprows=1,usecols=(1,2,3,13,14))
    def keys(t):
        return np.ascontiguousarray(np.sort(t.astype("<u8"),axis=1)).view("V24").ravel()
    expected=keys(c["wall"][tri])
    known=keys(labels[:,:3])
    order=np.argsort(known)[np.argsort(np.argsort(expected))]
    assert np.array_equal(known[order],expected) and len(np.unique(expected))==nw
    attr=labels[order,3:]
    assert (attr[:,1]>0).all()
    protected,corners,features=traces(basefile)
    wall=c["wall"]
    idx={int(v):i for i,v in enumerate(wall)}
    assert len(idx)==len(c)
    fixed=np.isin(wall,list(corners))
    edges=set()
    original,boundary=incidence(tri)
    for pair in protected:
        for v in pair:
            if v in idx: fixed[idx[v]]=True
        if all(v in idx for v in pair):
            e=tuple(sorted(idx[v] for v in pair))
            if e in original: edges.add(e)
    with basefile.open("rb") as file:
        file.seek(48+80*(len(nodes)+len(cells)))
        tag,schema,_,_,npoints,*_=struct.unpack("<8Qd",file.read(72))
        assert tag==0x4e41544956454138 and schema==9
        bindings=np.fromfile(file,dtype="<u8",count=9*npoints).reshape(-1,9)
        sel=np.searchsorted(bindings[:,0],wall)
        assert np.array_equal(bindings[sel,0],wall)
        records=bindings[sel]
        # An original corner is differentiated from a reference vertex free to move within its sheet.
        free_node=(records[:,6]==0)&(records[:,5]!=100)&(records[:,5]!=101)&~np.isin(records[:,4],list(corners|features))
        fixed|=(records[:,6]!=2)&~free_node
        print("recovered reference sites",sum(free_node&~fixed))
    frame_input(c,records)
    import shutil
    shutil.copyfile(home.parent/"goal_pack1"/kind/"plan.dat","plan.dat")
    subprocess.run([str(home/"plan"),"frame"],check=True)
    c,control=read_update("control",c,np.arange(len(c)),nodes)
    print("boundary, traces, retained, fixed",len(boundary),len(protected),len(edges),sum(fixed))
    law,m,term=schedules(c,tri,control)
    c["layers"]=law[:,11]
    out=write_plan(np.column_stack((law,fixed,m,term)),tri,attr,edges)
    after=out[:,:3].astype(int)
    assert np.all(out[:,4]>=0.) and np.all(after>=0) and after.max()<len(wall)
    retained,outer=incidence(after)
    assert edges<=retained and sorted(outer)==sorted(boundary)
    keep=np.unique(after)
    assert np.isin(fixed.nonzero()[0],keep).all()
    assert len(tri)-len(after)==2*(len(wall)-len(keep))
    print("removed",len(wall)-len(keep),"vertices,",len(tri)-len(after),"faces,",c["layers"].sum()-c["layers"][keep].sum(),"steps")
    np.savetxt("wall.csv",np.column_stack((wall[after],out[:,3:])),fmt="%d,%d,%d,%d,%.17g")
    for patch in np.unique(attr[:,0]):
        print("region",int(patch),sum(attr[:,0]==patch),sum(out[:,3]==patch))
    current,proposed=read_update("current",c,keep,nodes)
    reduced=np.searchsorted(keep,after)
    current_law,_,_=schedules(current,reduced,proposed)
    current["layers"]=current_law[:,11]
    for k in ("x","y","z"):
        ids_fixed=np.flatnonzero(fixed)
        assert np.array_equal(c[k][ids_fixed],current[k][np.searchsorted(keep,ids_fixed)])
    # Keep the untouched exterior graph for both estimates.
    volume=graph(np.searchsorted(nodes["id"],cells["v"]),len(nodes))
    for label,cloud,faces,law,patch in (("initial",c,tri,law,attr[:,0]),("packed",current,reduced,current_law,out[:,3])):
        links,_=incidence(faces)
        steps=cloud["layers"]
        added=int(steps.sum())
        edges=np.array(sorted(links))
        print(label,"pre-H8 estimate at original base size, point and edge counts, matrix+ILU, FGMRES, combined MiB")
        cost(len(nodes)+added,volume+added+int(steps[edges].sum()))
        print("base and full-row tets without first-row caps",len(cells),int(steps[faces].sum()))
        h=cloud["h0"][edges]
        L=np.linalg.norm(law[edges[:,0],:3]-law[edges[:,1],:3],axis=1)
        ratio=h.max(axis=1)/h.min(axis=1)
        print(label,"all links",len(links),"largest h0 ratio",max(ratio),"over 1.14",sum(ratio>1.14*(1+1.e-6)))
        assert np.all(np.minimum(h.min(axis=1)+.05*L,1.14*h.min(axis=1))>=h.max(axis=1)*(1-1.e-6))
        span=cloud["target_T"][edges]
        assert np.all(span.min(axis=1)+.4*L>=span.max(axis=1)*(1.-1.e-6))
        point=law[faces,:3]
        raised=law[faces,3:6]*law[faces,6,None]*law[faces,7,None]
        ratios=np.einsum("ni,nji->nj",normal(point),raised)/law[faces,7].mean(axis=1)[:,None]
        order=first_order(faces,cloud["wall"],ratios)
        chosen=ratios[np.arange(len(faces)),order[faces].argmin(axis=1)]
        print(label,"first altitude ratio min/max, short, cap",min(chosen),max(chosen),sum(chosen<.9),sum(chosen>1.08))
        np.savetxt("facets-"+label+".csv",np.column_stack((cloud["wall"][faces],patch,chosen)),
                   fmt="%d,%d,%d,%d,%.17g",header="a,b,c,patch,ratio",comments="")
    return c,tri,current,reduced,control,proposed

if kind=="example":
    example()
    sys.exit(0)
assert kind in ("m6","hlp")
exec((home/"storage.py").read_text().split("def describe(")[0])
previous=home.parent/("goal_disk1" if kind=="m6" else "goal_qualified1")
a,t,b,u,old,new=setup(previous/"base/prebl.bin" if kind=="m6" else home.parent/"goal_traceends2/prebl.bin",
                    previous, previous/"final-faces.csv" if kind=="m6" else home.parent/"goal_traceends2/prebl.csv",
                    None if kind=="m6" else home.parent/"goal_frame1/hlp/frames.csv")

# Compare the two proposed schedules using the independent implementation from the layer reader.
from volume import report
source=(home/"check_collar.py").read_text()
reader=source[source.index('def row_check('):source.index('row_check("built",')]
assert 'assert np.all((end>0)&(end<=cap))' in reader
if kind=="hlp":
    reader=reader.replace('thickness um','thickness in').replace('1e6*thick','thick')
exec(reader)
basic=measures
def measures(pts,metrics):
    global inverted
    e=pts[:,1:]-pts[:,:1]
    d=np.linalg.det(e)
    uncertain=np.flatnonzero(abs(d)<=64*np.finfo(float).eps*np.linalg.norm(e,axis=2).prod(axis=1))
    for idx in uncertain:
        d[idx]=float(vol6(*pts[idx]))
    valid=d>0.
    # Invalid cells are tallied separately and get zero shape, so the quality check also fails.
    inverted+=int((~valid).sum())
    if valid.all(): return basic(pts,metrics)
    result=np.zeros((len(pts),3))
    result[valid]=basic(pts[valid],metrics[valid])
    return result

for label,c,tr,nodes in (("initial",a,t,old),("packed",b,u,new)):
    if label=="initial" and kind=="hlp":
        path=home.parent/"goal_pack1/hlp"
        assert np.array_equal(np.loadtxt("facets-initial.csv",delimiter=",",skiprows=1),
                              np.loadtxt(path/"facets-initial.csv",delimiter=",",skiprows=1))
        print("Reuse the exact first HLPW5 schedule and census of 689991")
        continue
    inverted=0
    row_check(label,c,tr,nodes)
    print(label,"nonpositive before and after (sum)",inverted)
