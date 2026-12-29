"""Match the complete protected connectivity, measure both sides and compare to the saved 689410 band."""
import hashlib
from pathlib import Path
import sys
import numpy as np
from volume import report


def checked(file,sha):
    data=Path(file).read_bytes()
    assert __debug__ and hashlib.sha256(data).hexdigest()==sha
    return data.decode()


stage=checked("check_coordinate.py","e8bd5531dfff84938bd5577771e7c7d430112b091e4211bd682689e1fce7e0fb")
exec(stage.split("# Reuse the exact subdivision")[0])
source=checked("columns.py","a348831e6bfea1f1d46665edf2cfb4ef0ce8a23efff514a8c54f0486d9516adf")
exec(source.split("def events(")[0])
exec(source[source.index("def metric("):source.index("def run(")])


def transition(count,tri):
    cap=count.copy()
    for _ in range(49):
        old=cap.copy()
        limit=cap[tri].min(axis=1)+1
        for v in tri.T:
            np.minimum.at(cap,v,limit)
        if np.array_equal(old,cap):
            assert (np.ptp(cap[tri],axis=1)<=1).all()
            return cap
    raise AssertionError("Taper did not converge")


def row_check(label,c,tri,base,nodes=None,cells=None):
    ids,h,g,T,end,s=[c[k] for k in ("wall","h0","growth","target_T","layers","miter")]
    x=np.column_stack([c[i] for i in "xyz"])
    d=np.column_stack([c["d"+i] for i in "xyz"])
    r1=d*s[:,None]
    ray=d*np.minimum(s,2.85)[:,None]
    v=np.searchsorted(base["id"],ids)
    assert np.array_equal(base["id"][v],ids) and np.array_equal(base["xyz"][v],x)
    m=metric(base["metric"][v])
    inv=np.linalg.inv(m)
    target,plan,_=trajectory(x,h,g,T,r1,ray,tri,inv)
    cap=transition(target,tri)
    predicted=plan[np.arange(len(x)),cap]
    if nodes is None:
        # Fixed historical directions, no new volume motion. Its stops are upper bounds for this comparison.
        end=transition(end,tri)
        u,v,w=predicted[tri].transpose(1,0,2)
        n=np.zeros_like(x)
        for column in tri.T:
            np.add.at(n,column,np.cross(v-u,w-u))
        n/=np.linalg.norm(n,axis=1)[:,None]
        dual=np.einsum("ni,nij,nj->n",n,inv,n)
        size=np.maximum(2*h*g**(end-1),5e-4)
        gain=np.maximum(0,1/size**2-1/dual)
        term=gain[:,None,None]*np.einsum("ni,nj->nij",n,n)
        history=plan
    else:
        levels=np.zeros((len(x),end.max()+1),dtype=int)
        levels[:,0]=np.searchsorted(nodes["id"],ids)
        assert np.array_equal(nodes["id"][levels[:,0]],ids)
        added=len(nodes)-len(c)-end.sum()
        assert added>=0 and 3*added+end[tri].sum()==len(cells)
        offset=len(x)
        for k in range(1,end.max()+1):
            active=np.flatnonzero(end>=k)
            levels[active,k]=np.arange(offset,offset+len(active))
            offset+=len(active)+(added if k==1 else 0)
        final=levels[np.arange(len(x)),end]
        assert offset==len(nodes) and np.array_equal(nodes["id"][final],c["front"])
        term=metric(nodes["metric"][final])-m
        history=nodes["xyz"][levels]
        i,j=np.nonzero(np.arange(end.max()+1)<=end[:,None])
        error=np.max(np.abs(history[i,j]-plan[i,j]))
        print("  analytic displacement maximum error",error)
        assert error<=32*np.finfo(float).eps
        assert np.all(cells["id"][1:]>cells["id"][:-1])
    assert np.all((end>0)&(end<=cap)) and (np.ptp(end[tri],axis=1)<=1).all()
    print(label,"max steps/planned/used",target.sum(),cap.sum(),end.sum(),"tapered before motion",np.sum(cap<target),
          "shortened during motion",np.sum(end<cap),"terminal mixed faces",np.sum(np.ptp(end[tri],axis=1)>0))
    thick=np.minimum(T,h*(g**end-1)/(g-1))
    print("  thickness um and fraction",*[np.percentile(z,[0,10,50,90,100]).tolist() for z in (1e6*thick,thick/T)])
    areas,_=skin_profile(label,tri,ids,x,history,end,h,g,T,m,term)
    normals=normal(x[tri])
    ratio=np.einsum("ni,nji->nj",normals,(r1*np.minimum(h,T)[:,None])[tri])/h[tri].mean(axis=1)[:,None]
    rank=first_order(tri,ids,ratio)
    total=0
    caps=0
    before=[]
    after=[]
    rows=[]
    seen=np.zeros((len(tri),4),dtype=int)
    last=np.zeros(len(x),dtype=int)
    depth=np.zeros(len(x))
    delta=h.copy()
    for k in range(1,int(end.max())+1):
        active=end>=k
        inc=np.minimum(delta,T-depth)
        stamp=np.zeros_like(h) if k==1 else depth+.5*inc
        # Derive the three advances independently. Inactive columns keep their previous terminal point.
        slots=np.lexsort((rank[tri],stamp[tri],~active[tri]),axis=1)
        f,a=np.nonzero(np.take_along_axis(active[tri],slots,axis=1))
        t=tri[f]
        ix=np.arange(len(t))
        col=slots[f,a]
        p=t[ix,col]
        bot=last[t]+(np.argsort(slots[f],axis=1)<a[:,None])
        assert (bot[ix,col]==k-1).all() and (bot<=end[t]).all()
        pts=np.concatenate([history[t,bot],history[p,k,None]],axis=1)
        done=np.column_stack((bot==end[t],k==end[p]))
        caprow=(a==0)&(k==1)&(ratio[f,col]>1.08)
        if nodes is None:
            wall=caprow.nonzero()[0]
            point=pts[wall,:3].mean(axis=1)
            point+=(pts[wall,3]-point)/ratio[f[wall],col[wall],None]
        else:
            point=nodes["xyz"][2*len(x):2*len(x)+added] if k==1 else np.empty((0,3))
            vertices=np.column_stack((levels[t,bot],levels[p,k]))
        # Analytic row metric and the same directional increment used on the frozen exterior.
        dh=delta[t]
        mid=(dh-h[t])/(g[t]-1)+.5*dh
        off=r1[t]*np.minimum(h[t],mid)[:,:,None]+ray[t]*np.maximum(0,mid-h[t])[:,:,None]
        n=normal(x[t]+off)
        dual=np.einsum("ni,nkij,nj->nk",n,inv[t],n)
        gain=np.maximum(0,1/dh**2-1/dual)
        row=m[t]+gain[:,:,None,None]*np.einsum("ni,nj->nij",n,n)[:,None]
        M=np.concatenate([row,row[ix,col,None]],axis=1)
        plus=term[np.column_stack((t,p))]*done[:,:,None,None]
        split=caprow.nonzero()[0]
        if len(split):
            assert len(split)==len(point)
            pieces=np.array([[0,1,2,4],[0,1,4,3],[1,2,4,3],[2,0,4,3]])
            start=np.cumsum(1+3*caprow)-1-3*caprow
            positions=(start[split,None]+np.arange(4)).ravel()
            def expand(values,extra):
                out=np.repeat(values,1+3*caprow,axis=0)
                all5=np.concatenate([values[split],extra[:,None]],axis=1)
                out[positions]=all5[:,pieces].reshape((-1,)+values.shape[1:])
                return out
            if nodes is not None:
                vertices=expand(vertices,2*len(x)+np.arange(added))
            M=expand(M,row[split].mean(axis=1))
            plus=expand(plus,np.zeros((len(split),3,3)))
            pts=expand(pts,point)
            caps+=len(split)
        if nodes is not None:
            actual=cells[total:total+len(pts)]
            assert np.array_equal(nodes["id"][vertices],actual["v"]),k
            assert np.array_equal(nodes["xyz"][vertices],pts)
        def evaluate(field):
            return measures(pts,field.reshape(-1,4,9)[:,:,[0,1,2,4,5,8]])
        before.append(evaluate(M))
        result=evaluate(M+plus)
        after.append(result)
        bad=np.column_stack((result[:,0]<.2,result[:,1]<.05,result[:,2]>1.8))
        faces=np.repeat(f,1+3*caprow)
        np.add.at(seen,faces,np.column_stack((bad,bad.any(axis=1))).astype(int))
        rows.append((k,len(pts),*bad.sum(axis=0),bad.any(axis=1).sum()))
        total+=len(pts)
        last+=active
        depth+=inc*active
        delta*=g
    assert np.array_equal(last,end)
    if nodes is not None:
        assert total==len(cells) and caps==added
        print("  matched every oriented tetrahedron",total,"including subdivisions",caps)
    cell_ids=np.arange(total) if cells is None else cells["id"]
    report(label+" before interface",np.vstack(before),cell_ids)
    q,j,L=np.vstack(after).T
    bad=(q<.2)|(j<.05)|(L>1.8)
    assert bad.sum()==seen[:,3].sum()
    report(label+" with interface",np.vstack(after),cell_ids)
    if bad.any():
        i=np.flatnonzero(bad)[0]
        print("  first failure id q J L",cell_ids[i],q[i],j[i],L[i])
    for name,mask in areas:
        print("  ",name,"low q J long any",seen[mask].sum(axis=0).tolist(),"faces",np.sum(seen[mask,3]>0))
    print("  first row",rows[0],"last row",rows[-1])
    np.savetxt("layers-"+label+".csv",rows,delimiter=",",fmt="%d",header="k,count,q,J,L,any",comments="")
    np.savetxt("quality-"+label+".csv",np.column_stack((ids[tri],seen)),delimiter=",",fmt="%d",header="a,b,c,q,J,L,any",comments="")


row_check("built",c,tri,base,nodes,cells)
stored=Path("../goal_heights1/field")
_,old,_=sidecar(Path("../h8observer2/adapted_mesh_adap_00001.su2.native_bl_base"))
row_check("saved",np.genfromtxt(stored/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii"),
          np.loadtxt(stored/"triangles.csv",dtype=int,delimiter=","),old)
