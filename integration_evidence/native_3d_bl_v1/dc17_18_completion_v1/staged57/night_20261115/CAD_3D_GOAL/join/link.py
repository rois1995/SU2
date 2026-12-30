"""Cone successive stars of a triangulated front to the existing outer vertices."""
from pathlib import Path
import numpy as np
from stars import sidecar
from solve import determinant, repair, boundary, dot
from volume import measures

assert __debug__
faces=np.array([[1,2,3],[0,3,2],[0,1,3],[0,2,1]])

def sorted_faces(f):
    first=f.argmin(axis=1)
    canon=f[np.arange(len(f))[:,None],(first[:,None]+np.arange(3))%3]
    return canon[np.lexsort(canon.T)]

def check_boundary(base,link,top):
    # Outward faces of the connecting volume must cancel with both neighbours.
    f=np.vstack((base,link[:,faces].reshape(-1,3),top[:,[0,2,1]]))
    assert np.array_equal(sorted_faces(f),sorted_faces(f[:,[0,2,1]]))
    _,count=np.unique(np.sort(f,axis=1),axis=0,return_counts=True)
    assert np.all(count==2)

def connection(base,src,hub,rank,divide):
    mapping=src[base]
    pending=divide[mapping].copy()
    f=base.copy()
    result=[]
    while len(f) and pending.any():
        order=np.where(pending,rank[mapping],len(rank))
        first=order.argmin(axis=1)
        selected=mapping[np.arange(len(f)),first]
        active=pending.any(axis=1)
        result.append(np.column_stack((f[active],hub[selected[active]])))
        advance=(mapping==selected[:,None])&pending
        f[advance]=hub[mapping[advance]]
        pending[advance]=False
        keep=(np.diff(np.sort(f,axis=1),axis=1)>0).all(axis=1)
        f,mapping,pending=f[keep],mapping[keep],pending[keep]
    return np.vstack(result),f

def test():
    # An arc in the square between two untouched endpoints, joined to an interior apex.
    base=np.array([[0,1,2],[0,2,3],[0,3,4]])
    src=np.array([0,1,1,2,3])
    hub=np.array([0,5,3,4])
    link,top=connection(base,src,hub,np.arange(4),np.array([0,1,0,0],bool))
    assert np.array_equal(link,[[0,1,2,5],[0,2,3,5]])
    assert np.array_equal(top,[[0,5,3],[0,3,4]])
    p=np.array([[0,0,0],[1,0,0],[1,1,0],[0,1,0],[-1,0,0],[.5,.5,1.]],float)
    assert np.all(determinant(p[link],True)>0)
    # This open patch has free sides. A full disk must close without such sides.
    circle=np.array([[0,1,4],[1,2,4],[2,5,4],[2,3,5],[3,0,5],[0,4,5]])
    src=np.array([0,1,2,3,4,4])
    hub=np.array([0,1,2,3,6])
    link,top=connection(circle,src,hub,np.arange(5),np.array([0,0,0,0,1],bool))
    check_boundary(circle,link,top)
    p=np.array([[0,0,0],[1,0,0],[1,1,0],[0,1,0],[.6,.4,0],[.4,.6,0],[.5,.5,.5]])
    assert np.all(determinant(p[link],True)>0)
    assert len(top)==4 and len(link)==6
    # Inverting one of the proposed tetrahedra must be detected.
    link[0]=link[0,::-1][[1,0,2,3]]
    try: check_boundary(circle,link,top)
    except AssertionError: return
    raise AssertionError('open interface')

def stats(p,m):
    ok=determinant(p,True)>0
    q,j,length=measures(p[ok],m[ok]).T
    shape=(q<.2)|(j<.05)
    high=length>1.8
    return np.array([len(p),(~ok).sum(),(q<.2).sum(),(j<.05).sum(),shape.sum(),high.sum(),(shape|high).sum()]),length.max(initial=0.)

def sample(name,cells,x,tensors,percell=False):
    totals=np.zeros(7,np.int64)
    extreme=0.
    for i in range(0,len(cells),50000):
        group=cells[i:i+50000]
        m=tensors[i:i+len(group)] if percell else tensors[group]
        count,length=stats(x[group],m)
        totals+=count
        extreme=max(extreme,length)
    print(name,totals,'longest',extreme,flush=True)
    return totals

