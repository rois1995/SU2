"""One constrained surface solve. Triangles keep separate directions on either side of a crease."""
import math
import time
import numpy as np
from fan import arc, constrain, control, dot, normal, profile, rings, size, stats, unit, verify_zipper, zipper

assert __debug__


def transport(t,x,n,T,original,opening,data):
    # Mark wall boundary and creases including non-splittable corners.
    v=t.ravel()
    w=np.roll(t,-1,axis=1).ravel()
    paired=np.minimum(v,w)*len(x)+np.maximum(v,w)
    keys,slot,count=np.unique(paired,return_inverse=True,return_counts=True)
    slot=slot.ravel()
    assert count.max()==2
    acc=np.zeros((len(keys),3))
    np.add.at(acc,slot,np.repeat(n,3,axis=0))
    fixed=np.zeros(len(x),bool)
    fixed[v[(count[slot]==1)|(dot(acc[slot],acc[slot])<3)]]=True
    fixed[w[count[slot]==1]]=True
    assert fixed[opening].all()
    # Distance along regular edges, in units of remaining reach.
    length=np.linalg.norm(x[w]-x[v],axis=1)
    cost=length/np.minimum(T[v],T[w])
    travel=np.full(len(x),np.inf)
    travel[opening]=0
    a,b,c=np.r_[v,w],np.r_[w,v],np.tile(cost,2)
    include=(~fixed[b])&(c<1)
    a,b,c=a[include],b[include],c[include]
    while True:
        closer=(travel[a]+c<travel[b])&(travel[a]+c<1)
        if not closer.any():break
        np.minimum.at(travel,b[closer],travel[a[closer]]+c[closer])
    free=np.flatnonzero(~fixed&np.isfinite(travel))
    result=original.copy()
    if not len(free):return result,free
    left=unit(x[w]-x[v])
    right=unit(x[np.roll(t,1,axis=1).ravel()]-x[v])
    weights=np.arccos(np.clip(dot(left,right),-1,1))
    mean=np.zeros(x.shape)
    np.add.at(mean,v,weights[:,None]*np.repeat(n,3,axis=0))
    u=unit(mean[free])
    result[free]=u
    labels=np.full(len(x),-1,int)
    labels[free]=np.arange(len(free))
    # Sum the energy of the actual edge incidences, keeping distinct crease data.
    rays=data.reshape(-1,3).copy()
    keep=labels[v]>=0
    rays[keep]=result[v[keep]]
    shift=np.roll(np.arange(len(v)).reshape(-1,3),-1,axis=1).ravel()
    i,j=np.r_[np.arange(len(v)),shift],np.r_[shift,np.arange(len(v))]
    used=labels[v[i]]>=0
    i,j=i[used],j[used]
    a,b=labels[v[i]],labels[v[j]]
    weight=.5/np.tile(cost,2)[used]**2
    diag=1.+np.bincount(a,weight,minlength=len(u))
    def reduce(index,field):
        return np.stack([np.bincount(index,values,minlength=len(u)) for values in field.T],axis=1)
    def tangent(y):
        return y-dot(y,u)[:,None]*u
    rhs=tangent(reduce(a,(rays[j]-rays[i])*weight[:,None]))
    internal=b>=0
    a,b,weight=a[internal],b[internal],weight[internal,None]
    def apply(z):
        return tangent(diag[:,None]*z-reduce(a,weight*z[b]))
    # Diagonal PCG on the tangent subspace. The unit normal part is fixed.
    z=np.zeros_like(u)
    r=rhs.copy()
    p=r/diag[:,None]
    norm0=float(np.sum(p*r))
    rho=norm0
    it=0
    while rho>norm0*1.e-20:
        assert it<3*len(free)
        Ap=apply(p)
        alpha=rho/np.sum(p*Ap)
        assert np.isfinite(alpha) and alpha>0
        z+=alpha*p
        r-=alpha*Ap
        s=r/diag[:,None]
        new=float(np.sum(s*r))
        p=s+(new/rho)*p
        rho=new
        it+=1
    assert np.linalg.norm(apply(z)-rhs)<=1.e-7*(1+np.linalg.norm(rhs))
    result[free]=u+tangent(z)
    assert np.max(abs(dot(result[free],u)-1.))<1.e-12
    proj=dot(result[t],n[:,None])
    print("transport",len(free),"iterations",it,"residual",np.linalg.norm(apply(z)-rhs),
          "min projection",proj[labels[t]>=0].min(),"max speed",np.linalg.norm(result[free],axis=1).max())
    return result,free


