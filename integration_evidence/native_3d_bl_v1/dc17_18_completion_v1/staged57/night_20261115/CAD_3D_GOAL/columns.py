"""Re-tetrahedralize the three saved M6 layer stacks in a global, edge-consistent order."""
import heapq
from pathlib import Path
import sys
import numpy as np
from stars import sidecar,vol6
from volume import measures

assert __debug__
root=Path(sys.argv[1])


def normal(x):
    a,b,c=x.transpose(1,0,2)
    n=np.cross(b-a,c-a)
    length=np.linalg.norm(n,axis=1)
    assert np.isfinite(length).all() and (length>0).all()
    return n/length[:,None]


def first_order(tri,ids,ratio):
    # The first advancing column owns the original wall face. Remove eligible columns until exhausted.
    good=(ratio>=.9)&(ratio<=1.08)
    stars=[[] for _ in ids]
    for i,t in enumerate(tri):
        for j,v in enumerate(t):
            stars[v].append((i,j))
    bad=np.bincount(tri[~good],minlength=len(ids))
    live=np.ones(len(tri),bool)
    rank=np.full(len(ids),-1)
    queue=[(-int(ids[v]),v) for v in np.flatnonzero(bad==0)]
    heapq.heapify(queue)
    n=0
    blocked=forced=0
    while n<len(ids):
        if not queue:
            if not forced:
                blocked=int(live.sum())
            v=min(np.where(rank<0)[0],key=lambda v:(bad[v],-int(ids[v])))
            heapq.heappush(queue,(-int(ids[v]),v))
            forced+=1
        _,v=heapq.heappop(queue)
        assert rank[v]<0
        rank[v]=n
        n+=1
        for i,j in stars[v]:
            if not live[i]:
                continue
            live[i]=False
            for q,w in enumerate(tri[i]):
                if not good[i,q]:
                    bad[w]-=1
                    if bad[w]==0 and rank[w]<0:
                        heapq.heappush(queue,(-int(ids[w]),w))
    assert np.array_equal(np.sort(rank),np.arange(n)) and not live.any()
    print("first independent misses",np.sum(~good.any(axis=1)),"blocked faces",blocked,"forced columns",forced)
    return rank


