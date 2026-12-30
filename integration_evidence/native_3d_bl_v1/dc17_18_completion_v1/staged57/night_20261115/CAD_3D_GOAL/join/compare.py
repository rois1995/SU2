"""Cross-check every oriented section, including the actual crest endpoints."""
import ctypes as c
from pathlib import Path
import numpy as np
from fan import build_sectors, control, profile

assert __debug__
api=c.CDLL('./front.so')
ptr=c.c_void_p
size=c.c_size_t
api.Run.argtypes=[c.c_uint]*5+[ptr]*11+[size,ptr,size,ptr]
api.Motion.argtypes=[c.c_uint]*5+[ptr]*15+[size,ptr,ptr,ptr]
api.Finish.argtypes=[size,ptr,ptr,ptr,size,ptr,size,ptr]

def ref(a):
    assert a.flags.c_contiguous
    return a.ctypes.data

def oriented(cells):
    p=np.argsort(cells,axis=1)
    odd=sum((p[:,j]>p[:,k]).astype(int) for k in range(1,cells.shape[1]) for j in range(k))%2
    key=np.column_stack((np.sort(cells,axis=1),odd)).astype(np.int64)
    return key[np.lexsort(key.T)]

def inputs(case,path,stage):
    t,ids,x,pos,m,initial,velocity,step,depth,end,rank,n,term=control(case)
    wall=np.loadtxt(path/f'goal_integral{case}'/'columns.csv',skiprows=1,delimiter=',')
    plan,_,sides,ridges,dirs,_,div=profile(x,m,n,t,end,step,depth,velocity)
    eligible,_,_,_=build_sectors(x,t,n)
    width=int(div.max()+1)
    case_data=np.load(stage/f'section-{case}.npz')
    labels=case_data['column']
    levels=case_data['level']
    offset=case_data['slot']
    row=(labels*depth.shape[1]+levels)*width+offset
    assert len(np.unique(row))==len(row)
    cells=case_data['cell'][case_data['ledger'][:,0]==1]
    expected=row[cells].astype(np.uint64)
    # The skin faces which belong to the strip have two parent columns.
    skin=case_data['skin']
    at_end=cells[skin[cells].sum(axis=1)>=3]
    assert (skin[at_end].sum(axis=1)==3).all()
    faces=np.array([[1,2,3],[0,3,2],[0,1,3],[0,2,1]])
    boundary=at_end[np.arange(len(at_end))[:,None],faces[(~skin[at_end]).argmax(axis=1)]]
    layers=depth.shape[1]-1
    args=[np.ascontiguousarray(a,dtype=d) for a,d in (
        (x,'d'),(t,'u4'),(ridges,'u4'),(eligible,'u1'),(m.reshape(len(x),9)[:,[0,1,2,4,5,8]],'d'),
        (wall[:,[10,21,12]],'d'),(end,'u4'),(rank,'u4'),(div,'u4'),(dirs,'d'),(sides,'u1'))]
    trial=np.empty(expected.shape,np.uint64)
    top=np.empty(boundary.shape,np.uint64)
    assert api.Run(len(x),len(t),len(ridges),layers,width,*map(ref,args),len(cells),ref(trial),len(top),ref(top))==0
    assert np.array_equal(oriented(trial),oriented(expected))
    assert np.array_equal(oriented(top),oriented(row[boundary]))
    print('ridge',case,len(plan),'connections',len(cells),'oriented faces',len(top),'all exact',flush=True)
    # Independent factorization of the same constrained equations as the CG extension.
    fixed=np.zeros(len(x),np.uint8)
    ab=np.stack((t,np.roll(t,-1,axis=1)),axis=2).reshape(-1,2)
    lo,hi=np.sort(ab,axis=1).T
    seq=np.lexsort((hi,lo))
    keys=lo[seq]*len(x)+hi[seq]
    start=np.flatnonzero(np.r_[True,keys[1:]!=keys[:-1]])
    count=np.diff(np.r_[start,len(keys)])
    a=seq[start[count==2]]
    b=seq[start[count==2]+1]
    fixed[ab[seq[start[count==1]]]]=1
    fixed[ab[a[(n[a//3]*n[b//3]).sum(axis=1)<.5]]]=1
    idx=np.argsort(levels,kind='stable')
    p0=x+initial*step[:,1,None]
    extra=[np.ascontiguousarray(field,dtype=dt) for field,dt in (
        (fixed,'u1'),(velocity,'d'),(depth[:,-1],'d'),(p0,'d'))]
    xyz=np.empty((len(row),3))
    moved=np.empty(len(row),np.uint8)
    which=row[idx].astype(np.uint64)
    assert api.Motion(len(x),len(t),len(ridges),layers,width,*map(ref,args+extra),len(which),
                     ref(which),ref(xyz),ref(moved))==0
    assert np.array_equal(moved,case_data['free'][idx])
    error=np.linalg.norm(case_data['xyz'][idx]-xyz,axis=1)
    first=levels[idx]==1
    assert not error[first].any()
    print('motion',case,len(row),'max position difference',error.max(),'relative to depth',
          (error/depth[labels[idx],levels[idx]]).max(),flush=True)
    assert (error<=1.e-7*depth[labels[idx],levels[idx]]+128*np.finfo(float).eps*np.max(abs(x))).all()

def closure(base,src,hub,rank,links,coarse):
    args=[np.ascontiguousarray(a,dtype=np.uint64) for a in (base,hub[src[base]],rank[src[base]])]
    trial=np.empty(links.shape,np.uint64)
    top=np.empty(coarse.shape,np.uint64)
    assert api.Finish(len(base),*map(ref,args),len(links),ref(trial),len(coarse),ref(top))==0
    assert np.array_equal(oriented(trial),oriented(links))
    assert np.array_equal(oriented(top),oriented(coarse))
    print('join',len(links),len(coarse),'all exact',flush=True)
