"""Count blocks needed by the two implicit RANS systems on a conforming extruded graph."""
from itertools import combinations
from pathlib import Path
import json
import os
import sys
import numpy as np
from stars import sidecar

assert __debug__
opts=json.loads((Path(os.environ["STUDY"])/"build/meson-info/intro-buildoptions.json").read_text())
assert [o["value"] for o in opts if o["name"]=="enable-mixedprec"]==[False]


def graph(v,n):
    assert len(v) and v.min()>=0 and v.max()<n and n*n<2**63
    edges=np.empty((len(v),len(v[0])*(len(v[0])-1)//2),dtype=np.int64)
    for k,(a,b) in enumerate(combinations(v.T,2)):
        assert (a!=b).all()
        edges[:,k]=np.minimum(a,b)*n+np.maximum(a,b)
    return len(np.unique(edges))


def cost(points,edges):
    # Both Jacobians store a diagonal block per node, one directed block per neighbour, and an ILU copy.
    # No halo replicas, fill, H9 caps, changes to the exterior, or other SU2 storage are included.
    matrix=2*8*(5**2+1)*(points+2*edges)
    vectors=2*(20+1)*5*8*points
    print(points,edges,*(round(x/(1<<20),2) for x in (matrix,vectors,matrix+vectors)))


def describe(points,volume,skin,wall):
    print("base vertices edges, wall vertices edges",points,volume,skin,wall)
    print("uniform rows, vertices, edges, 2 matrices + 2 ILU MiB, flow Krylov capacity MiB, combined MiB")
    for steps in (0,10,20,25,30,35,40):
        v=points+skin*steps
        e=volume+(skin+2*wall)*steps
        print(steps,end=" ")
        cost(v,e)
    initial=416*(points+2*volume)
    extra=416*(3*skin+4*wall)
    print("Last uniform count under 19073 MiB for matrices alone",(19073*(1<<20)-initial)//extra)


def planned(root,nodes,wall,ids,tri,volume):
    data=np.genfromtxt("plan-"+root.name+".csv",names=True,delimiter=",")
    data=data[np.argsort(data["id"])]
    assert np.array_equal(data["id"],ids)
    assert np.array_equal(np.column_stack([data[i] for i in "xyz"]),nodes["xyz"][np.searchsorted(nodes["id"],ids)])
    assert np.array_equal(ids[tri],wall)
    edges=np.unique(np.sort(np.vstack([tri[:,[a,b]] for a,b in combinations(range(3),2)]),axis=1),axis=0)
    d=np.bincount(edges.ravel(),minlength=len(ids))
    h=data["h0"]
    assert np.all((.0005<=h)&(h<=.02)) and np.isfinite(data["T"]).all()
    ratios=h[edges].max(axis=1)/h[edges].min(axis=1)
    print("h0 min median max",np.percentile(h,[0,50,100]),"max adjacent ratio",ratios.max(),
          "over 1.14",int((ratios>1.14*(1+1e-6)).sum()),"with CAD derivatives",int(data["diff"].sum()))
    for mode,height,T in [("constant",np.full_like(h,.0005),data["fixed_T"]),("local",h,data["T"])]:
        step=height.copy()
        done=np.zeros_like(h)
        end=np.zeros(len(h),dtype=int)
        for k in range(48):
            room=T-done
            active=(room>1e-15)&(room>=.25*step)
            end+=active
            done+=np.where(active,np.minimum(room,step),0.)
            step*=1.2
        assert end.min()>=1 and np.all(done<=T+1e-14)
        # Each column step adds one axial edge and one new cross edge per incident wall edge.
        extra=int(end.sum())
        cross=int(d@end)
        assert cross==int(end[edges].sum())
        print(mode,"rows min median mean max",end.min(),np.median(end),end.mean(),end.max(),
              "extra vertices",extra,"uncapped tets",int(end[tri].sum()),"T median",np.median(T))
        cost(len(nodes)+extra,volume+extra+cross)


assert graph(np.array([[0,1,2,3],[2,1,0,4]]),5)==9
# Splitting a triangular prism into 3 conforming tetrahedra adds 3 axial, 3 top and 3 diagonal edges.
p=np.array([[0,1,2,3],[3,1,2,4],[3,4,2,5]])
assert graph(p,6)==3+3+2*3
for arg in sys.argv[1:]:
    root=Path(arg)
    cfg=dict(line.split("=",1) for line in (root/"run.cfg").read_text().splitlines() if "=" in line and not line.startswith("%"))
    for key,value in dict(SOLVER="RANS", KIND_TURB_MODEL="SA", LINEAR_SOLVER_PREC="ILU", LINEAR_SOLVER="FGMRES",
                          LINEAR_SOLVER_ITER="20", TIME_DISCRE_FLOW="EULER_IMPLICIT", TIME_DISCRE_TURB="EULER_IMPLICIT").items():
        assert cfg[key].strip()==value
    nw,nodes,cells=sidecar(root/"prebl.bin")
    wall=np.loadtxt(root/"prebl.csv",delimiter=",",skiprows=1,usecols=(1,2,3),dtype=int)
    assert nw==len(wall)
    ids,tri=np.unique(wall,return_inverse=True)
    assert np.array_equal(nodes["id"][np.searchsorted(nodes["id"],ids)],ids)
    print(arg,"wall faces",nw,"tetrahedra",len(cells))
    volume=graph(np.searchsorted(nodes["id"],cells["v"]),len(nodes))
    tri=tri.reshape(-1,3)
    describe(len(nodes),volume,len(ids),graph(tri,len(ids)))
    planned(root,nodes,wall,ids,tri,volume)

    if Path("after.bin").is_file():
        c=np.genfromtxt("columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
        c=c[np.argsort(c["wall"])]
        assert np.array_equal(c["wall"],ids)
        edges=np.unique(np.sort(np.vstack([tri[:,[a,b]] for a,b in combinations(range(3),2)]),axis=1),axis=0)
        end=c["layers"]
        _,skin,exterior=sidecar(Path("after.bin"))
        ext=graph(np.searchsorted(skin["id"],exterior["v"]),len(skin))
        protected=sum(Path(f"interior-{r}.bin").stat().st_size//32 for r in range(6))
        protected+=len(sidecar(Path("explicit.bin"))[2])
        caps=protected-int(end[tri].sum())
        assert caps>=0 and caps%3==0 and np.all(end>0)
        caps//=3
        print("realized after H8, protected tets, caps, outer vertices and edges",protected,caps,len(skin),ext)
        cost(len(skin)+int(end.sum())+caps,ext+int(end.sum()+end[edges].sum())+4*caps)
