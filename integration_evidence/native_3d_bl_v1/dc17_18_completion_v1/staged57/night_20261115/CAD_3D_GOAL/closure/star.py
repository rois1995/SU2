"""Simultaneous choices on the joint protected and outer volume at the archived local field."""
from pathlib import Path
import hashlib
from collections import Counter
import itertools
from stars import vol6

assert __debug__
reader=Path("tangent.py").read_bytes()
assert hashlib.sha256(reader).hexdigest()=="a4efd54fb0bbdcf999aed1de38069cf69807b85a48122bb23454294137351967"
exec(reader.decode().split("args=[x,t,field,normals,pinned]")[0])
pairs=list(itertools.combinations(range(4),2))


def key(u,v):
    return np.minimum(u,v).astype(np.int64)*len(x)+np.maximum(u,v)


def propose():
    # Nominate overlong edges and the longest edge in each remaining bad cell.
    q=t[was]
    F=field[was]
    lengths=[]
    for i,j in pairs:
        d=x[q[:,j]]-x[q[:,i]]
        a,b=[np.sqrt(np.einsum("ni,nij,nj->n",d,metric(F[:,k]),d)) for k in (i,j)]
        l=(2/3)*(a*a+a*b+b*b)/(a+b)
        ai=q[:,i]<q[:,j]
        lengths.append(np.column_stack([l,np.where(ai,a,b),np.where(ai,b,a)]))
    length=np.stack(lengths,axis=1)
    selected=length[:,:,0]>1.8
    selected[np.arange(len(q)),length[:,:,0].argmax(axis=1)]=True
    a,b=np.array(pairs)[np.nonzero(selected)[1]].T
    i=np.nonzero(selected)[0]
    keys=key(q[i,a],q[i,b])
    l=length[selected]
    keys,idx=np.unique(keys[np.argsort(-l[:,0],kind="stable")],return_index=True)
    l=l[np.argsort(-l[:,0],kind="stable")[idx]]
    u,v=np.divmod(keys,len(x))
    fixed=(pinned[u]!=0)&(pinned[v]!=0)
    axial=(column[u]>=0)&(column[u]==column[v])
    keep=~(fixed|axial)
    print("nominations, long, pinned, axial, eligible",len(u),sum(l[:,0]>1.8),sum(fixed),sum(axial),sum(keep))
    keys=keys[keep]
    l=l[keep]
    order=np.argsort(-l[:,0],kind="stable")
    rank=np.argsort(order)
    ends=np.column_stack(np.divmod(keys[order],len(x))).astype(np.int32)
    # Each edge exists only once in the decision graph, irrespective of how many sectors use it.
    rows=np.full((len(t),6),len(keys),dtype=np.int32)
    for k,(i,j) in enumerate(pairs):
        q=key(t[:,i],t[:,j])
        a=np.searchsorted(keys,q).clip(max=len(keys)-1)
        found=keys[a]==q
        rows[found,k]=rank[a[found]]
    indices=np.flatnonzero((rows!=len(keys)).any(axis=1)).astype(np.int32)
    rows=np.sort(rows[indices],axis=1)
    rows[rows==len(keys)]=-1
    # Invert the arc length of the most restrictive P1 sensor along each oriented edge.
    maximum,a,b=l[order].T
    n=np.maximum(2,np.ceil(maximum/1.8).astype(int))
    span=np.r_[0,(n-1).cumsum()].astype(np.int32)
    z=np.repeat(np.arange(len(n)),n-1)
    frac=(np.arange(len(z))-span[z]+1)/n[z]
    a,b=a[z],b[z]
    u=np.cbrt((1-frac)*a**3+frac*b**3)
    r=frac*(a*a+a*b+b*b)/(a+b)*(a+u)/(a*a+a*u+u*u)
    assert np.all((0<r)&(r<1)) and np.all(np.diff(r)[np.diff(z)==0]>0)
    np.testing.assert_allclose(r*(a*a+a*u+u*u)/(a+u),frac*(a*a+a*b+b*b)/(a+b))
    i,j=ends[z].T
    middle=(1-r[:,None])*x[i]+r[:,None]*x[j]
    return indices,rows,ends,span,middle,r,maximum


def solve(rows,ne,tables):
    stars=[[] for _ in range(ne)]
    single=np.ones(ne,dtype=bool)
    for k,row in enumerate(rows):
        for j,e in enumerate(row):
            if e<0: break
            stars[e].append(k)
            if not (int(tables[k])&(1<<(1<<j))):
                single[e]=False
    assert min(map(len,stars))>=3
    live=np.ones(ne,dtype=bool)
    # Bit j labels edge j in the triangle-independent global order.
    def mask(row):
        return sum(1<<j for j,e in enumerate(row) if e>=0 and live[e])
    def propagate(queue):
        while queue:
            k=queue.pop()
            row=rows[k]
            m=mask(row)
            choices=int(tables[k])
            if choices&(1<<m):
                continue
            supported=0
            test=m
            while test:
                if choices&(1<<test):
                    supported|=test
                test=(test-1)&m
            for j,e in enumerate(row):
                if (m&~supported)&(1<<j):
                    live[e]=False
                    queue.extend(stars[e])
    propagate(list(range(len(rows))))
    supported=live.copy()
    assert supported[single].all()
    preference=sorted(range(64),key=lambda j:format(j,"06b")[::-1],reverse=True)
    for k,row in enumerate(rows):
        m=mask(row)
        if int(tables[k])&(1<<m): continue
        best=next(b for b in preference if not (b&~m) and (int(tables[k])&(1<<b)))
        queue=[]
        for j,e in enumerate(row):
            if (m&~best)&(1<<j):
                live[e]=False
                queue.extend(stars[e])
        propagate(queue)
    assert all(int(tables[k])&(1<<mask(row)) for k,row in enumerate(rows))
    return single,supported,live