def events(tri,ids,end,h,g,T,rank):
    # Timestamp every scheduled step once per column. Both incident faces use that exact ordering.
    n=int(end.max())
    k=np.arange(n)
    if rank is None:
        key=k[None,:]+np.zeros((len(ids),1))
        tie=np.broadcast_to(-np.arange(len(ids))[:,None],key.shape).copy()
        tie[:,0]=-ids.astype(int)
    else:
        s=h[:,None]*(g[:,None]**k-1)/(g[:,None]-1)
        key=s+.5*np.minimum(h[:,None]*g[:,None]**k,T[:,None]-s)
        key[:,0]=-1
        tie=np.broadcast_to(rank[:,None],key.shape)
    keep=k<end[:,None]
    order=np.lexsort((tie[keep],key[keep]))
    time=np.full(keep.shape,len(order))
    time[keep]=np.argsort(order)
    ts=time[tri].reshape(len(tri),-1)
    permutation=np.argsort(ts,axis=1)
    present=np.arange(3*n)<end[tri].sum(axis=1)[:,None]
    face=np.nonzero(present)[0]
    moving=permutation[present]//n
    step=permutation[present]%n+1
    lower=np.column_stack([np.cumsum(permutation//n==i,axis=1)[present]-(moving==i) for i in range(3)])
    assert np.array_equal(lower[np.arange(len(face)),moving]+1,step)
    assert np.all(lower<=end[tri[face]])
    return face,moving,step,lower


def shape(x,M):
    edges=x[:,1:]-x[:,:1]
    det=np.linalg.det(edges)
    suspect=np.abs(det)<=64*np.finfo(float).eps*np.linalg.norm(edges,axis=2).prod(axis=1)
    for i in np.flatnonzero(suspect):
        det[i]=float(vol6(*x[i]))
    ok=det>0
    rows=np.zeros((len(x),6),dtype=int)
    rows[:,0]=~ok
    q,j,L=measures(x[ok],M[ok].reshape(-1,4,9)[:,:,[0,1,2,4,5,8]]).T
    poor=(q<.2)|(j<.05)
    rows[ok,1:4]=np.column_stack([poor|(L>1.8),poor,L>1.8])
    return rows


def tetra(t,p,m,step,n,inv,finish,term,moving,on_wall,h):
    j=np.arange(len(t))
    # Row tensor is fixed by the analytic column law, never by the resulting lengths.
    dual=np.einsum("ni,nkij,nj->nk",n,inv[t],n)
    gain=np.maximum(0,1/step**2-1/dual)
    base=m[t]+gain[:,:,None,None]*np.einsum("ni,nj->nij",n,n)[:,None]
    M=np.concatenate([base,base[j,moving,None]],axis=1)
    if term is not None:
        M+=term[np.column_stack((t,t[j,moving]))]*finish[:,:,None,None]
    data=shape(p,M)
    if not on_wall.any():
        return data
    part=np.flatnonzero(on_wall)
    altitude=np.einsum('ni,ni->n',normal(p[part,:3]),p[part,3]-p[part,0])
    ratio=altitude/h[t[part]].mean(axis=1)
    data[part[ratio<.9],5]=1
    cap=part[ratio>1.08]
    if len(cap):
        x=p[cap,:3].mean(axis=1)
        x+=(p[cap,3]-x)/ratio[ratio>1.08,None]
        pts=np.concatenate([p[cap],x[:,None]],axis=1)
        sensor=np.concatenate([M[cap],base[cap].mean(axis=1)[:,None]],axis=1)
        data[cap]=0
        data[cap,4]=1
        for child in ([0,1,2,4],[0,1,4,3],[1,2,4,3],[2,0,4,3]):
            data[cap]+=shape(pts[:,child],sensor[:,child])
    return data


def metric(a):
    return a[:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)


def skin_profile(label,tri,ids,x,history,end,h,g,T,m,term):
    n=normal(x[tri])
    u,v,w=x[tri].transpose(1,0,2)
    twice=np.linalg.norm(np.cross(v-u,w-u),axis=1)
    pairs=np.stack([tri,np.roll(tri,-1,axis=1)],axis=2)
    edge,key,count=np.unique(np.sort(pairs.reshape(-1,2),axis=1),axis=0,return_counts=True,return_inverse=True)
    order=np.argsort(key.ravel())
    assert count.max()==2
    pos=(count.cumsum()-count)[count==2]
    i,j=order[pos]//3,order[pos+1]//3
    assert np.array_equal(pairs.reshape(-1,2)[order[pos]],pairs.reshape(-1,2)[order[pos+1],::-1])
    crease=np.einsum("ni,ni->n",n[i],n[j])<np.cos(np.pi/3)
    sharp=edge[count==2][crease]
    on_crease=np.isin(tri,np.unique(sharp))
    side=np.isin(key.ravel(),np.flatnonzero(count==2)[crease]).reshape(tri.shape)
    strip=on_crease.all(axis=1)&side.any(axis=1)
    near=on_crease.any(axis=1)&~strip
    start,finish=pairs.transpose(2,0,1)
    length=np.linalg.norm(x[start]-x[finish],axis=2)
    altitude=twice/length.max(axis=1)
    # The metric distances of the wall edges and the prospective interface constrain both sides.
    def lengths(points,field):
        d=points[start]-points[finish]
        a,b=[np.sqrt(np.einsum("nki,nkij,nkj->nk",d,field[q],d)) for q in (start,finish)]
        hi=np.maximum(a,b)
        assert np.all(hi>0)
        r=np.minimum(a,b)/hi
        return hi*(2./3.)*(1+r+r*r)/(1+r)
    wall=lengths(x,m)
    top=history[np.arange(len(ids)),end]
    free=lengths(top,m)
    common=lengths(top,m+term)
    stopped=h*(g**end-1)/(g-1)
    early=stopped+h*g**end<=T
    # Compare true displacement to the local unmodified growth schedule.
    progress=np.minimum(stopped,T)
    jump=np.max(abs(progress[start]-progress[finish])/np.minimum(h[start]*g[start]**(end[start]-1),
                                                              h[finish]*g[finish]**(end[finish]-1)),axis=1)
    flags=early[tri].any(axis=1)
    print("  skin",len(edge),"crease edges",len(sharp),"full steps missing",int(early.sum()))
    areas=[("strip",strip),("near",near),("smooth",~on_crease.any(axis=1))]
    assert sum(mask.sum() for _,mask in areas)==len(tri)
    for name,mask in areas:
        if not mask.any(): continue
        print("  ",name,int(mask.sum()),"area mm2",.5e6*twice[mask].sum(),
              "altitude um min/p50/max",np.percentile(altitude[mask]*1e6,[0,50,100]).tolist(),
              "long wall/displaced/interface",*[int((z[mask].max(axis=1)>1.8).sum()) for z in (wall,free,common)],
              "step difference p50/p95/max",np.percentile(jump[mask],[50,95,100]).tolist())
    fields=[ids[tri],strip,near,flags,twice/2,altitude,wall.min(axis=1),wall.max(axis=1),
            free.max(axis=1),common.max(axis=1),jump]
    np.savetxt("wall-"+label+".csv",np.column_stack(fields),delimiter=",",fmt="%.17g",
               header="a,b,c,strip,near,early,area,altitude,Lmin,Lmax,Ltop,Linterface,jump",comments="")
    return areas,flags


def trajectory(x,h,g,T,first,ray,tri,inv):
    # Plan to the geometric thickness cap. Neither exterior motion nor collision is presumed feasible.
    count=np.zeros(len(x),dtype=int)
    history=[x.copy()]
    distance=np.zeros(len(x))
    next_step=h.copy()
    for k in range(1,49):
        room=T-distance
        take=(room>1e-15)&(room>=.25*next_step)
        if not take.any(): break
        step=np.where(take,np.minimum(next_step,room),0)
        history.append(history[-1]+(first if k==1 else ray)*step[:,None])
        count+=take
        distance+=step
        next_step*=g
    assert count.min()>=1 and np.all(distance<=T+1e-15)
    assert np.all((T-distance<=1e-15)|(T-distance<.25*next_step)|(count==48))
    # Directional interface demand at the analytic terminal front, before any exterior propagation.
    front=x+first*h[:,None]+ray*(T-h)[:,None]
    u,v,w=front[tri].transpose(1,0,2)
    area=np.cross(v-u,w-u)
    n=np.zeros_like(x)
    for vertex in tri.T:
        np.add.at(n,vertex,area)
    n/=np.linalg.norm(n,axis=1)[:,None]
    dual=np.einsum("ni,nij,nj->n",n,inv,n)
    size=np.maximum(2*h*g**(count-1),5e-4)
    assert (dual>0).all() and (size<=100.).all()
    gain=np.maximum(0,1/size**2-1/dual)
    return count,np.stack(history,axis=1),gain[:,None,None]*np.einsum("ni,nj->nij",n,n)


def run(label,source,field,basefile,skinfile,expected,common):
    print("case",label)
    nw,base,_=sidecar(basefile)
    _,nodes,cells=sidecar(source/"front-protected.bin")
    _,out,_=sidecar(skinfile)
    c=np.genfromtxt(field/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
    tri=np.loadtxt(field/"triangles.csv",dtype=int,delimiter=",")
    assert len(tri)==nw and np.array_equal(np.loadtxt(source/"front-wall.txt",dtype="u8"),c["front"][tri])
    ids=c["wall"]
    x=np.column_stack([c[i] for i in "xyz"])
    d=np.column_stack([c["d"+i] for i in "xyz"])
    h,g,end,T,s=c["h0"],c["growth"],c["layers"],c["target_T"],c["miter"]
    assert end.min()>=1 and (g>1).all()
    v=np.searchsorted(base["id"],ids)
    assert np.array_equal(base["id"][v],ids) and np.array_equal(base["xyz"][v],x)
    m=metric(base["metric"][v])
    inv=np.linalg.inv(m)
    skin=np.searchsorted(out["id"],c["front"])
    assert np.array_equal(out["id"][skin],c["front"])
    term=metric(out["metric"][skin])-m
    added=len(nodes)-len(c)-end.sum()
    assert added>=0 and 3*added+end[tri].sum()==len(cells)
    offset=len(c)
    levels=np.zeros((len(c),end.max()+1),dtype=int)
    history=np.zeros(levels.shape+(3,))
    history[:,0]=x
    for k in range(1,end.max()+1):
        active=np.flatnonzero(end>=k)
        levels[active,k]=np.arange(offset,offset+len(active))
        offset+=len(active)+(added if k==1 else 0)
        history[active,k]=nodes["xyz"][levels[active,k]]
    assert offset==len(nodes) and np.array_equal(nodes["id"][levels[np.arange(len(c)),end]],c["front"])
    assert np.array_equal(out["xyz"][skin],history[np.arange(len(c)),end])
    areas,flags=skin_profile(label,tri,ids,x,history,end,h,g,T,m,term)
    r1=d*s[:,None]
    ray=d*np.minimum(s,2.85)[:,None]
    wall_n=normal(x[tri])
    ratio=np.einsum("ni,nji->nj",wall_n,(history[:,1]-x)[tri])/h[tri].mean(axis=1)[:,None]
    rank=first_order(tri,ids,ratio)
    target,planned,base_term=trajectory(x,h,g,T,r1,ray,tri,inv)
    assert (target>=end).all()
    columns,indices=np.nonzero(np.arange(end.max()+1)<=end[:,None])
    gap=np.max(np.abs(planned[columns,indices]-history[columns,indices]))
    print("  analytic schedule",int(target.sum()),"actual",int(end.sum()),"max coordinate difference",gap)
    assert gap<=32*np.finfo(float).eps
    del columns,indices
    for policy in ("historical","physical","prospective"):
        if policy=="prospective":
            end,history,term=target,planned,base_term
        f,move,step,bottom=events(tri,ids,end,h,g,T,None if policy=="historical" else rank)
        assert len(f)==end[tri].sum()
        if policy!="prospective":
            assert len(f)==len(cells)-3*added
        before=np.empty((len(f),6),dtype=int)
        after=np.empty_like(before)
        for start in range(0,len(f),30000):
            ix=slice(start,start+30000)
            k=step[ix]
            t=tri[f[ix]]
            i=move[ix]
            a=bottom[ix]
            j=np.arange(len(t))
            p=t[j,i]
            xyz=np.concatenate([history[t,a],history[p,k][:,None]],axis=1)
            final=np.column_stack((a==end[t],k==end[p]))
            # Audit both orders against the same target at the index of the advancing column.
            dh=h[t]*g[t]**(k[:,None]-1)
            mid=(dh-h[t])/(g[t]-1)+.5*dh
            offset=r1[t]*np.minimum(h[t],mid)[:,:,None]+ray[t]*np.maximum(0,mid-h[t])[:,:,None]
            n=normal(x[t]+offset)
            wall=(a==0).all(axis=1)
            before[ix]=tetra(t,xyz,m,dh,n,inv,final,None,i,wall,h)
            after[ix]=before[ix]
            affected=final.any(axis=1)
            if affected.any():
                after[ix][affected]=tetra(t[affected],xyz[affected],m,dh[affected],n[affected],inv,final[affected],
                                          term,i[affected],wall[affected],h)
        print(policy,"nonpositive bad shape long cap H9_low",before.sum(axis=0).tolist(),"with interface",after.sum(axis=0).tolist())
        if policy=="historical":
            assert tuple(before.sum(axis=0))==expected+(0,)
            assert tuple(after.sum(axis=0))==common+(0,)
        stopped=(bottom==end[tri[f]]).any(axis=1)
        for tag,mask in [("first",step==1),("stopped",stopped),("middle",(step!=1)&~stopped)]:
            print("  ",tag,int(mask.sum()),after[mask].sum(axis=0).tolist())
        bad=after[:,0]+after[:,1]+after[:,5]
        unique=np.unique(f[bad>0])
        print("  faces at risk",len(unique),"of",len(tri),"cell count",len(f)+3*int(after[:,4].sum()))
        if policy!="historical":
            for col in (0,1,5):
                if not after[:,col].any(): continue
                i=np.flatnonzero(after[:,col])[0]
                print("  first failure",col,"face",f[i],"wall",ids[tri[f[i]]].tolist(),"step",step[i],"lower",bottom[i].tolist(),"advance",move[i])
            per_face=np.zeros((len(tri),6),dtype=int)
            np.add.at(per_face,f,after)
            for name,mask in areas:
                print("  ",name,"nonpositive bad shape long cap H9_low",per_face[mask].sum(axis=0).tolist(),
                      "incomplete",per_face[mask&flags].sum(axis=0).tolist(),
                      "first row",after[mask[f]&(step==1)].sum(axis=0).tolist())
            np.savetxt(policy+"-"+label+".csv",np.column_stack((ids[tri],per_face)),delimiter=",",fmt="%d")


source=root/"h8observer2"
run("stored",source,root/"goal_heights1/field",source/"adapted_mesh_adap_00001.su2.native_bl_base",root/"goal_plan1/front-proposed.bin",
    (0,147949,13631,138295,561),(0,152572,12089,143068,561))
for name,before,after in [("goal_coordinate3",(0,44451,24704,26096,744),(0,50518,22011,32549,744)),
                          ("goal_matched1",(0,150907,18991,136400,596),(0,201877,26734,187818,596))]:
    source=root/name/"first"
    run(name,source,source,source/"prebl.bin",source/"front-outer.bin",before,after)