def signed(cells,x):
    return np.concatenate([determinant(x[cells[i:i+50000]],True) for i in range(0,len(cells),50000)])

def load(path,case):
    directory=path/f'goal_integral{case}'
    data=np.load(f'../offset/section-{case}.npz')
    wall=np.loadtxt(directory/'columns.csv',skiprows=1,delimiter=',')
    tri=np.loadtxt(directory/'triangles.csv',dtype=int,delimiter=',')
    _,p,c=sidecar(directory/'outer.bin')
    assert (c['sensor']==1).all() and (np.diff(p['id'].astype(np.int64))>0).all()
    front=wall[:,1].astype(np.uint64)
    ids=np.searchsorted(p['id'],front)
    assert np.array_equal(p['id'][ids],front)
    assert np.array_equal(p['xyz'][ids],wall[:,14:17])
    outer=np.searchsorted(p['id'],c['v']).astype(np.int32)
    assert np.array_equal(p['id'][outer],c['v'])
    skin=data['skin']
    orig=data['column']
    assert np.array_equal(wall[orig,0],data['wall'])
    assert np.array_equal(wall[orig,13]==data['level'],skin)
    split=np.bincount(orig[skin],minlength=len(wall))>1
    assert np.all(split[orig[data['slot']>0]])
    assert np.all(data['free'][skin&split[orig]])
    assert np.all((c['owner']>=0)&(c['owner']<6))
    print('control',case,len(tri),len(ids),len(outer),'split',split.sum(),'sites',np.sum(skin&split[orig]))
    return data,wall,tri,ids,p,c,outer,split