parents,rows,edges,span,middle,r,maximum=propose()
tables=np.zeros(len(rows),dtype=np.uint64)
args=[x,t,field,parents,rows,edges,span,middle,r,tables]
assert all(a.flags.c_contiguous for a in args)
assert all(a.dtype==np.int32 for a in (t,parents,rows,edges,span))
assert lib.templates_for_stars(len(rows),*(ct.c_void_p(a.ctypes.data) for a in args))==0
print("tables",len(tables),"zero only",sum(tables==1),"patterns",sum(2**np.sum(rows>=0,axis=1)))
test=np.array([[0,1],[0,-1],[1,-1]],dtype=int)
single,possible,chosen=solve(np.vstack([test,test]),2,np.array([9,3,3]*2))
assert not single.any() and possible.all() and chosen.all()
single,possible,chosen=solve(np.vstack([test,test]),2,np.array([9,3,1]*2))
assert not possible.any() and not chosen.any()
single,possible,chosen=solve(rows,len(edges),tables)
for name,flag in [("single feasible",single),("supported",possible),("chosen",chosen)]:
    touch=np.any((rows>=0)&flag[rows],axis=1)
    ids=parents[touch]
    print(name,sum(flag),"long",sum(flag&(maximum>1.8)),"both sides",
          sum(flag&np.isin(edges,skin).all(axis=1)),"affected",len(ids),
          "inner, outer misses covered",sum(was[ids]&~outside[ids]),sum(was[ids]&outside[ids]))
np.savez("choices.npz",parents=parents,rows=rows,edges=edges,span=span,r=r,tables=tables,live=chosen)


def boundary(cells):
    count=Counter()
    for a,b,c,d in cells:
        for i,j,k in ((b,c,d),(a,d,c),(a,b,d),(a,c,b)):
            count[min((i,j,k),(j,k,i),(k,i,j))]+=1
    assert max(count.values())==1
    return {(i,j,k) for i,j,k in count if (i,k,j) not in count}


def verify():
    # Rebuild each subdivision in global node indices, independent of the C++ local templates.
    z=np.repeat(np.arange(len(edges)),np.diff(span))
    take=chosen[z]
    v=np.full(len(z),-1,dtype=int)
    v[take]=len(x)+np.arange(take.sum())
    coords=np.concatenate([x,middle[take]])
    assert not np.any((pinned[edges[chosen]]>0).all(axis=1))
    u,w=edges[chosen].T
    assert not np.any((column[u]>=0)&(column[u]==column[w]))
    pick=np.any((rows>=0)&chosen[rows],axis=1)
    removed=parents[pick]
    assert len(removed)>0 and not np.isin(removed,ic[level[t[ic,3]]==1]).any()
    children=[]
    interpolated=[]
    original=[]
    for parent,row in zip(removed,rows[pick]):
        cells=[tuple(t[parent])]
        values=dict(zip(t[parent],field[parent]))
        for e in row:
            if e<0 or not chosen[e]: continue
            a,b=edges[e]
            left=a
            for k in range(span[e],span[e+1]):
                assert v[k]>=len(x)
                values[v[k]]=(1-r[k])*values[a]+r[k]*values[b]
                updated=[]
                for cell in cells:
                    if left not in cell or b not in cell:
                        updated.append(cell)
                    else:
                        for node in (left,b):
                            updated.append(tuple(v[k] if j==node else j for j in cell))
                assert len(updated)>len(cells)
                cells=updated
                left=v[k]
        children.extend(cells)
        interpolated.extend([[values[i] for i in cell] for cell in cells])
        original.extend([parent]*len(cells))
    assert boundary(t[removed])==boundary(children)
    children=np.array(children)
    original=np.array(original)
    assert np.array_equal(np.unique(children[children>=len(x)]),np.arange(len(x),len(coords)))
    assert all(vol6(*coords[tet])>0 for tet in children)
    scores=measures(coords[children],np.array(interpolated))
    assert np.all(scores[:,0]>=.2) and np.all(scores[:,1]>=.05) and np.all(scores[:,2]<=1.8)
    limits=[]
    for rank in range(6):
        lines=(root/("exterior-%d.txt"%rank)).read_text().splitlines()
        initial=sum(int(line.split()[3]) for line in lines if line.startswith("exterior before "))
        final=sum(int(line.split()[3]) for line in lines if line.startswith("exterior after "))
        assert initial>0 and final==sum(mesh["owner"][outside]==rank)
        extra=int(sum(mesh["owner"][original]==rank))-int(sum(mesh["owner"][removed]==rank))
        limits.append(4*initial+1000-final-extra)
    assert min(limits)>=0
    print("extra nodes, parents, positive children, rank headroom",len(coords)-len(x),len(removed),len(children),limits)
    print("child min q, min J, max length",scores[:,0].min(),scores[:,1].min(),scores[:,2].max())
    new_bad=was.copy()
    new_bad[removed]=False
    print("remaining inner outer",sum(new_bad&~outside),sum(new_bad&outside))
    assert new_bad.sum()<was.sum()
    np.savez("joint.npz",parent=removed,source=original,points=coords[len(x):],children=children)


verify()