def projected(corner,radial,axis):
    tangent=np.cross(axis,radial)
    return corner-dot(corner,tangent)[...,None]*tangent


def profile_sections(active,x,initial,original,rays,cut,depth,basis):
    m,_,step,_=basis
    co=np.clip(dot(rays[:,0],rays[:,1]),-1.,1.)
    a,b=rays[:,0],np.zeros_like(x)
    b[active]=unit(rays[active,1]-a[active]*co[active,None])
    angle=np.arccos(co)
    axis=np.cross(a,b)
    first=x+step[:,1,None]*initial
    d=(cut-step[:,1])[:,None]*original
    length=np.linalg.norm(np.cross(axis,d),axis=1)
    base=np.stack([a,b],axis=1)
    rate=np.sqrt(np.maximum(0,np.linalg.eigvalsh(base@m@base.transpose(0,2,1))[:,1]))
    delta=np.maximum(0,depth-cut[:,None])
    divisions=np.ceil((length[:,None]+delta)*(rate*angle)[:,None]).astype(int)
    divisions[delta<=0]=0
    # Hold the angular resolution required at birth in all later sections.
    born=np.argmax(delta>0,axis=1)
    assert np.count_nonzero(born)==len(active)
    floor=divisions[np.arange(len(x)),born].copy()
    assert np.all(floor[active]>0)
    while True:
        b0=.5*angle[active]/floor[active]
        increase=length[active]*np.sin(b0)**2>=delta[active,born[active]]*np.cos(b0)
        if not increase.any():break
        floor[active[increase]]+=1
    divisions=np.where(delta>0,np.maximum(divisions,floor[:,None]),0)
    return (a,b,angle),axis,first,d,divisions


def strips(k,ridge,labels,t,rank,depth,end,angular,axis,divisions,cut,basis,first,d,original):
    ends=ridge[:,:2]
    order=rings(ends,k,rank,depth,end)
    mask=(divisions[ends,k].max(axis=1)>0)&(end[ends].max(axis=1)>=k)
    pair=ends[mask]
    if not len(pair):return None
    fst=ridge[mask,2]
    face=t[fst]
    plus=np.column_stack([labels[fst,(face==v[:,None]).argmax(axis=1)] for v in pair.T])
    sign=(1-2*plus)[:,[0,1,0,1]]
    corners=pair[:,[0,1,0,1]]
    top=np.minimum(k+np.array([-1,-1,0,0]),end[corners])
    patterns=np.array([[[0,1,2],[2,1,3]],[[0,1,3],[0,3,2]]])
    select=patterns[order[mask,0]].reshape(-1,3)
    v,l,orient=(np.take_along_axis(np.repeat(arr,2,axis=0),select,axis=1) for arr in (corners,top,sign))
    key=v*depth.shape[1]+l
    keep=np.all(key!=np.roll(key,1,axis=1),axis=1)
    v,l,orient,key=(obj[keep] for obj in (v,l,orient,key))
    cuts=divisions[v,l]
    u,layer,part,steps,moving=zipper(v,l,cuts,orient,key)
    z=part/np.maximum(1,steps)
    radial=arc(angular,u,z)
    gap=(depth[u,layer]-cut[u])[...,None]
    p=first[u]+np.where(gap>0,projected(d[u],radial,axis[u])+gap*radial,d[u]+gap*original[u])
    mid=arc(angular,u[:,3],.5*(z[:,3]+z[np.arange(len(z)),moving]))
    M=constrain(basis,u,k,mid[:,None],end[u]==layer)
    assert len(p)==cuts.sum()
    return p,M,u,steps,layer