def connect(path,case):
    data,wall,tri,ids,p,c,outer,split=load(path,case)
    bl=data['cell']
    orig=data['column']
    skin=data['skin']
    base=data['xyz']
    arms=np.flatnonzero(skin&~split[orig])
    # Each unchanged endpoint has exactly one identity across the two complexes.
    owners=ids[orig[arms]]
    assert len(np.unique(owners))==len(owners)
    shift=len(base)
    mapped=np.arange(len(p),dtype=np.int32)+shift
    mapped[owners]=arms
    hub=mapped[ids]
    coarse=mapped[outer]
    touching=bl[skin[bl].sum(axis=1)>=3]
    assert (skin[touching].sum(axis=1)==3).all()
    fine=touching[np.arange(len(touching))[:,None],faces[(~skin[touching]).argmax(axis=1)]]
    fine=fine[split[orig[fine]].any(axis=1)]
    order=wall[:,0].argsort().argsort()
    link,top=connection(fine,orig,hub,order,split)
    before=hub[tri[split[tri].any(axis=1)]]
    assert np.array_equal(sorted_faces(top),sorted_faces(before))
    check_boundary(fine,link,top)
    import compare
    compare.closure(fine,orig,hub,order,link,top)
    print('boundary',len(fine),'to',len(top),'bridge tets',len(link))
    # Preserve all physical faces, including slip walls. Only interior points can move in 3D.
    fixed=np.zeros(len(p),bool)
    is_top=np.zeros(len(p),bool)
    is_top[ids]=True
    for j in range(4):
        rows=outer[(c['mask']&(1<<j))!=0][:,faces[j]]
        assert not is_top[rows].all(axis=1).any()
        fixed[rows]=True
    assert not fixed[ids[split]].any()
    assert not fixed[owners[data['free'][arms]]].any()
    internal=~(is_top|fixed)
    internal[ids[split]]=True
    free=np.r_[data['free'],internal]
    axes=np.vstack((data['axis'],np.zeros((len(p),3))))
    positions=np.vstack((base,p['xyz']))
    locked=arms[~free[arms]]
    assert np.max(np.abs(base[locked]-p['xyz'][ids[orig[locked]]]),initial=0)<2.e-10
    positions[locked]=p['xyz'][ids[orig[locked]]]
    m=np.empty((len(positions),6))
    m[shift:]=p['metric']
    m[:shift]=p['metric'][ids[orig]]
    old=np.zeros(len(positions),bool)
    old[:shift]=data['free']
    old[hub[split]]=True
    affected=old[coarse].any(axis=1)
    # Check the joint oriented boundary independently of the link sweep.
    boundary(np.vstack([bl[old[bl].any(axis=1)],link,coarse[affected]]),old,np.zeros_like(old))
    print('owners affected',np.bincount(c['owner'][affected].astype(int),minlength=6))
    controls=sample('existing exterior patch',outer[affected],p['xyz'],p['metric'])
    assert not controls[1]
    proposal=np.vstack([bl,link,coarse]).astype(np.int32)
    offsets=[0,len(bl),len(bl)+len(link),len(proposal)]
    values=signed(proposal,positions)
    count=[int(np.sum(values[i:j]<=0)) for i,j in zip(offsets,offsets[1:])]
    print('original inversions (layer, link, exterior)',count)
    neg=proposal[values<=0]
    step=np.r_[data['step'],np.full(len(p),np.inf)]
    # Use the minimum local edge for scaling the free outer coordinates.
    for i in range(0,len(outer),50000):
        group=outer[i:i+50000]
        for j in range(1,4):
            for k in range(j):
                first,last=group[:,j],group[:,k]
                w=np.linalg.norm(p['xyz'][first]-p['xyz'][last],axis=1)
                np.minimum.at(step,first+shift,w)
                np.minimum.at(step,last+shift,w)
    assert np.isfinite(step).all() and (step>0).all()
    active=np.zeros_like(free)
    active[neg]=True
    active&=free
    neighbors=proposal[active[proposal].any(axis=1)]
    move=np.zeros_like(free)
    move[neighbors]=True
    move&=free
    support=move[proposal].any(axis=1)
    assert np.all(support[values<=0]) or np.any(~free[neg].any(axis=1))
    touched=affected|support[offsets[2]:]
    original=positions.copy()
    if support.any():
        ids1,idx=np.unique(proposal[support].ravel(),return_inverse=True)
        local=idx.reshape(-1,4).astype(np.int32)
        positions[ids1]=repair(local,positions[ids1],axes[ids1],step[ids1],move[ids1])
    change=positions-original
    assert not change[~free].any()
    assert np.max(np.abs(dot(change,axes)))<=512*np.finfo(float).eps*np.max(np.abs(original))
    assert np.array_equal(original[:shift][data['level']==1],positions[:shift][data['level']==1])
    print('max movement',np.linalg.norm(change[:shift],axis=1).max(),np.linalg.norm(change[shift:],axis=1).max())
    residual=signed(proposal,positions)
    sizes=[int(np.sum(residual[i:j]<=0)) for i,j in zip(offsets,offsets[1:])]
    print('remaining inversions (layer, link, exterior)',sizes)
    for name,i,j in zip(('layer','link','exterior'),offsets,offsets[1:]):
        if not (residual[i:j]<=0).any():continue
        row=np.flatnonzero(residual[i:j]<=0)[0]+i
        indices=proposal[row]
        print('negative',name,row-i,indices,residual[row],'free',free[indices],'moves',move[indices])
        print('values',positions[indices])
    # The correction leaves the joined volume invariant because the physical boundary is pinned.
    delta=np.sum(residual-values,dtype=np.longdouble)
    scale=np.sum(np.abs(values[support]),dtype=np.longdouble)
    print('relative volume change on touched stars',delta/scale if scale else delta)
    assert abs(delta)<=1.e-10*scale
    sample('unchanged control over final support',outer[touched],p['xyz'],p['metric'])
    sample('exterior after',coarse[touched],positions,m)
    sample('new transition',link,positions,m)
    for tag,name in enumerate(('sheets','arc')):
        part=data['ledger'][:,0]==tag
        sample(name,bl[part],positions,data['sensor'][part],True)
    return sum(sizes)==0

if __name__=='__main__':
    import sys
    test()
    if sys.argv[1:]!=['--check']:
        import compare
        for case in (1,2):
            compare.inputs(case,Path(sys.argv[1]),Path('../offset'))
        verdict=[connect(Path(sys.argv[1]),case) for case in (1,2)]
        print('joined orientation',verdict)
        if not all(verdict):raise SystemExit(2)
