"""Simultaneous motion in the tangent planes, with all layer incidence retained."""
import time
import numpy as np
from mesh import generate,stats,vol6,dot
assert __debug__

def determinant(p,exact=False):
    a,b,c=np.moveaxis(p[:,1:]-p[:,:1],1,0)
    d=dot(a,np.cross(b,c))
    if exact:
        small=abs(d)<=128*np.finfo(float).eps*np.linalg.norm(p[:,1:]-p[:,:1],axis=2).prod(axis=1)
        for i in np.flatnonzero(small): d[i]=float(vol6(*p[i]))
    return d

def gradients(p):
    a,b,c=np.moveaxis(p[:,1:]-p[:,:1],1,0)
    g=np.stack((np.cross(b,c),np.cross(c,a),np.cross(a,b)),axis=1)
    return np.concatenate((-g.sum(axis=1,keepdims=True),g),axis=1)

def repair(tet,x,n,step,free):
    axis=n[tet]
    scale=(step*free)[:,None]
    def tangent(z):
        return z-dot(z,n)[:,None]*n
    def jac(p,slots=slice(None)):
        g=gradients(p)
        return (g-dot(g,axis[slots])[...,None]*axis[slots])*scale[tet[slots]]
    def norm2(g):return np.sum(g*g,axis=(1,2))
    p=x[tet]
    L=np.sqrt(maximum_squared(p))
    buffer=32*np.finfo(float).eps*(np.max(np.abs(p),axis=(1,2))+L)*L**2
    norm=np.sqrt(norm2(jac(p)))
    assert np.isfinite(norm).all()
    denom=np.maximum(norm,buffer)
    def score(y):
        values=determinant(y[tet])
        r=np.minimum((values-buffer)/denom,0.)
        return .5*np.dot(r,r),r,values
    def gradient(y,r):
        a=np.flatnonzero(r)
        g=jac(y[tet[a]],a)/denom[a,None,None]
        index=tet[a].ravel()
        return np.stack([np.bincount(index,v.ravel(),minlength=len(y)) for v in
                         np.moveaxis(g*r[a,None,None],2,0)],axis=1),g,a
    def total(a,b):return np.sum(a*b)
    f,r,d=score(x)
    best=x.copy()
    count=(d<=0).sum()
    print("initial",len(tet),"mutable",free.sum(),"inverted",count,"locked",np.count_nonzero((d<=0)&(norm==0)))
    z=np.zeros_like(x)
    search=np.zeros_like(x)
    prev=None
    it=0
    while it<3*free.sum() and count:
        y=x+tangent(z)*scale
        g,A,active=gradient(y,r)
        beta=0.
        if prev is not None:beta=max(0.,total(g,g-prev)/total(prev,prev))
        search=beta*search-g
        directional=total(search,g)
        if directional>=0.:
            search=-g
            directional=-total(g,g)
        if not directional<0:break
        row=np.sum(A*search[tet[active]],axis=(1,2))
        alpha=-directional/np.dot(row,row)
        assert np.isfinite(alpha)
        while alpha>0.:
            q=z+alpha*search
            candidate=x+tangent(q)*scale
            fn,res,d=score(candidate)
            if fn<=f+1.e-4*alpha*directional and fn<f:break
            if np.array_equal(candidate,y):
                alpha=0.
                break
            alpha*=.5
        if not alpha:break
        z=q
        prev=g
        f,r=fn,res
        left=np.count_nonzero(d<=0.)
        if left<=count:
            best=candidate
            count=left
        it+=1
        if it&(it-1)==0 or left==0:
            print("iteration",it,"cost",f,"inverted",left,"best",count,"norm",np.max(abs(z)))
    print("stop",it,count)
    return best

def maximum_squared(p):
    return np.maximum.reduce([dot(p[:,j]-p[:,i],p[:,j]-p[:,i]) for j in range(1,4) for i in range(j)])

