"""Determine fixed-base obstructions under H9 and build independent wall flip proposals."""
from itertools import permutations
from pathlib import Path
from atlas import traces
import sys
import numpy as np
from bindings import data
from stars import sidecar
from volume import measures

assert __debug__
exec((Path(sys.argv[1])/"columns.py").read_text().split("def run(")[0])


def mul(x,M,y):
    return np.einsum("...i,...ij,...j->...",x,M,y)


def lengths(x,M):
    d=np.roll(x,-1,axis=1)-x
    a=np.sqrt(mul(d,M,d))
    b=np.sqrt(mul(d,np.roll(M,-1,axis=1),d))
    return (2./3.)*(a*a+a*b+b*b)/(a+b)


def bound(x,M,top_M,h,check=False):
    a=x[:,1]-x[:,0]
    b=x[:,2]-x[:,0]
    area=np.linalg.norm(np.cross(a,b),axis=1)
    n=normal(x)
    edges=np.roll(x,-1,axis=1)-x
    length=lengths(x,M).max(axis=1)
    upper=[]
    for apex in [*top_M.transpose(1,0,2,3),M.mean(axis=1)]:
        tensor=(M.sum(axis=1)+apex)/4
        dual=np.einsum("nij,nj->ni",np.linalg.inv(tensor),n)
        D=np.sum(n*dual,axis=1)
        sq=mul(edges,tensor[:,None],edges)
        S=sq.sum(axis=1)
        z=np.clip(np.sqrt(2*S*D/9),.9*h,1.1*h)
        area_m=area*np.sqrt(np.linalg.det(tensor))
        q=12*np.cbrt(area_m*z/2)**2/(4*S/3+3*z*z/D)
        j=np.sqrt(2*D/(sq*np.roll(sq,-1,axis=1)).max(axis=1))*area_m
        if check:
            u=x.mean(axis=1)+dual*(z/D)[:,None]
            p=np.concatenate([x,u[:,None]],axis=1)
            metric4=np.concatenate([M,apex[:,None]],axis=1)
            truth=measures(p,metric4.reshape(-1,4,9)[:,:,[0,1,2,4,5,8]])
            np.testing.assert_allclose(truth[:,0],q,rtol=2.e-6)
            assert np.all(truth[:,1]<=j+2.e-6)
            assert np.all(truth[:,2]>=length-1.e-10)
        upper.append(np.column_stack([q,j]))
    best=np.max(np.min(np.array(upper)/[.2,.05],axis=2),axis=0)
    return np.minimum(best,1.8/length)


def result(t,check=False):
    x=wall[t]
    p=step[t]
    n=normal(x+.5*p)
    coeff=np.maximum(0,1/h[t]**2-1/mul(n[:,None],inv[t],n[:,None]))
    M=base[t]+coeff[:,:,None,None]*np.einsum("ni,nj->nij",n,n)[:,None]
    target=h[t].mean(axis=1)
    top_M=M+np.where((layers[t]==1)[:,:,None,None],outer[t]-base[t],0.)
    cap=bound(x,M,top_M,target,check)
    ratio=np.einsum("ni,nji->nj",normal(x),p)/target[:,None]
    score=[]
    for order in permutations(range(3)):
        verts=x.copy()
        current=M.copy()
        q=ratio[:,order[0]]
        ok=(q>=.9)&(q<=1.08)
        for k in order:
            new=x[:,k]+p[:,k]
            tet=np.concatenate([verts,new[:,None]],axis=1)
            field=np.concatenate([current,top_M[:,k:k+1]],axis=1)
            ok&=np.linalg.det(tet[:,1:]-tet[:,:1])>0
            use=np.flatnonzero(ok)
            if len(use):
                values=measures(tet[use],field[use].reshape(-1,4,9)[:,:,[0,1,2,4,5,8]])
                ok[use]&=(values[:,0]>=.2)&(values[:,1]>=.05)&(values[:,2]<=1.8)
            verts[:,k]=new
            current[:,k]=top_M[:,k]
        score.append(ok)
    valid=np.any(score,axis=0)
    assert np.all(cap[valid]>=1-2.e-6)
    return cap,valid,lengths(top[t],outer[t]).max(axis=1)


def folded(x,pair):
    a=normal(x[pair[:,0]])
    b=normal(x[pair[:,1]])
    return np.einsum("ni,ni->n",a,b)<=0


def rewire():
    incidence={}
    for i,face in enumerate(tri):
        for a,b,v in (face,np.roll(face,1),np.roll(face,-1)):
            assert (a,b) not in incidence
            incidence[a,b]=i,v
    assert {tuple(sorted(ids[[a,b]])) for a,b in incidence if (b,a) not in incidence}<=locks
    facets={tuple(sorted(f[:3])):f[3] for f in faces}
    lookup=dict(sheets)
    sheet=np.array([lookup[facets[tuple(sorted(t))]] for t in ids[tri]])
    pairs=[]
    for (a,b),(i,v) in incidence.items():
        if a>=b or (b,a) not in incidence or tuple(sorted(ids[[a,b]])) in locks:
            continue
        j,w=incidence[b,a]
        if (v,w) in incidence or (w,v) in incidence or sheet[i]!=sheet[j] or (valid[i] and valid[j]):
            continue
        if ids[v] in constrained and ids[w] in constrained:
            continue
        pairs.append((i,j,a,b,v,w))
    a=np.asarray(pairs)
    assert len(a)>0
    new=a[:,[[4,2,5],[4,5,3]]]
    subset=~(folded(wall,new)|folded(top,new))
    for pos in [wall,top]:
        axis=normal(pos[tri[a[:,0]]])+normal(pos[tri[a[:,1]]])
        for k in range(2):
            subset&=np.einsum("ni,ni->n",axis,normal(pos[new[:,k]]))>0
    a,new=a[subset],new[subset]
    cap,feasible,upper=result(new.reshape(-1,3))
    ok=feasible.reshape(-1,2).all(axis=1)&(upper.reshape(-1,2)<=1.8).all(axis=1)
    ranking=np.argsort(np.minimum(bounds[a[:,0]],bounds[a[:,1]]),kind="stable")
    used=set()
    accepted=[]
    proposed=tri.copy()
    for k in ranking:
        i,j,*nodes=a[k]
        if not ok[k] or not used.isdisjoint(nodes):
            continue
        used.update(nodes)
        proposed[[i,j]]=new[k]
        accepted.append([i,j,*ids[nodes]])
    assert len(accepted)==len(used)//4
    cap,first,term=result(proposed)
    assert np.all(first[valid]) and np.all(term[terminal<=1.8]<=1.8)
    print("pairs free, oriented, first, also upper, independent",len(pairs),len(a),
          feasible.reshape(-1,2).all(axis=1).sum(),ok.sum(),len(accepted))
    print("after proposal blocked, impossible upper bound, long front",sum(~first),sum(cap<1-2.e-6),sum(term>1.8))
    np.savetxt(prefix+"-proposals.csv",accepted,fmt="%d",delimiter=",",header="i,j,a,b,v,w")


