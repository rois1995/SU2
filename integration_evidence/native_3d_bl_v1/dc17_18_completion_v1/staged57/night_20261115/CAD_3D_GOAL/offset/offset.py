"""Circular offsets and constrained transport of displacement at each prescribed station."""
import numpy as np
from mesh import arc, control, constrain, dot, normal, profile, profile_sections, rings, strips, unit

def extension(t,x,n,T,original,opening,data):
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
    u=unit(original[free])
    labels=np.full(len(x),-1,int)
    labels[free]=np.arange(len(free))
    left=np.arange(len(v))
    right=np.roll(left.reshape(-1,3),-1,axis=1).ravel()
    i,j=np.r_[left,right],np.r_[right,left]
    keep=labels[v[i]]>=0
    a,b=labels[v[i[keep]]],labels[v[j[keep]]]
    weight=.5/np.tile(cost,2)[keep]**2
    diag=1.+np.bincount(a,weight,minlength=len(u))
    # Contributions from opposite sides of a crease use their own incident face.
    source=j[keep][b<0]
    dest=a[b<0]
    shift=(data.reshape(-1,3)[source]-original[v[source]])*weight[b<0,None]
    source=v[source]
    internal=b>=0
    a,b,weight=a[internal],b[internal],weight[internal,None]

    def reduce(index,field):
        return np.stack([np.bincount(index,values,minlength=len(u)) for values in field.T],axis=1)
    def tangent(y):
        return y-dot(y,u)[:,None]*u
    def apply(z):
        return tangent(diag[:,None]*z-reduce(a,weight*z[b]))
    def solve(gap):
        if not gap[source].any():return np.zeros_like(u)
        rhs=tangent(reduce(dest,shift*gap[source,None]))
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
        disp=tangent(z)
        assert np.max(abs(dot(disp,u)))<=64*np.finfo(float).eps*max(1.,np.max(abs(z)))
        return disp
    return free,u,solve


def panels(k,f,rank,end,depth,basis,prev,cur,middle):
    n=normal(middle)
    level=np.minimum(k-1,end[f])
    keys=rings(f,k,rank,depth,end)
    base=constrain(basis,f,k,n[:,None],level==end[f])
    target=constrain(basis,f,k,n[:,None],k==end[f])
    for j in keys.T:
        a=np.flatnonzero(end[f[np.arange(len(f)),j]]>=k)
        b=j[a]
        p=np.concatenate((prev[a],cur[a,b,None]),axis=1)
        M=np.concatenate((base[a],target[a,b,None]),axis=1)
        yield p,M,a,b,level[a]
        level[a,b]=k
        prev[a,b]=cur[a,b]
        base[a,b]=target[a,b]

def generate(case):
    t,ids,x,pos,m,initial,original,step,depth,end,rank,n,term=control(case)
    basis=m,np.linalg.inv(m),step,term
    active,data,labels,ridge,rays,cut,div=profile(x,m,n,t,end,step,depth,original)
    angular,axis,first,d,_=profile_sections(active,x,initial,original,rays,cut,depth,basis)
    free,smooth,solve=extension(t,x,n,depth[:,-1],original,active,data)
    opening=depth[:,-1]>cut
    changed=opening.copy()
    changed[free]=True
    change=data-original[t]
    assert (change[~opening[t]]==0).all()
    assert np.array_equal(depth[:,1],step[:,1])
    h=step[:,1]
    growth=step[:,2]/h
    radius=np.maximum(0,depth-cut[:,None])
    assert np.array_equal(div>0,radius>0)
    assert np.array_equal(solve(radius[:,1]),np.zeros_like(smooth))
    print("moving",len(free),"opening",len(active),"sheets",changed[t].any(axis=1).sum())
    width=div.max()+1
    def index(v,k,b):
        assert np.all((b>=0)&(b<=div[v,k])) and np.all((k>=1)&(k<=end[v]))
        key=(v*depth.shape[1]+k)*width+b
        assert key.max()<2**31
        return key.astype(np.int32)
    def pose(s,move,faces):
        f=t[faces]
        base=first[f]+(s[f]-h[f])[...,None]*original[f]+move[f]
        return base+np.maximum(0,s[f]-cut[f])[...,None]*change[faces]

    stopped=np.zeros_like(x)
    zero=np.zeros_like(d)
    for k in range(2,end.max()+1):
        faces=np.flatnonzero(changed[t].any(axis=1)&(end[t].max(axis=1)>=k))
        if not len(faces):break
        f=t[faces]
        prev=pose(depth[:,k-1],stopped,faces)
        if k==2:assert np.array_equal(prev,first[f])
        active_at_level=end[free]>=k
        field=solve(radius[:,k])
        stopped[free[active_at_level]]=field[active_at_level]
        cur=pose(depth[:,k],stopped,faces)
        assert np.array_equal(cur[end[f]<k],prev[end[f]<k])
        middle=(step[:,k]-h)/(growth-1)+.5*step[:,k]
        analytic=np.zeros_like(x)
        analytic[free]=solve(np.maximum(0,middle-cut))
        mid=pose(middle,analytic,faces)
        for p,M,i,j,level in panels(k,f,rank,end,depth,basis,prev,cur,mid):
            if not len(p):continue
            u=f[i]
            v=np.column_stack((u,u[np.arange(len(i)),j]))
            l=np.column_stack((level,np.full(len(i),k)))
            side=labels[faces[i]]
            b=np.column_stack((side,side[np.arange(len(i)),j]))*div[v,l]
            yield 0,k,index(v,l,b),p,M
        slab=strips(k,np.asarray(ridge),labels,t,rank,depth,end,angular,axis,div,cut,basis,first+d,zero,original)
        if slab is not None:
            p,M,u,steps,level,part=slab
            frozen=div[u,level]==0
            v=u[frozen]
            p[frozen]=first[v]+(depth[v,level[frozen]]-h[v])[:,None]*original[v]
            yield 1,k,index(u,level,part),p,M
    def normal_field(keys):
        v,k=divmod(keys//width,depth.shape[1])
        b=keys%width
        counts=div[v,k]
        unlock=(counts>0)|np.isin(v,free)
        unlock&=k>1
        tangent=np.zeros_like(x)
        tangent[free]=smooth
        z=tangent[v]
        moving=np.flatnonzero(counts)
        z[moving]=arc(angular,v[moving],b[moving]/counts[moving])
        assert np.allclose(np.linalg.norm(z[unlock],axis=1),1)
        return unlock,z,ids[v],k,b,step[v,k],end[v]==k,m[v],v
    yield normal_field
