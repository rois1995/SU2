"""Constrain the quality step to the tangent spaces of the saved layer stations."""
import ctypes as c
from pathlib import Path
import hashlib
import numpy as np
from mesh import stats, dot
from volume import measures

assert __debug__
api=c.CDLL('./step.so')
arg=c.c_void_p
api.improve.argtypes=[c.c_int,c.c_int,arg,arg,arg,arg,arg,arg,arg,c.c_int]
api.improve.restype=c.c_int
api.derivatives.argtypes=[arg,arg,arg,c.c_int,arg]
api.derivatives.restype=c.c_double
def ref(x):
    assert x.flags.c_contiguous
    return x.ctypes.data

def descend(x,tet,M,w,n,move,active,steps):
    assert x.dtype==n.dtype==M.dtype==w.dtype==np.float64 and tet.dtype==np.int32
    assert move.dtype==active.dtype==bool and len(tet)<2**29
    assert move.shape==(len(x),) and n.shape==x.shape==(len(x),3)
    assert w.shape==active.shape==(len(tet),) and M.shape==(len(tet),4,3,3)
    assert np.isfinite(w).all() and (w>0).all() and np.allclose(M,M.transpose(0,1,3,2))
    assert np.allclose(np.linalg.norm(n[move],axis=1),1)
    assert tet.shape==(len(w),4) and tet.min()>=0 and tet.max()<len(x)
    old=x.copy()
    assert api.improve(len(x), len(tet), *map(ref,[x,tet,M,w,n,move,active]),steps)==0
    assert np.array_equal(old[~move],x[~move])
    change=x-old
    deviation=np.max(np.abs(dot(change,n)))
    assert deviation<256*np.finfo(float).eps*np.max(abs(x)), deviation
    print('normal_deviation',deviation,'moved',np.count_nonzero(np.any(x!=old,axis=1)),flush=True)
    return change

def selfcheck():
    x=np.array([[0.,0.,0.],[1.,0.,0.],[.2,1.3,0.],[1.6,.7,.001]])
    m=np.array([np.diag([i+1,1.,2.]) for i in range(4)])
    n=np.array([3.,4.,0.])/5.
    gradient=np.zeros(3)
    rng=np.random.default_rng(625)
    for j in range(4):
        def score(t):
            return api.derivatives(ref(t),ref(m),ref(n),j,ref(gradient))
        for _ in range(4):
            direction=rng.normal(size=3)
            direction-=np.dot(direction,n)*n
            delta=np.zeros_like(x)
            delta[j]=direction*1e-8
            observed=(score(x+delta)-score(x-delta))/2e-8
            assert score(x)>0.
            assert np.isclose(gradient@direction,observed,rtol=2.e-6,atol=2.e-6),(gradient@direction,observed)
    x[3]=[2.2,.3,.85]
    tet=np.array([[0,1,2,3]],dtype='i4')
    M=np.tile(np.eye(3),(1,4,1,1))
    w=np.ones(1)
    normals=np.array([[0.,0.,1.]]*4)
    active=np.ones(1,bool)
    free=np.array([False,False,False,True])
    assert stats(x[tet],M,[None,0.])[-1]==1
    dx=descend(x,tet,M,w,normals,~active.repeat(4),active,4)
    assert not np.any(dx)
    descend(x,tet,M,w,normals,free,active,4)
    assert x[3,2]==.85 and x[3,0]<2.2 and stats(x[tet],M,[None,0.])[1]==0
    print("controls complete",x[3],stats(x[tet],M,[None,0.]))

def improve(case,x,cells,n,free,level,h,skin,ledgers):
    assert (level[free]>1).all()
    # Check every exposed face incident to a movable point before allowing motion.
    mask=free[cells].any(axis=1)
    boundary(cells[mask],free,skin)
    M=np.concatenate([m for *_,m in ledgers])
    assert M.shape==(len(cells),4,3,3)
    active=np.zeros(len(cells),bool)
    weights=np.empty(len(cells))
    blocked=np.zeros(5,int)
    start=0
    old=[]
    for _,_,keys,p,m in ledgers:
        zone=slice(start,start+len(p))
        u=cells[zone]
        full=x[u]
        old.append(stats(full,m,[None,0.]))
        q,j,L=measures(full,m.reshape(-1,4,9)[:,:,[0,1,2,4,5,8]]).T
        active[zone]=(q<.2)|(j<.05)|(L>1.8)
        weights[zone]=np.sqrt(np.linalg.det(m.mean(axis=1)))
        fixed=~free[u].any(axis=1)
        if fixed.any():blocked+=stats(full[fixed],m[fixed],[None,0.])[2:]
        start+=len(p)
    before=np.stack(old).sum(axis=0)
    assert start==len(cells) and before[1]==0 and active.sum()==before[-1]
    assert before[-1]==(25947 if case==1 else 380523)
    print("before",before,"locked q J shape length any",blocked,flush=True)
    delta=descend(x,cells,M,weights,n,free,active,int(level.max()))
    print("maximum displacement in steps",np.max(np.linalg.norm(delta,axis=1)/h))
    print("before aggregate",before)
    return before

source=Path('solve.py').read_text()
assert hashlib.sha256(source.encode()).hexdigest()=='0b5152bacc91cacf6cdab13593ef24b7837412ba4d7371030b1ff414ad6a1ea2'
before,after=source.split('    post=[]\n')
after=after.replace('trial-{case}.csv','quality-{case}.csv')
after=after.replace('    return np.stack(post)[:,1].sum()==0',
                    '    assert (np.stack(post).sum(axis=0)[1:]<=baseline[1:]).all()\n    return np.stack(post)[:,1].sum()==0')
assert 'baseline[1:]' in after
selfcheck()
exec(before+'    baseline=improve(case,x,cells,normal,first,level,h,skin,ledgers)\n    post=[]\n'+after)
