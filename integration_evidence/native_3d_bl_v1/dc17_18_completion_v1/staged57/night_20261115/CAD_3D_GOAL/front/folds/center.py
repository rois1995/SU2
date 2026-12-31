"""Chebyshev placement of a wall point in a constrained star, in its tangent plane."""
import numpy as np
from apices import norm

def clip(poly,a,b):
    # Keep a.x + b >= 0. First clip the whole domain, then each cell of the
    # lower envelope. A maximum is attained at a vertex of one of these cells.
    result=[]
    if len(poly):
        y=poly[-1]
        dy=y@a+b
        for x in poly:
            dx=x@a+b
            if (dx<0)!=(dy<0):
                result.append(y+(x-y)*(dy/(dy-dx)))
            if dx>=0:
                result.append(x)
            y,dy=x,dx
    return result

def center(y,normal,constraints=()):
    u=np.cross(normal,np.eye(3)[np.argmin(np.abs(normal))])
    u/=norm(u)
    axes=np.stack((u,np.cross(normal,u)))
    pair=(y[:,1:]-y[:,:1])@axes.T
    i,j=pair.transpose(1,0,2)
    d=j-i
    denom=np.einsum('ij,ij->i',d,d)
    assert min(denom)>0
    a=np.stack((-d[:,1],d[:,0]),axis=1)/denom[:,None]
    b=-np.einsum('ij,ij->i',i,a)
    if np.max(b)<0:
        a,b=-a,-b
    assert min(b)>0
    xmin,ymin=np.min(i,axis=0)
    xmax,ymax=np.max(i,axis=0)
    domain=np.array([[xmin,ymin],[xmax,ymin],[xmax,ymax],[xmin,ymax]])
    for g,v in constraints:
        domain=clip(domain,axes@g,v)
    best=b.min()
    site=np.zeros(3)
    for k in range(len(b)):
        poly=domain
        for g,v in zip(a-a[k],b-b[k]):
            poly=clip(poly,g,v)
        for x in poly:
            r=min(a@x+b)
            if r>best:
                best=r
                site=x@axes
    return site

def test():
    z=np.array([[.15,.2,0],[1.,0.,0.],[0.,1.,0.],[0.,0.,0.]])
    fan=z[[[0,1,2],[0,2,3],[0,3,1]]]
    for sign in (-1,1):
        m=center(fan,np.array([0.,0.,sign]))
        assert np.allclose(z[0]+m,[.25,.25,0.])
        m=center(fan,np.array([0.,0.,sign]),[([-1.,-1.,0.],.05)])
        assert np.allclose(z[0]+m,[.2,.2,0.])

test()
