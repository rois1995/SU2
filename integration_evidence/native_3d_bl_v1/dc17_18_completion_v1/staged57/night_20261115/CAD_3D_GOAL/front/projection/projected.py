"""Re-use the complete coned stars and test simultaneous signed clearances."""
import ctypes as ct
from hashlib import sha256
import os
import sys
import time
from pathlib import Path
import numpy as np
assert __debug__
api=ct.CDLL('./project.so')
api.project.argtypes=[ct.c_int]*2+[ct.c_void_p]*6
api.ratios.argtypes=[ct.c_int]+[ct.c_void_p]*3
api.ratios.restype=None

def refs(*items):
    for a in items:
        assert a.flags.c_contiguous
        yield a.ctypes.data

def ratio(p,t):
    assert p.dtype==np.float64 and p.shape==(len(p),3) and np.isfinite(p).all()
    ids=np.ascontiguousarray(t,np.int32)
    assert ids.shape==(len(t),4) and ids.max()<len(p) and ids.min()>=0 and np.array_equal(ids,t)
    out=np.empty(len(ids))
    coords=np.ascontiguousarray(p)
    api.ratios(len(ids),*refs(coords,ids,out))
    assert np.isfinite(out).all()
    return out

def apply(x,cells,axes,weights,minimum):
    t=np.ascontiguousarray(cells,np.int32)
    assert x.shape==axes.shape==(len(x),3) and weights.shape==(len(x),)
    assert t.shape==(len(t),4) and t.min()>=0 and t.max()<len(x) and np.array_equal(cells,t)
    assert minimum.shape==(len(t),) and minimum.min()>=0 and weights.min()>=0
    values=[np.array(a,dtype='d',order='C',copy=True) for a in (x,axes,weights,minimum)]
    assert all(np.isfinite(v).all() for v in values)
    trial=values[0]
    assert len(trial)<2**30 and len(t)<2**30
    clear=np.empty(len(t))
    start=time.monotonic()
    ok=api.project(len(x),len(t),*refs(trial,t,*values[1:],clear))
    assert ok>=0 and np.isfinite(clear).all() and np.isfinite(trial).all()
    bad=np.flatnonzero(clear<=0)
    print('system',t.shape,x.shape,'variables',np.count_nonzero(weights),'failure count',len(bad),
          'most negative',clear.min(),'status',ok,'seconds',time.monotonic()-start)
    assert not ok or not len(bad)
    if len(bad) and len(x)>5:
        # Store only the neighborhoods still involved for follow-up topology checks.
        core=np.zeros(len(x),bool)
        core[t[bad]]=True
        patch=core[t].any(axis=1)
        ids,idx=np.unique(t[patch],return_inverse=True)
        np.savez(f'conflict-{len(x)}.npz',indices=ids,cells=idx.reshape(-1,4),rows=np.flatnonzero(patch),
                 start=x[ids],final=trial[ids],axes=axes[ids],weights=weights[ids],
                 minimum=minimum[patch],residual=clear[patch])
        print('conflict',len(ids),'vertices',patch.sum(),'cells')
    return trial,bool(ok)

def check():
    x=np.array([[0,0,0],[1,0,0],[0,1,0],[.2,.3,-.1],[.2,.3,.2]])
    ids=np.array([[0,1,2,3],[0,1,4,3]],np.int32)
    axis=np.zeros_like(x)
    axis[3,0]=1.
    scale=np.array([0.,0.,0.,1.,0.])
    # At z=0.1 both signed determinants must be positive.
    ids[1]=[0,1,3,4]
    threshold=np.array([.004,.004])
    p,ok=apply(x,ids,axis,scale,threshold)
    assert ok and np.array_equal(p[:,0],x[:,0]) and np.array_equal(p[scale==0],x[scale==0])
    assert np.all(ratio(p,ids)>=threshold)
    repeat,again=apply(p,ids,axis,scale,threshold)
    assert again and np.array_equal(repeat,p)
    axis[3]=[0,0,1]
    frozen,ok=apply(x,ids,axis,scale,threshold)
    assert not ok and frozen[3,2]==x[3,2]
    print('feasible, unchanged and constrained cases verified')

def run(root):
    trial=root/'goal_capvol2'
    sys.path.insert(0,str(trial/'join'))
    s=(trial/'join/link.py').read_bytes()
    assert sha256(s).hexdigest()=='5392f9ed3c3736e22360861ec41a709033235584cad7d9e376b3dc5e9db73681'
    s=s.decode().split("if __name__=='__main__':")[0]
    def change(a,b):
        nonlocal s
        assert s.count(a)==1,a
        s=s.replace(a,b)
    change("f'../offset/section-","f'../goal_capvol2/offset/section-")
    change('    import compare\n    compare.closure(fine,orig,hub,order,link,top)','')
    change('    neg=proposal[values<=0]', '''    minimum=np.r_[np.zeros(len(bl)),np.full(len(link),.004),
                  np.minimum(.004,.5*ratio(p['xyz'],outer))]
    bad=(values<=0)|(ratio(positions,proposal)<minimum)
    neg=proposal[bad]
    print('bounds before',*[bad[i:j].sum() for i,j in zip(offsets,offsets[1:])])''')
    change('    active&=free\n','')
    change('    if support.any():','    solved=True\n    if support.any():')
    change('        positions[ids1]=repair(local,positions[ids1],axes[ids1],step[ids1],move[ids1])',
           '''        positions[ids1],solved=apply(positions[ids1],local,axes[ids1],step[ids1]*move[ids1],minimum[support])''')
    change('    return sum(sizes)==0','''    low=(ratio(positions,proposal)<minimum)|(residual<=0)
    print('bounds after',*[low[i:j].sum() for i,j in zip(offsets,offsets[1:])])
    print('failure spread by cause and station')
    for name,i,j in zip(('layer','link','exterior'),offsets,offsets[1:]):
        if not low[i:j].any():continue
        pos=proposal[i:j][low[i:j]]
        print(name,len(pos),'contacts with fixed points',np.bincount((~free[pos]).sum(axis=1)))
        if i==0:print(np.unique(data['ledger'][low[:j]],axis=0,return_counts=True))
    return solved and not low.any() and sum(sizes)==0''')
    environment={'apply':apply,'ratio':ratio}
    # Legacy mesh.py reads its two checked sources relative to the import directory.
    here=Path.cwd()
    try:
        os.chdir(trial/'join')
        exec(compile(s,'link.py','exec'),environment)
    finally:
        os.chdir(here)
    environment['test']()
    outcome=[environment['connect'](root,case) for case in (1,2)]
    print('clearances',outcome)
    if not all(outcome):raise SystemExit(2)

if __name__=='__main__':
    check()
    if sys.argv[1:]!=['--check']:run(Path(sys.argv[1]).resolve())