def panels(k,f,rank,end,depth,basis,first,original,vel,cut,anchor,sector):
    step=basis[2]
    h=step[f,1]
    def pose(s):
        return first[f]+np.where((sector&(s>cut[f]))[...,None],
                     anchor+(s-cut[f])[...,None]*vel,(s-h)[...,None]*np.where(sector[...,None],original[f],vel))
    growth=step[f,2]/h
    middle=(step[f,k]-h)/(growth-1)+.5*step[f,k]
    n=normal(pose(middle))
    prev=pose(depth[f,k-1])
    cur=pose(depth[f,k])
    level=np.minimum(k-1,end[f])
    keys=rings(f,k,rank,depth,end)
    base=constrain(basis,f,k,n[:,None],level==end[f])
    target=constrain(basis,f,k,n[:,None],k==end[f])
    for j in keys.T:
        a=np.flatnonzero(end[f[np.arange(len(f)),j]]>=k)
        b=j[a]
        p=np.concatenate((prev[a],cur[a,b,None]),axis=1)
        M=np.concatenate((base[a],target[a,b,None]),axis=1)
        yield p,M,a,b,cur[a]
        prev[a,b]=cur[a,b]
        base[a,b]=target[a,b]


def forced(ids,t,depth,m,pos,terminal):
    rows=np.loadtxt('forced-initial.csv',skiprows=1,delimiter=',')
    pairs={int(v):i for i,v in enumerate(ids)}
    edges={}
    for k in range(3):
        for f,(a,b) in enumerate(zip(t[:,k],t[:,(k+1)%3])):
            edges[a,b]=(f,k)
    def length(dx,a,b):
        hi,lo=sorted([math.sqrt(dx@m[a]@dx),math.sqrt(dx@m[b]@dx)],reverse=True)
        return (2./3.)*(hi+lo**2/(hi+lo))
    values=[]
    for u,v,_,T,U,lower,prior in rows:
        a,b=pairs[int(u)],pairs[int(v)]
        L=length(pos[a]-pos[b],a,b)
        if abs(depth[a,-1]-T)>1.e-9 or abs(depth[b,-1]-U)>1.e-9:continue
        assert abs(L-prior)<1.e-6
        proposed=[]
        for i,j in [(a,b),(b,a)]:
            if (i,j) in edges:
                f,k=edges[i,j]
                proposed.append(length(terminal[f,(k+1)%3]-terminal[f,k],i,j))
        values.append([u,v,lower,L,len(proposed),max(proposed)])
    a=np.asarray(values)
    assert len(a)==602
    print("forced",len(a),"remain over",np.count_nonzero(a[:,5]>1.8),
          "max old",a[:,3].max(),"max new",a[:,5].max(),"worst pair",a[a[:,3].argmax()])
    np.savetxt("forced.csv",a,delimiter=",",fmt="%d,%d,%.17g,%.17g,%d,%.17g",
               header="a,b,single_bound,single_actual,sides,opened_base",comments="")