def boundary(tet,free,skin):
    # Every boundary face touching the movable set must belong to the outer skin.
    f=tet[:,[[1,2,3],[0,3,2],[0,1,3],[0,2,1]]].reshape(-1,3)
    f=f[free[f].any(axis=1)]
    f=f[np.arange(len(f))[:,None],(np.argmin(f,axis=1)[:,None]+np.arange(3))%3]
    u,start,count=np.unique(np.sort(f,axis=1),axis=0,return_index=True,return_counts=True)
    assert count.max()==2
    internal=count==2
    assert np.all(skin[u[~internal]])
    both=f[~skin[f].all(axis=1)]
    directed=lambda a:np.sort(a.copy().view('V'+str(3*f.itemsize)).ravel())
    assert np.array_equal(directed(both),directed(both[:,[0,2,1]]))
    print("oriented interior pairs",internal.sum(),"boundary",len(u)-internal.sum())

def run(case):
    ledgers=[]
    original=[]
    for item in generate(case):
        if callable(item):
            field=item
            break
        tag,k,keys,p,M=item
        ledgers.append((tag,k,keys,p,M))
        original.append(stats(p,M,[None,0.]))
    initial=np.stack(original).sum(axis=0)
    print("control",initial)
    assert initial[1]==(1343 if case==1 else 120)
    ids,inv=np.unique(np.concatenate([t[2] for t in ledgers]).ravel(),return_inverse=True)
    cells=inv.reshape(-1,4).astype('i4')
    x=np.empty((len(ids),3))
    start=0
    for _,_,keys,p,_ in ledgers:
        x[cells[start:start+len(keys)]]=p
        start+=len(keys)
    assert start==len(cells)
    first,normal,wall,level,sector,h,skin=field(ids)
    neg=[]
    start=0
    for _,_,keys,p,M in ledgers:
        group=cells[start:start+len(keys)]
        assert np.max(abs(p-x[group]))<=32*np.finfo(float).eps*np.max(abs(p))
        neg.extend(group[determinant(x[group],True)<=0])
        start+=len(keys)
    assert len(neg)==initial[1]
    core=np.zeros(len(ids),bool)
    core[np.unique(neg)]=True
    core&=first
    free=np.zeros_like(core)
    free[cells[core[cells].any(axis=1)]]=True
    free&=first
    active=free[cells].any(axis=1)
    local,key=np.unique(cells[active].ravel(),return_inverse=True)
    tet=key.reshape(-1,4).astype('i4')
    boundary(tet,free[local],skin[local])
    new=repair(tet,x[local],normal[local],h[local],free[local])
    delta=new-x[local]
    assert (delta[~free[local]]==0).all()
    assert (level[local][free[local]]>1).all()
    absolute=np.max(abs(dot(delta,normal[local])))
    print("max normal deviation",absolute,"relative movement",np.max(np.linalg.norm(delta,axis=1)/h[local]))
    assert absolute<128*np.finfo(float).eps*np.max(abs(x))
    x[local]=new
    post=[]
    start=0
    with open(f"trial-{case}.csv","w") as stream:
        print("part,step,total,inverted,q,J,shape,long,union,Lmax",file=stream)
        for tag,k,keys,p,M in ledgers:
            g=cells[start:start+len(keys)]
            bad=[None,0.]
            result=stats(x[g],M,bad)
            if result[1] and not any(r[1] for r in post):
                u=g[bad[0][0]]
                print("first inversion",tag,k,"ids",wall[u],"levels",level[u],"sectors",sector[u],"movable",free[u])
            post.append(result)
            start+=len(g)
            print(tag,k,*result,bad[1],sep=",",file=stream)
    print("final",np.stack(post).sum(axis=0))
    return np.stack(post)[:,1].sum()==0

def test():
    tet=np.array([[0,1,2,3]])
    x=np.array([[0.,0.,0.],[1.,0.,0.],[0.,1.,0.],[.3,.3,-.1]])
    n=np.tile([1.,0.,0.],(4,1))
    assert np.allclose(gradients(x[tet])[0,3],[0.,0.,1.])
    q=repair(tet,x,n,np.ones(4),np.array([False,False,False,True]))
    assert np.array_equal(q[:3],x[:3]) and q[3,2]>0 and q[3,0]==x[3,0]
    n[:]=[0.,0.,1.]
    assert np.array_equal(repair(tet,x,n,np.ones(4),np.array([False,False,False,True])),x)
    boundary(np.array([[0,1,2,3],[0,2,1,4]]),np.ones(5,bool),np.ones(5,bool))

if __name__=="__main__":
    test()
    passed=[]
    for case in (1,2):
        before=time.monotonic()
        passed.append(run(case))
        print("case",case,"seconds",time.monotonic()-before)
    assert all(passed), "Inverted motion"
