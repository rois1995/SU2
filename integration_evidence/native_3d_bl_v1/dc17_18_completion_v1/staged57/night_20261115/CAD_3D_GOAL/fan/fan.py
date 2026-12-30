"""Reconstruct the original column schedules, then sweep the angular gaps on their incident faces."""
from pathlib import Path
from collections import defaultdict, Counter
import math
import sys
import time
import numpy as np
from stars import sidecar,vol6
from volume import measures

assert __debug__
exec(Path("columns.py").read_text().split("def run(")[0])

def dot(a,b):
    return np.einsum("...i,...i->...",a,b)

def unit(x):
    return x/np.linalg.norm(x,axis=-1,keepdims=True)

def size(d,M):
    return np.sqrt(np.einsum("...i,...ij,...j->...",d,M,d))

def build_sectors(x,t,n):
    # A local crease interior needs a closed link with two convex cuts.
    edges=np.stack((t,np.roll(t,-1,axis=1)),axis=2).reshape(-1,2)
    lo,hi=np.sort(edges,axis=1).T
    order=np.lexsort((hi,lo))
    keys=lo[order]*len(x)+hi[order]
    starts=np.flatnonzero(np.r_[True,keys[1:]!=keys[:-1]])
    count=np.diff(np.r_[starts,len(keys)])
    assert count.max()==2
    slot=starts[count==2]
    i,j=order[slot],order[slot+1]
    assert np.array_equal(edges[i],edges[j,::-1])
    use=dot(n[i//3],n[j//3])<.5
    i,j=i[use],j[use]
    opp=t[j//3,(j+2)%3]
    convex=dot(x[opp]-x[edges[i,0]],n[i//3])<0
    potential=np.bincount(edges[i].ravel(),minlength=len(x))==2
    potential[edges[i[~convex]]]=False
    potential[edges[order[starts[count==1]]]]=False
    ridge=[(a,b,f//3,g//3) for f,g,(a,b) in zip(i[convex],j[convex],edges[i[convex]])]
    # Link by traversing the oriented one-ring in the vertex fan.
    stars=defaultdict(dict)
    for k in range(3):
        for fi in np.flatnonzero(potential[t[:,k]]):
            v,a,b=np.roll(t[fi],-k)
            assert a not in stars[v]
            stars[v][a]=(b,fi)
    cut=defaultdict(set)
    for a,b,_,_ in ridge:
        cut[a].add(b)
        cut[b].add(a)
    label=np.zeros(t.shape,dtype=int)
    rays=np.zeros((len(x),2,3))
    for v,star in stars.items():
        assert len(cut[v])==2
        seen=set()
        for side,a in enumerate(sorted(cut[v])):
            while True:
                assert a not in seen
                seen.add(a)
                b,f=star[a]
                k,=np.nonzero(t[f]==v)[0]
                label[f,k]=side
                angle=math.acos(np.clip(unit(x[a]-x[v])@unit(x[b]-x[v]),-1.,1.))
                rays[v,side]+=n[f]*angle
                if b in cut[v]:break
                a=b
        assert len(seen)==len(star)
        rays[v]=unit(rays[v])
    print("sharp",len(i),"convex",len(ridge),"interior vertices",len(stars),flush=True)
    return potential,rays,label,ridge

def control(path):
    home=Path(sys.argv[1])
    c=np.loadtxt(home/f"goal_integral{path}"/"columns.csv",delimiter=",",skiprows=1)
    t=np.loadtxt(home/f"goal_integral{path}"/"triangles.csv",delimiter=",",dtype=int)
    _,v,_=sidecar(home/("goal_disk1/base" if path==1 else "goal_traceends2")/"prebl.bin")
    ids=c[:,0].astype(int)
    row=np.searchsorted(v["id"],ids)
    x=c[:,2:5]
    assert np.array_equal(ids,v["id"][row]) and np.array_equal(x,v["xyz"][row])
    m=metric(v["metric"][row])
    h,T,end,d,scale,g=c[:,10],c[:,12],c[:,13].astype(int),c[:,17:20],c[:,20],c[:,21]
    assert t.max()+1==len(x) and end.min()>=1 and np.all(g>1)
    initial=d*scale[:,None]
    ray=d*np.minimum(scale,2.85)[:,None]
    step=np.empty((len(x),end.max()+1))
    depth=np.zeros_like(step)
    step[:,0]=h/g
    planned=np.zeros(len(x))
    alive=np.ones(len(x),bool)
    pos=x.copy()
    for k in range(1,len(step.T)):
        step[:,k]=h if k==1 else step[:,k-1]*g
        gap=T-planned
        alive&=(gap>1.e-15)&(gap>=.25*step[:,k])
        assert alive[end>=k].all()
        delta=np.minimum(gap,step[:,k])*alive
        planned+=delta
        depth[:,k]=depth[:,k-1]+delta*(end>=k)
        pos+=(initial if k==1 else ray)*(delta*(end>=k))[:,None]
    next_h=step[:,-1].copy()
    for _ in range(end.max()+1,49):
        next_h*=g
        gap=T-planned
        alive&=(gap>1.e-15)&(gap>=.25*next_h)
        planned+=np.minimum(gap,next_h)*alive
    assert np.max(abs(pos-c[:,14:17])) < 2.e-10
    n=normal(x[t])
    ratio=dot(n[:,None],initial[t]*h[t,None])/h[t].mean(axis=1)[:,None]
    rank=first_order(t,ids,ratio)
    assert np.array_equal(np.sort(rank),np.arange(len(ids)))
    top=x+initial*h[:,None]+ray*(planned-h)[:,None]
    a,b,z=top[t].transpose(1,0,2)
    term=np.zeros_like(x)
    for vertices in t.T:np.add.at(term,vertices,np.cross(b-a,z-a))
    term=unit(term)
    dual=size(term,np.linalg.inv(m))**2
    extra=np.maximum(0,1/np.maximum(2*step[np.arange(len(x)),end],.0005)**2-1/dual)
    term=extra[:,None,None]*term[:,:,None]*term[:,None,:]
    return t,ids,x,pos,m,initial,ray,step,depth,end,rank,n,term

def profile(x,m,n,t,end,step,depth,directions):
    use,rays,labels,ridge=build_sectors(x,t,n)
    # Chord demand separates the first divergent station from the unsplit wall row.
    speed=size(rays[:,0]-rays[:,1],m)
    start=(depth*speed[:,None]>=1.)
    start[:,:2]=False
    v=np.flatnonzero(use&start.any(axis=1))
    cutoff=depth[:,-1].copy()
    cutoff[v]=depth[v,start[v].argmax(axis=1)-1]
    open_at=depth[:,-1]>cutoff
    assert np.array_equal(v,np.flatnonzero(open_at)) and np.all(cutoff>=depth[:,1])
    a,b=rays[v,0],rays[v,1]
    co=np.clip(dot(a,b),-1.,1.)
    theta=np.arccos(co)
    f=unit(b-a*co[:,None])
    basis=np.stack((a,f),axis=1)
    vmax=np.sqrt(np.linalg.eigvalsh(basis@m[v]@basis.transpose(0,2,1))[:,1])
    span=np.zeros_like(speed)
    span[v]=vmax*theta
    divisions=np.ceil(np.maximum(0,depth-cutoff[:,None])*span[:,None]).astype(int)
    print("open vertices",len(v),"peak angular divisions",divisions.max(),"extra sites",
          divisions[np.arange(step.shape[1])[None,:]<=end[:,None]].sum())
    # Necessary bound for one edge per prescribed increment on each normal.
    inv=np.linalg.inv(m)
    heights=np.diff(depth,axis=1)
    floor=heights[v,:,None]/size(rays[v],inv[v,None])[:,None]
    print("normal-step lower bound count",np.count_nonzero(floor>1.8),"of",2*end[v].sum(),
          "columns",np.any(floor>1.8,axis=(1,2)).sum(),"max",floor.max(initial=0.))
    vec=directions[t].copy()
    active=open_at[t]
    vec[active]=rays[t[active],labels[active]]
    print("sheet minimum advance projection",dot(vec,n[:,None])[active].min(initial=1.))
    return v,vec,labels,ridge,rays,cutoff,divisions

def constrain(basis,v,k,n,terminal):
    m,inv,step,term=basis
    weight=np.maximum(0.,1./step[v,k]**2-1./size(n,inv[v])**2)
    return m[v]+weight[...,None,None]*n[...,None,:]*n[...,:,None]+term[v]*terminal[...,None,None]

def stats(points,M,where):
    edges=points[:,1:]-points[:,:1]
    det=np.linalg.det(edges)
    suspect=abs(det)<=128*np.finfo(float).eps*np.linalg.norm(edges,axis=2).prod(axis=1)
    for i in np.flatnonzero(suspect):det[i]=float(vol6(*points[i]))
    ok=det>0
    q,j,L=measures(points[ok],M[ok].reshape(-1,4,9)[:,:,[0,1,2,4,5,8]]).T
    shape=(q<.2)|(j<.05)
    if not ok.all() and where[0] is None:where[0]=(int((~ok).argmax()),points[(~ok).argmax()].tolist())
    where[1]=max(where[1],L.max(initial=0.))
    return np.array([len(points),sum(~ok),sum(q<.2),sum(j<.05),sum(shape),sum(L>1.8),sum(shape|(L>1.8))])

def rings(v,layer,rank,depth,end):
    time=depth[v,layer-1]+.5*(depth[v,layer]-depth[v,layer-1])
    keys=np.lexsort((rank[v],time),axis=1)
    return keys

def sheet(k,f,vec,start,basis,rank,depth,end,x,miter):
    step=basis[2]
    h=step[f,1]
    first=x[f]+miter[f]*h[...,None]
    def pose(s):
        return first+(np.minimum(s,start[f])-h)[...,None]*ray[f]+np.maximum(0,s-start[f])[...,None]*vec
    middle=(step[f,k]-h)/(growth[f]-1)+.5*step[f,k]
    n=normal(pose(middle))
    prev=pose(depth[f,k-1])
    cur=pose(depth[f,k])
    level=np.minimum(k-1,end[f])
    keys=rings(f,k,rank,depth,end)
    base=constrain(basis,f,k,n[:,None],level==end[f])
    target=constrain(basis,f,k,n[:,None],k==end[f])
    out=np.zeros(7,dtype=int)
    first_bad=[None,0.]
    for j in keys.T:
        a=np.flatnonzero(end[f[np.arange(len(f)),j]]>=k)
        b=j[a]
        p=np.concatenate((prev[a],cur[a,b,None]),axis=1)
        M=np.concatenate((base[a],target[a,b,None]),axis=1)
        out+=stats(p,M,first_bad)
        prev[a,b]=cur[a,b]
        base[a,b]=target[a,b]
    return out,first_bad

def zipper(v,l,d,sign,identity):
    # The same two-column section must have one triangulation from either incident strip.
    row,slot=np.nonzero(d)
    amounts=d[row,slot]
    r,c=np.repeat(row,amounts),np.repeat(slot,amounts)
    index=np.arange(len(r))-np.repeat(np.cumsum(amounts)-amounts,amounts)
    angle=(index+.5)/d[r,c]
    tie=sign[r,c]*identity[r,c]
    idx=np.lexsort((tie,angle,r))
    r,c,index=r[idx],c[idx],index[idx]
    events=np.zeros((len(r),3),dtype=int)
    for a in range(3):
        prefix=np.cumsum(d[:,a])-d[:,a]
        events[:,a]=np.cumsum(c==a)-(c==a)-prefix[r]
    assert np.array_equal(events[np.arange(len(r)),c],index)
    assert np.all((events>=0)&(events<=d[r]))
    take=np.column_stack((np.broadcast_to([0,1,2],(len(r),3)),c))
    u=np.take_along_axis(v[r],take,axis=1)
    layer=np.take_along_axis(l[r],take,axis=1)
    turn=np.take_along_axis(sign[r],take,axis=1)
    steps=np.take_along_axis(d[r],take,axis=1)
    part=np.column_stack((events,index+1))
    part=np.where(turn==1,part,steps-part)
    assert np.all(part<=steps)
    return u,layer,part,steps,c

def arc(sample,v,z):
    a=sample[0][v]
    f=sample[1][v]
    t=z*sample[2][v]
    return a*np.cos(t)[...,None]+f*np.sin(t)[...,None]

def wedge(k,ridge,labels,t,rank,depth,end,rays,divisions,cutoff,basis,origin):
    # Match the swept side of each original face. Duplicate stationary corners have no area.
    ends=ridge[:,:2]
    order=rings(ends,k,rank,depth,end)
    mask=(divisions[ends,k].max(axis=1)>0)&(end[ends].max(axis=1)>=k)
    pair=ends[mask]
    fst=ridge[mask,2]
    face=t[fst]
    plus=np.column_stack([labels[fst,(face==v[:,None]).argmax(axis=1)] for v in pair.T])
    sign=(1-2*plus)[:,[0,1,0,1]]
    assert np.all((sign==1)|(sign==-1))
    corners=pair[:,[0,1,0,1]]
    top=np.minimum(k+np.array([-1,-1,0,0]),end[corners])
    patterns=np.array([[[0,1,2],[2,1,3]],[[0,1,3],[0,3,2]]])
    select=patterns[order[mask,0]].reshape(-1,3)
    v,l,orient=(np.take_along_axis(np.repeat(arr,2,axis=0),select,axis=1) for arr in (corners,top,sign))
    key=v*depth.shape[1]+l
    keep=np.all(key!=np.roll(key,1,axis=1),axis=1)
    v,l,orient,key=(obj[keep] for obj in (v,l,orient,key))
    d=divisions[v,l]
    u,layer,part,steps,moving=zipper(v,l,d,orient,key)
    z=part/np.maximum(1,steps)
    radial=arc(rays,u,z)
    radius=(depth[u,layer]-cutoff[u])[...,None]
    p=origin[u]+np.minimum(0.,radius)*ray[u]+np.maximum(0.,radius)*radial
    # The direction at half advance on a circular sector is the radial normal there.
    mid=arc(rays,u[:,3],.5*(z[:,3]+z[np.arange(len(z)),moving]))
    M=constrain(basis,u,k,mid[:,None],end[u]==layer)
    witness=[None,0.]
    out=stats(p,M,witness)
    assert out[0]==d.sum()
    return out,witness

def verify_zipper():
    # An extrusion of a right triangle between three different grids of knots.
    # Check all signs and face incidences, including traces seen in reverse.
    faces=Counter()
    def oriented(i,j,k):
        f=(i,j,k)
        faces[min(f,f[1:]+f[:1],f[2:]+f[:2])]+=1
    def trial(names,lengths,signs):
        v=np.array([names])
        sizes=np.array([lengths])
        u,l,k,m,r=zipper(v,v*0,sizes,np.array([signs]),v)
        a=(u==names[1]).astype(float)
        b=(u==names[2]).astype(float)
        t=k/np.maximum(m,1)
        p=np.stack((a,b,np.where(np.array(signs)[np.argmax(u[:,:,None]==v,axis=2)]==1,t,1-t)),axis=-1)
        assert np.all(np.linalg.det(p[:,1:]-p[:,:1])>0)
        for i,j,z,g in u*100+k:
            oriented(i,z,j)
            oriented(i,j,g)
            oriented(j,z,g)
            oriented(z,i,g)
    for count in (0,1,2,7):
        for other in (0,1,3,7):
            faces.clear()
            trial([1,2,3],[count,other,6],[1,-1,1])
            trial([1,2,4],[count,other,5],[-1,1,1])
            trace=[f for f in faces if max(f)<300]
            assert len(trace)==2*(count+other)
            for i,j,k in trace:assert faces[(i,j,k)]==faces[(i,k,j)]==1
    print("zipper controls 16")

def forced_edges(ids,t,pos,x,m,vec,depth,cutoff):
    rows=np.loadtxt('forced-initial.csv',skiprows=1,delimiter=',')
    pairs={int(v):i for i,v in enumerate(ids)}
    siblings=defaultdict(list)
    for k in range(3):
        a,b=t[:,k],t[:,(k+1)%3]
        p,q=vec[:,k],vec[:,(k+1)%3]
        for j in np.flatnonzero((depth[a,-1]>cutoff[a])|(depth[b,-1]>cutoff[b])):
            siblings[(a[j],b[j])]=p[j],q[j]
    def length(dx,a,b):
        hi,lo=sorted([math.sqrt(dx@m[a]@dx),math.sqrt(dx@m[b]@dx)],reverse=True)
        return (2./3.)*(hi+lo**2/(hi+lo))
    values=[]
    for u,v,_,T,U,lower,prior in rows:
        a,b=pairs[int(u)],pairs[int(v)]
        if abs(depth[a,-1]-T)>1.e-9 or abs(depth[b,-1]-U)>1.e-9:continue
        L=length(pos[a]-pos[b],a,b)
        assert abs(L-prior)<1.e-6
        candidates=[]
        for i,j in [(a,b),(b,a)]:
            if (i,j) not in siblings:continue
            p,q=siblings[(i,j)]
            left=pos[i]+(depth[i,-1]-cutoff[i])*(p-ray[i])
            right=pos[j]+(depth[j,-1]-cutoff[j])*(q-ray[j])
            candidates.append(length(right-left,i,j))
        values.append([u,v,lower,L,len(candidates),max(candidates,default=L)])
    a=np.asarray(values)
    assert len(a)==602
    print("forced",len(a),"touched",np.count_nonzero(a[:,4]),"remain over",np.count_nonzero(a[:,5]>1.8),
          "max old",a[:,3].max(),"max new",a[:,5].max(),"worst pair",a[a[:,3].argmax()])
    np.savetxt("forced.csv",a,delimiter=",",fmt="%d,%d,%.17g,%.17g,%d,%.17g",
               header="a,b,single_bound,single_actual,sides,opened_base",comments="")

def run_fan(path):
    global ray,growth
    t,ids,x,pos,m,initial,ray,step,depth,end,rank,n,term=control(path)
    growth=step[:,2]/step[:,1]
    basis=m,np.linalg.inv(m),step,term
    v,vec,labels,ridge,rays,cutoff,divisions=profile(x,m,n,t,end,step,depth,ray)
    if path==2:forced_edges(ids,t,pos,x,m,vec,depth,cutoff)
    co=np.clip(dot(rays[:,0],rays[:,1]),-1.,1.)
    arc_v=np.zeros_like(x)
    arc_v[v]=unit(rays[v,1]-rays[v,0]*co[v,None])
    angular=rays[:,0],arc_v,np.arccos(co)
    assert np.max(abs(arc(angular,v,np.ones(len(v)))-rays[v,1]),initial=0)<1.e-11
    origin=x+step[:,1,None]*initial+(cutoff-step[:,1])[:,None]*ray
    ridge=np.array(ridge)
    touched=(depth[:,-1]>cutoff)[t].any(axis=1)
    print("changed triangles",touched.sum(),"of",len(t))
    lines=[]
    examples=set()
    for k in range(2,end.max()+1):
        affected=((depth[t,k]>cutoff[t]).any(axis=1))&(end[t].max(axis=1)>=k)
        f=t[affected]
        if len(f)==0:continue
        for name,val in (("original",sheet(k,f,ray[f],cutoff,basis,rank,depth,end,x,initial)),
                         ("opened",sheet(k,f,vec[affected],cutoff,basis,rank,depth,end,x,initial)),
                         ("strip",wedge(k,ridge,labels,t,rank,depth,end,angular,divisions,cutoff,basis,origin))):
            counts,(bad,large)=val
            if bad is not None and name not in examples:
                print("first inversion",name,k,bad)
                examples.add(name)
            lines.append([name,k,*counts,large])
    with open(f"layer-{path}.csv","w") as out:
        print("part,step,total,inverted,q,J,shape,long,union,Lmax",file=out)
        for r in lines:print(*r,sep=",",file=out)
    for what in ("original","opened","strip"):
        group=np.array([r[2:] for r in lines if r[0]==what])
        print(what,"total inverted q J shape long union",group[:,:7].sum(axis=0).astype(int),"max",group[:,7].max())
        if what=="original":assert group[:,1].sum()==0

if __name__=="__main__":
    verify_zipper()
    for case in (1,2):
        start=time.monotonic()
        print("case",case)
        run_fan(case)
        print("elapsed",time.monotonic()-start,flush=True)