def run(case):
    t,ids,x,pos,m,initial,original,step,depth,end,rank,n,term=control(case)
    basis=m,np.linalg.inv(m),step,term
    active,data,labels,ridge,rays,cut,unused=profile(x,m,n,t,end,step,depth,original)
    angular,axis,first,d,div=profile_sections(active,x,initial,original,rays,cut,depth,basis)
    direction,free=transport(t,x,n,depth[:,-1],original,active,data)
    opening=depth[:,-1]>cut
    changed=opening.copy()
    changed[free]=True
    velocity=np.where(opening[t,None],data,direction[t])
    anchor=projected(d[t],velocity,axis[t])
    terminal=first[t]+np.where(opening[t,None],anchor+(depth[t,-1]-cut[t])[...,None]*velocity,
                               (depth[t,-1]-step[t,1])[...,None]*velocity)
    assert not opening[free].any() and np.max(np.abs(terminal[~changed[t]]-pos[t[~changed[t]]]))<2.e-10
    assert np.max(np.abs(dot((anchor-d[t])[opening[t]],data[opening[t]])))<1.e-10
    if case==2:forced(ids,t,depth,m,pos,terminal)
    print("case",case,"active",len(active),"free",len(free),"triangles",changed[t].any(axis=1).sum(),
          "max angular steps",div.max(),"added",div[np.arange(div.shape[1])[None,:]<=end[:,None]].sum())
    lines=[]
    example=set()
    for k in range(2,end.max()+1):
        faces=np.flatnonzero(changed[t].any(axis=1)&(end[t].max(axis=1)>=k))
        if not len(faces):continue
        f=t[faces]
        for name,field,split in (("original",original[f],np.zeros_like(f,bool)),
                                 ("sheets",velocity[faces],opening[f])):
            hits=np.zeros(7,int)
            flags=np.zeros(8,int)
            bad=[None,0.]
            for p,M,i,j,top in panels(k,f,rank,end,depth,basis,first,original,field,cut,anchor[faces],split):
                hits+=stats(p,M,bad)
                if bad[0] is None:continue
                h=dot(normal(p[:,:3]),p[:,3]-p[np.arange(len(i)),j])
                fail=np.flatnonzero(h<=0.)
                if not len(fail):continue
                u=f[i[fail]]
                flags[:4]+=np.bincount((div[u,k]>0).sum(axis=1),minlength=4)
                flags[4]+=np.count_nonzero((end[u]<k).any(axis=1))
                flags[5]+=np.count_nonzero(dot(normal(top[fail]),n[faces[i[fail]]])<=0.)
                flags[6]+=np.count_nonzero(dot(n[faces[i[fail]]],p[fail,3]-p[fail,j[fail]])<=0.)
                flags[7]+=np.count_nonzero(((div[u,k]>0)&(div[u,k-1]==0)).any(axis=1))
                if name not in example:
                    y=fail[0]
                    e=u[0]
                    advance=p[y,3]-p[y,j[y]]
                    print("failure",name,"k",k,"panel",faces[i[y]],"ids",ids[e],"moving",ids[e[j[y]]],
                          "dot initial",dot(n[faces[i[y]]],advance),"dot current",h[y],
                          "motion",advance,"height",step[e,k],"depth",depth[e,k],"cut",cut[e],"end",end[e],
                          "field",field[i[y]].ravel(),"base",x[e].ravel(),"tet",p[y].ravel())
                    example.add(name)
            assert flags[:4].sum()==hits[1]
            if name=="original":assert hits[1]==0
            lines.append([name,k,*hits,bad[1],*flags])
        slab=strips(k,np.asarray(ridge),labels,t,rank,depth,end,angular,axis,div,cut,basis,first,d,original)
        if slab is not None:
            p,M,u,steps,layer=slab
            bad=[None,0.]
            hits=stats(p,M,bad)
            flags=np.zeros(8,int)
            if hits[1]:
                rejected=np.linalg.det(p[:,1:]-p[:,:1])<=0.
                assert rejected.sum()==hits[1]
                flags[7]=np.count_nonzero(np.any((steps[rejected]>0)&
                            (div[u[rejected],layer[rejected]-1]==0),axis=1))
                flags[4]=np.count_nonzero(np.any(end[u[rejected]]<k,axis=1))
                if "strip" not in example:
                    y=bad[0][0]
                    print("failure strip k",k,"ids",ids[u[y]],"indices",layer[y],"cuts",steps[y],
                          "heights",step[u[y],k],"cut",cut[u[y]],"end",end[u[y]],"tet",p[y].ravel())
                    example.add("strip")
            lines.append(["strip",k,*hits,bad[1],*flags])
    with open(f"layer-{case}.csv","w") as out:
        print("part,step,total,inverted,q,J,shape,long,union,Lmax,zero,one,two,three,ended,flipped,backwards,birth",file=out)
        for r in lines:print(*r,sep=",",file=out)
    for name in ("original","sheets","strip"):
        group=np.array([r[2:] for r in lines if r[0]==name])
        print(name,"total inverted q J shape long union",group[:,:7].sum(axis=0).astype(int),
              "Lmax",group[:,7].max(),"flags",group[:,8:].sum(axis=0).astype(int))


def controls():
    verify_zipper()
    for turn in [np.pi/3,np.pi/2,2.*np.pi/3]:
        a=np.array([1.,math.tan(turn*.5),0.])
        axis=np.array([0.,0.,1.])
        angle=np.linspace(0.,turn,33)
        radial=np.array([np.cos(angle),np.sin(angle),np.zeros_like(angle)]).T
        p=projected(a,radial,axis)+.2*radial
        assert np.allclose(p[[0,-1]],1.2*radial[[0,-1]])
        assert np.allclose(dot(p-a,radial),.2)
        assert np.all(np.cross(p[:-1]-a,p[1:]-a)[:,2]>0.)
    print("radial controls 3")


if __name__=="__main__":
    controls()
    for case in (1,2):
        before=time.monotonic()
        run(case)
        print("elapsed",time.monotonic()-before)