def sizing():
    p=wall[tri]
    u,v,w=p.transpose(1,0,2)
    a,b=v-u,w-u
    field=base[tri].mean(axis=1)
    area=.5*np.sqrt(mul(a,field,a)*mul(b,field,b)-mul(a,field,b)**2)
    length=lengths(p,base[tri])
    print("base area in metric",area.sum(),"base edge p10,50,90,100",np.percentile(length,[10,50,90,100]))
    # Density estimates use equilateral triangles in a locally constant field, excluding the rim.
    for side in [1.,np.sqrt(1.8**2-1.),1.8]:
        factor=4/(np.sqrt(3.)*side*side)
        print("equilateral side, faces, additional BL vertices",side,factor*area.sum(),
              .5*factor*np.dot(area,layers[tri].mean(axis=1)))


for directory in sys.argv[2:]:
    root=Path(directory)
    prefix=root.name
    print(prefix)
    saved=(root/"first"/"columns.csv").is_file()
    if saved:
        path=root/"first"
        source=path/"prebl.bin"
        c=np.genfromtxt(path/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
        tri=np.loadtxt(path/"triangles.csv",dtype=int,delimiter=",")
        ids=c["wall"]
    else:
        source=root/"result.bin"
        c=np.genfromtxt(root/"plan-goal_curve1.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
        c=c[c["id"].argsort()]
        ids=c["id"]
        faces=np.loadtxt(root/"prebl.csv",dtype=int,delimiter=",",skiprows=1,usecols=(1,2,3))
        tri=np.searchsorted(ids,faces)
        assert np.array_equal(ids[tri],faces) and np.array_equal(ids,np.unique(faces))
    nw,b,_=sidecar(source)
    _,faces,sheets=data(source)
    locks,corners=traces(source)
    constrained={v for edge in locks for v in edge}|corners
    v=np.searchsorted(b["id"],ids)
    assert np.array_equal(b["id"][v],ids) and len(tri)==nw
    wall=b["xyz"][v]
    assert np.array_equal(wall,np.column_stack([c[i] for i in "xyz"]))
    base=metric(b["metric"][v])
    inv=np.linalg.inv(base)
    h=c["h0"]
    d=np.column_stack([c["d"+i] for i in "xyz"])
    height=h if saved else np.minimum(c["T"],h)
    step=d*(height*c["miter"])[:,None]
    if saved:
        _,u,_=sidecar(path/"front-protected.bin")
        w=np.searchsorted(u["id"],c["front"])
        assert np.array_equal(u["id"][w],c["front"])
        top=u["xyz"][w]
        outer=metric(u["metric"][w])
        layers=c["layers"]
    else:
        sense=np.einsum("ni,ni->n",normal(wall[tri]),d[tri].sum(axis=1))
        if np.median(sense)<0:
            tri=tri[:,::-1]
        assert np.median(np.einsum("ni,ni->n",normal(wall[tri]),d[tri].sum(axis=1)))>0
        layers,points,term=trajectory(wall,h,np.full_like(h,1.2),c["T"],d*c["miter"][:,None],
                                      d*np.minimum(c["miter"],2.85)[:,None],tri,inv)
        top=points[np.arange(len(ids)),layers]
        assert layers.sum()==2853401
        outer=base+term
        del points
    assert layers.min()>1 if saved else layers.min()==1
    print("first layer termination on panels",np.sum((layers[tri]==1).any(axis=1)))
    sizing()
    bounds,valid,terminal=result(tri,True)
    impossible=bounds<1-2.e-6
    restricted=np.isin(ids[tri],list(constrained)).sum(axis=1)
    print("protected current edges, corners, vertices",len(locks),len(corners),np.isin(ids,list(constrained)).sum())
    print("before proposal blocked, impossible upper bound, long front",sum(~valid),sum(impossible),sum(terminal>1.8))
    print("impossible by number of constrained vertices 0 through 3",np.bincount(restricted[impossible],minlength=4))
    if impossible.any():
        i=np.argmin(bounds)
        print("worst",i,ids[tri[i]],"upper margin",bounds[i],"h0",h[tri[i]],"center",wall[tri[i]].mean(axis=0))
    np.savetxt(prefix+"-bases.csv",np.column_stack((ids[tri],bounds,valid,terminal,restricted)),
               fmt=["%d"]*3+["%.17g","%d","%.17g","%d"],delimiter=",",header="a,b,c,upper,prism,Ltop,constrained")
    rewire()
