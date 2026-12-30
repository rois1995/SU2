"""Cone constraints and the unchanged flow metric give a sufficient obstruction to an unbroken final side."""
import numpy as np

def dot(a,b):
    return np.einsum("ni,ni->n",a,b)

def p1(a,b):
    hi=np.maximum(a,b)
    lo=np.minimum(a,b)
    return 2/3*(hi+lo**2/(hi+lo))

def cone(cosine,cap):
    # Minimize e.r for |r| <= cap, n.r >= 1. Adding other constraints can only raise this bound.
    return np.where(-cap*cosine>=1.,-cap,
                    cosine-np.sqrt((cap*cap-1)*np.maximum(0.,1.-cosine*cosine)))

def obstruction(label,c,t,m,normals):
    # Check the limiting cases, including an unconstrained minimizer.
    assert np.allclose(cone(np.array([-1.,0.,1.]),3.),[-3.,-np.sqrt(8.),1.])
    n=len(c)
    ab=np.stack((t,np.roll(t,-1,axis=1)),axis=2).reshape(-1,2)
    a,b=np.unique(np.sort(ab,axis=1),axis=0).T
    ids,h,T,k,g,f=[c[key] for key in ("wall","h0","target_T","layers","growth","miter")]
    x=np.column_stack([c[j] for j in "xyz"])
    d=np.column_stack([c["d"+j] for j in "xyz"])
    first=d*f[:,None]
    ray=d*np.minimum(f,2.85)[:,None]
    depth=np.minimum(T,h*(g**k-1)/(g-1))
    assert np.all(depth>=h*(1-1.e-12))
    top=x+first*h[:,None]+ray*(depth-h)[:,None]
    e=x[b]-x[a]
    length=np.linalg.norm(e,axis=1)
    e/=length[:,None]
    incident=t.ravel()
    order=np.argsort(incident)
    offsets=np.searchsorted(incident[order],np.arange(n+1))
    light=np.ones(n,dtype=bool)
    for r in (first,ray):
        ok=np.einsum('ij,ikj->ik',normals,r[t])>=1.-1.e-11
        light[t[~ok]]=False
    eligible=light[a]&light[b]

    def term(v,u):
        # The strongest individual supporting plane has largest dot product with u.
        count=offsets[v+1]-offsets[v]
        assert count.min()>0
        start=np.cumsum(count)-count
        idx=np.repeat(offsets[v]-start,count)+np.arange(count.sum())
        cos=np.maximum.reduceat(dot(normals[order[idx]//3],np.repeat(u,count,axis=0)),start)-64*np.finfo(float).eps
        return h[v]*cone(cos,12.5)+(depth[v]-h[v])*cone(cos,2.85)
    lower=length+term(a,-e)+term(b,e)
    delta=top[b]-top[a]
    assert np.all(lower[eligible] <= dot(delta,e)[eligible]+1.e-9)
    inv=np.linalg.inv(m)
    def norm(w,M):
        return np.sqrt(np.einsum('ni,nij,nj->n',w,M,w))
    bound=np.maximum(0.,lower)*p1(1/norm(e,inv[a]),1/norm(e,inv[b]))
    actual=p1(norm(delta,m[a]),norm(delta,m[b]))
    assert np.all(bound[eligible]<=actual[eligible]+1.e-7)
    bad=eligible&(bound>1.8)
    j=np.where(eligible,bound,-1.).argmax()
    print('opening',label,'sides',len(a),'certifiable',sum(eligible),'long',sum(actual>1.8),
          'forced',sum(bad),'worst',ids[a[j]],ids[b[j]],'lower',bound[j],'real',actual[j])
    np.savetxt("forced-"+label+".csv",np.column_stack([ids[a],ids[b],length,depth[a],depth[b],bound,actual])[bad],
               fmt="%d,%d,%.17g,%.17g,%.17g,%.17g,%.17g",header="a,b,chord,Ta,Tb,minP1,actualP1",comments="")
    return a,b,length
