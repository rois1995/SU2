"""Compare wall density and the physical consequences of single-step termination on archived fronts."""
from pathlib import Path
import hashlib
import numpy as np


def pinned(file,sha):
    b=Path(file).read_bytes()
    assert __debug__ and hashlib.sha256(b).hexdigest()==sha
    return b.decode()


exec(pinned("stages.py","93dccb57e1b5603860f3f9a89ba83c0dd043c4311e12e47846f0e3b188229113").split("if sys.argv[1:]")[0])
exec(pinned("storage.py","cf1ec4b67e36670389b51c9813b2a7237f938713143291b7c33df17ca34b3ddf").split("def describe(")[0])
collar=Path("check_collar.py").read_text()
exec(collar[collar.index("def transition("):collar.index("def row_check(")])


def spacing(name,ids,xyz,m,nodes):
    idx=np.searchsorted(nodes["id"],ids)
    assert np.array_equal(nodes["id"][idx],ids) and np.array_equal(nodes["xyz"][idx],xyz)
    metric=nodes["metric"][idx][:,:,[0,1,2,1,3,4,2,4,5]].reshape(len(idx),3,3,3)
    basis=xyz[:,1:]-xyz[:,:1]
    area=.5*np.linalg.norm(np.cross(basis[:,0],basis[:,1]),axis=1)
    gram=basis@metric.mean(axis=1)@basis.transpose(0,2,1)
    a=.5*np.sqrt(np.linalg.det(gram))
    edge=np.roll(xyz,-1,axis=1)-xyz
    u,v=[np.sqrt(np.einsum("...i,...ij,...j->...",edge,field,edge)) for field in (metric,np.roll(metric,-1,axis=1))]
    hi=np.maximum(u,v)
    r=np.minimum(u,v)/hi
    lengths=hi*(2./3.)*(1+r+r*r)/(1+r)
    assert np.all(a>0) and np.isfinite(lengths).all()
    density=4*a/np.sqrt(3.)
    # Flat, constant metric estimate. Do not interpret it as a bound for a curved surface.
    for i,tag in enumerate(markers):
        here=m==i
        if not here.any(): continue
        L=lengths[here]
        print(name,tag,"count",len(L),"area",area[here].sum(),"unit equivalents",density[here].sum(),
              "area ratio p10 p50 p90",np.percentile(density[here],[10,50,90]).tolist(),
              "edge median max",np.median(L),L.max(),"long / diagonal risk / all below half",
              np.sum(L.max(axis=1)>1.8),np.sum(L.max(axis=1)>np.sqrt(1.8**2-1)),np.sum(L.max(axis=1)<.5))
    print(name,"total",len(a),"unit equivalents",density.sum(),"flat diagonal equivalents",density.sum()/(1.8**2-1))


def forecast(path,nodes,cells,ids,groups):
    records=np.genfromtxt("../goal_audit3/plan-"+path.name+".csv",names=True,delimiter=",")
    records=records[np.argsort(records["id"])]
    wall,tri=np.unique(ids,return_inverse=True)
    tri=tri.reshape(-1,3)
    v=np.searchsorted(nodes["id"],wall)
    assert np.array_equal(records["id"],wall) and np.array_equal(nodes["id"][v],wall)
    assert np.array_equal(nodes["xyz"][v],np.column_stack([records[a] for a in "xyz"]))
    pairs=np.unique(np.sort(np.vstack([tri[:,[i,(i+1)%3]] for i in range(3)]),axis=1),axis=0)
    degree=np.bincount(pairs.ravel())
    finite=graph(np.searchsorted(nodes["id"],cells["v"]),len(nodes))
    for mode,h,T in [("local",records["h0"],records["T"]),("fixed",np.full(len(wall),.0005),records["fixed_T"])]:
        count=np.zeros(len(wall),int)
        height=np.zeros(len(wall))
        step=h.copy()
        for _ in range(48):
            room=T-height
            take=(room>1e-15)&(room>=.25*step)
            count+=take
            height+=np.where(take,np.minimum(step,room),0)
            step*=1.2
        n=transition(count,tri)
        assert np.all((n>0)&(n<=count))
        print(path.name,mode,"rows before/after",count.sum(),n.sum(),"planned cells",n[tri].sum(),"changed",np.sum(n<count))
        for end in (count,n):
            cost(len(nodes)+int(end.sum()),finite+int(end.sum()+degree@end))
        ratio=np.minimum(1,h*(1.2**n-1)/(.2*T))
        for k,tag in enumerate(markers):
            q=np.unique(tri[groups==k])
            print(tag,"rows",np.percentile(n[q],[0,10,50,90,100]).tolist(),"thickness/T",
                  np.percentile(ratio[q],[0,10,50,90,100]).tolist(),"below half",np.sum(ratio[q]<.5),"of",len(q))


assert np.array_equal(transition(np.array([2,10,4,6]),np.array([[0,1,2],[1,2,3]])),[2,3,3,4])
with open("error.csv","x") as stream:
    writer=csv.writer(stream,lineterminator="\n")
    writer.writerow("level marker triangles internal_over90 internal_max_deg fail16 fail4 fail1 area_in2 ratio50_bad ratio95_bad ratio_max max_exceeding_in vertex chord".split())
    for name in ["goal_pair2","goal_direct1",sys.argv[1]]:
        case=Path("..")/name
        nw,nodes,cells=sidecar(case/"prebl.bin")
        ids,xyz,m=table(case/"prebl.csv")
        assert len(ids)==nw
        report(name,(ids,xyz,m),read_parts(case,"witness"),False)
        spacing(name,ids,xyz,m,nodes)
        if name!=sys.argv[1]:
            forecast(case,nodes,cells,ids,m)
