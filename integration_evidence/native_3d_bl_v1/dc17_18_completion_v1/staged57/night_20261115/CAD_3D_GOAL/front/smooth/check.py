"""Measure the post-construction trial on the exact signed support of 690192."""
import ctypes as ct
from hashlib import sha256
from pathlib import Path
import sys
import time
import numpy as np
from volume import measures
assert __debug__
api=ct.CDLL('./motion.so')
api.improve.argtypes=[ct.c_int]*3+[ct.c_void_p]*9+[ct.c_int,ct.c_void_p]
api.cost.argtypes=[ct.c_void_p,ct.c_void_p,ct.c_int,ct.c_void_p]
api.cost.restype=ct.c_double

def refs(*args):
    for x in args:
        assert x.flags.c_contiguous
        yield x.ctypes.data

def test():
    # A skew sliver has active shape, Jacobian and size costs. Check the
    # Cartesian derivatives independently of the C++ implementation.
    x=np.array([[0.,0.,0.],[2.,.1,.02],[.2,4.,-.01],[.3,.5,.006]])
    m=np.tile([1.,-.1,.1,.4,.02,3.],(4,1))
    m[1,3]=2.
    def cost(p):
        q,j,l=measures(p[None],m[None])[0]
        r=np.maximum(1.,np.array([.2/q,.05/j,l/1.8]))
        return .5*np.sum(np.log(r)**2)
    for i in range(4):
        gradient=np.zeros(3)
        f=api.cost(*refs(x,m),i,gradient.ctypes.data)
        assert np.isclose(f,cost(x),rtol=1.e-12)
        for k in range(3):
            e=np.zeros_like(x)
            e[i,k]=1.e-8
            g=(cost(x+e)-cost(x-e))/(2.e-8)
            assert np.isclose(g,gradient[k],rtol=1.e-5,atol=2.e-6),(g,gradient[k])
    print('independent log-penalty and four-corner derivatives passed')

def report(name,p,t,m,group,guard):
    quality=[]
    clearance=[]
    for lo in range(0,len(t),50000):
        block=slice(lo,lo+50000)
        y=p[t[block]]
        quality.append(measures(y,m[block]))
        span=np.zeros(len(y))
        area=np.zeros(len(y))
        for i in range(4):
            for j in range(i):
                span=np.maximum(span,np.linalg.norm(y[:,i]-y[:,j],axis=1))
            face=np.cross(y[:,(i+1)%4]-y[:,i],y[:,(i+2)%4]-y[:,i])
            area=np.maximum(area,np.linalg.norm(face,axis=1))
        d=np.linalg.det(y[:,1:]-y[:,:1])/(span*area)
        clearance.append(d-guard[block])
    gap=np.concatenate(clearance)
    print(name,'minimum clearance',gap.min(),'violations',(gap<=0).sum())
    assert np.all(gap>0)
    out=[]
    values=np.concatenate(quality)
    for i,label in enumerate(('sheet','arc','join','exterior')):
        q,j,l=values[group==i].T
        shape=(q<.2)|(j<.05)
        severe=(q<.05)|(j<.0125)
        long=l>1.8
        cost=np.maximum(1.,np.array([.2/q,.05/j,l/1.8]))
        row=[len(q),shape.sum(),severe.sum(),long.sum(),(l>4).sum(),(long|shape).sum(),
             q.min(),j.min(),l.max(),.5*np.sum(np.log(cost)**2)]
        print(name,label,*row)
        out.append(row)
    return np.array(out)

def run(folder,case,sweeps):
    name=f'joint-{case}.npz'
    file=folder/name
    assert sha256(file.read_bytes()).hexdigest()+'  '+name in (folder/'receipt.list').read_text().splitlines()
    with np.load(file,allow_pickle=False) as base:
        start,joined,axes,h,t,guard,arcs,m,ledger=[base[k] for k in
            ('start','joined','axes','weights','cells','guarded','chords','sensors','ledger')]
    n,r=len(start),len(t)
    group=ledger[:,0].copy()
    assert start.shape==joined.shape==axes.shape==(n,3) and h.shape==(n,)
    assert 0<n<2**31 and 0<r<2**31 and len(arcs)<2**31 and len(arcs)
    assert t.shape==(r,4) and m.shape==(r,4,6) and guard.shape==group.shape==(r,)
    assert group.dtype==np.uint8 and group.max()<4
    assert t.dtype==arcs.dtype==np.int32 and arcs.shape==(len(arcs),2)
    assert t.min()>=0 and t.max()<n and arcs.min()>=0 and arcs.max()<n
    assert all(v.dtype==np.float64 and np.isfinite(v).all() for v in (start,joined,axes,h,guard,m))
    assert np.all(h>=0.) and np.all(guard>0.)
    print('case',case,'rows shape severe size L>4 strict q_min J_min L_max cost')
    before=report('before',joined,t,m,group,guard)
    p=joined.copy()
    moves=np.zeros(sweeps,np.int32)
    now=time.perf_counter()
    assert api.improve(n,r,len(arcs),*refs(start,p,axes,h,t,guard,arcs,m,group),sweeps,moves.ctypes.data)
    print('moves',moves,'seconds',time.perf_counter()-now)
    assert np.array_equal(joined[h==0],p[h==0])
    dx=np.abs(np.sum((p-start)*axes,axis=1))
    u,v=arcs.T
    ref=start[u]-start[v]
    proj=np.sum((p[u]-p[v])*ref,axis=1)/np.sum(ref*ref,axis=1)
    print('chord floor',proj.min(),'normal drift',dx.max())
    assert dx.max()<256*np.finfo(float).eps*np.linalg.norm(p,axis=1).max() and proj.min()>=.5
    after=report('after',p,t,m,group,guard)
    assert np.all(after[:,[1,3,5]]<=before[:,[1,3,5]])
    assert np.all(after[:,6:8]>=np.minimum(before[:,6:8],[.2,.05])*(1-1.e-10))
    assert np.all(after[:,8]<=np.maximum(1.8,before[:,8])*(1+1.e-10))
    assert after[:,-1].sum()<before[:,-1].sum()
    print('strict',int(before[:,5].sum()),int(after[:,5].sum()),'cost',before[:,-1].sum(),after[:,-1].sum())
    np.save(f'improved-{case}.npy',p,allow_pickle=False)

if __name__=='__main__':
    test()
    if len(sys.argv)>1:run(Path(sys.argv[1]),int(sys.argv[2]),int(sys.argv[3]))
