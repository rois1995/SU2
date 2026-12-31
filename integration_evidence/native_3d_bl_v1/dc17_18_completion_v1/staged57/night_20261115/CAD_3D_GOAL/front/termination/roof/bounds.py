"""Lower bounds on bridge lengths after one more constrained displacement on the published stars."""
import csv
from pathlib import Path
import subprocess
import sys
import numpy as np
from stars_at_end import load, bit
from bridges import select

assert __debug__

def length(s,t):
    return 2/3*(s+t-s*t/np.where(s+t>0,s+t,1.))

def dot(a,b):
    return np.einsum('...i,...i->...',a,b)

def norm(a):
    return np.linalg.norm(a,axis=-1)

def bounds(d,m,r,n):
    # A unit test direction gives independent endpoint norm bounds by duality.
    cov=np.einsum('nkij,nj->nki',m,d)
    scale=np.sqrt(dot(cov,d[:,None,:]))
    p=np.concatenate((d[:,None,:],cov,n),axis=1)
    p/=np.where(norm(p)>0,norm(p),1.)[:,:,None]
    proj=abs(dot(p,d[:,None,:]))
    inv=np.linalg.inv(m)
    dual=np.sqrt(np.einsum('nki,nxij,nkj->nxk',p,inv,p))
    dual=np.where(dual>0,dual,1.)
    def estimate(a):
        use=np.maximum(0.,proj-(a*r[:,None,:]).sum(axis=2))
        u=np.max(use[:,None,:]/dual,axis=2)
        return length(*u.T)
    balls=estimate(np.ones((len(d),1,2)))
    cosine=np.einsum('nki,nxi->nkx',p,n)
    planes=estimate(np.sqrt(np.maximum(0.,1.-cosine*cosine)))
    current=length(*scale.T)
    assert np.all((0<=balls)&(balls<=planes+1.e-10)&(planes<=current+1.e-8))
    return current,balls,planes

def check():
    d=np.array([[0.,0.,4.],[1.6,0.,1.]])
    m=np.tile(np.eye(3),(2,2,1,1))
    r=np.ones((2,2))
    n=np.tile([0.,0.,1.],(2,2,1))
    cur,balls,planes=bounds(d,m,r,n)
    assert np.allclose(cur,[4.,np.hypot(1.6,1.)])
    assert np.allclose(balls,[2.,0.]) and np.allclose(planes,[4.,1.])
    rng=np.random.default_rng(1281)
    d=rng.normal(size=(500,3))
    b=rng.normal(size=(500,2,3,3))
    m=b@b.transpose(0,1,3,2)+.01*np.eye(3)
    r=rng.uniform(size=(500,2))
    n=rng.normal(size=(500,2,3))
    n/=norm(n)[:,:,None]
    target=bounds(d,m,r,n)[2]
    for _ in range(10):
        w=rng.normal(size=n.shape)
        w-=dot(n,w)[:,:,None]*n
        x=d+(w*(r/norm(w))[:,:,None]).sum(axis=1)
        a,b=np.sqrt(np.einsum('ni,nkij,nj->kn',x,m,x))
        assert np.all(target<=length(a,b)+1.e-10)

def table(path,k,out):
    subprocess.run(['sha256sum','--quiet','-c',f'event-{k}.sha256'],check=True,cwd=path)
    stars,bad=load(path,k)
    i,j,lo,hi,key,count=select(bad)
    assert len(key)==len(np.unique(key))
    order=np.argsort(stars['id'])
    record=stars[order[np.searchsorted(stars['id'][order],bad['id'][i])]]
    assert np.array_equal(record['id'],bad['id'][i]) and np.array_equal(record['v'],bad['v'][i])
    # Incident cells not in the ledger could only reduce the motion radius.
    ids,slots=np.unique(stars['v'],return_inverse=True)
    radius=np.full(len(ids),np.inf)
    slots=slots.reshape(-1,4)
    for t in range(4):
        move=np.where(stars['k']>0,stars['step'].min(axis=1),np.inf)
        for u in range(4):
            if t!=u:move=np.minimum(move,norm(stars['p'][:,t]-stars['p'][:,u]))
        move[(stars['k']==1)|((stars['trace']&(15^int(bit[t])))!=0)]=0.
        np.minimum.at(radius,slots[:,t],move)
    rows=np.arange(len(i))[:,None]
    pair=np.column_stack((lo,hi))
    xyz=record['p'][rows,pair]
    r=radius[np.searchsorted(ids,record['v'][rows,pair])]
    metric=record['tensor'][rows,pair][:,:,[0,1,2,1,3,4,2,4,5]].reshape(-1,2,3,3)
    tri=np.loadtxt(path/f'triangles-{k}.csv',delimiter=',',dtype=int)
    stop=np.loadtxt(path/f'stopping-{k}.csv',delimiter=',',skiprows=1)
    columns=np.loadtxt(path/f'columns-{k}.csv',delimiter=',',skiprows=1)
    corner=record['corner'][rows,pair]&127
    v=tri[record['panel'][:,None],corner%3]
    axes=columns[v,17:20]
    assert np.allclose(norm(axes),1.,atol=1.e-11,rtol=0.)
    axes/=norm(axes)[:,:,None]
    # Creases can have released rays. Give them and edge midpoints the entire ball.
    axes[(corner>=3)|(stop[v,2]==1)]=0.
    cur,free,plane=bounds(xyz[:,1]-xyz[:,0],metric,r,axes)
    assert np.allclose(cur,bad['L'][i,j],rtol=1.e-8,atol=0.)
    for minimum in [1.8,4.]:
        subset=cur>minimum
        skin=(record['skin'][:,None]&bit[pair])!=0
        for name,mask in [('all',subset),('skin',subset&skin.all(axis=1)),('below',subset&~skin.all(axis=1))]:
            out.writerow([k,minimum,name,int(mask.sum()),int(count[mask].sum()),int(np.sum(mask&(free>1.8))),
                          int(np.sum(mask&(plane>1.8))),int(np.sum(mask&(plane>4.))),
                          max(free[mask],default=0.),max(plane[mask],default=0.),max(cur[mask],default=0.)])

if __name__=='__main__':
    check()
    if len(sys.argv)>1:
        with open(sys.argv[2],'w') as stream:
            out=csv.writer(stream,lineterminator='\n')
            out.writerow('event cutoff group distinct incidences ball_over18 plane_over18 plane_over4 max_ball max_plane max_L'.split())
            for k in (1,2):table(Path(sys.argv[1]),k,out)
