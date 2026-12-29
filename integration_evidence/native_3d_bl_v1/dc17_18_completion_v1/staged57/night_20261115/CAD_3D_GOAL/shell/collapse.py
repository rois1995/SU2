"""Contract complete columns and their outer stars in the sealed post-H9 volume."""
from itertools import combinations
from pathlib import Path
import hashlib
from atlas import traces

assert __debug__
reader=Path("tangent.py").read_bytes()
assert hashlib.sha256(reader).hexdigest()=="a4efd54fb0bbdcf999aed1de38069cf69807b85a48122bb23454294137351967"
exec(reader.decode().split("args=[x,t,field,normals,pinned]")[0])
# Reconstruct the global advancing order and the metric at each layer.
T=c["target_T"]
ratio=np.einsum("ni,nji->nj",normal(x[wall[tri]]),(first*np.minimum(h,T)[:,None])[tri])/h[tri].mean(axis=1)[:,None]
rank=first_order(tri,c["wall"],ratio)
grid=np.full((len(c),1+end.max()),-1,dtype=int)
grid[column[ip],level[ip]]=ip
assert np.array_equal(grid[:,0],wall) and np.array_equal(grid[np.arange(len(c)),end],skin)
delta=h.copy()
depth=np.zeros_like(h)
times=[]
for k in range(1,grid.shape[1]):
    inc=np.minimum(delta,T-depth)
    stamp=np.zeros_like(h) if k==1 else depth+.5*inc
    times.append((np.argsort(np.lexsort((rank,stamp,end<k))),delta.copy()))
    depth+=np.maximum(inc,0)*(end>=k)
    delta*=g


def layers(faces,control=False,collect=False):
    """Use one ordering per edge, including the lateral faces next to an edit."""
    first_bad=np.zeros(len(faces),int)
    bad=np.zeros_like(first_bad)
    count=np.zeros_like(bad)
    invalid=np.zeros(len(faces),bool)
    parts=[]
    offset=0
    for k,(time,delta) in enumerate(times,1):
        active=end[faces]>=k
        slots=np.argsort(time[faces],axis=1)
        fi,j=np.nonzero(np.take_along_axis(active,slots,axis=1))
        if not len(fi): continue
        a=faces[fi]
        l=slots[fi,j]
        y=a[np.arange(len(fi)),l]
        bottom=np.minimum(end[a],k-1)+(time[a]<time[y,None])
        assert (bottom<=end[a]).all() and (end[y]>=k).all()
        nodes=np.column_stack((grid[a,bottom],grid[y,k]))
        assert (nodes>=0).all()
        if control:
            ix=ic[offset:offset+len(fi)]
            assert np.array_equal(t[ix],nodes)
            offset+=len(fi)
        if collect: parts.append(nodes.astype(np.int32))
        if k==1:
            direct=j==0
            points=x[nodes[direct]]
            normals=normal(points[:,:3])
            height=np.einsum("ij,ij->i",normals,points[:,3]-points[:,0])/h[a[direct]].mean(axis=1)
            assert np.array_equal(fi[direct],np.arange(len(faces)))
            invalid|=(height<.9)|(height>1.08)
        dh=delta[a]
        mid=(dh-h[a])/(g[a]-1)+.5*dh
        shift=first[a]*np.minimum(h[a],mid)[:,:,None]+ray[a]*np.maximum(0,mid-h[a])[:,:,None]
        n=normal(x[wall[a]]+shift)
        done=np.column_stack((bottom==end[a],k==end[y]))
        obs=tetra(a,x[nodes],m,dh,n,inv,done,term,l,np.zeros(len(nodes),bool),h)
        if control:
            assert np.array_equal(was[ix],obs[:,1]>0)
        invalid[np.unique(fi[obs[:,0]>0])]=True
        failures=np.bincount(fi,weights=obs[:,1],minlength=len(faces)).astype(int)
        if k==1: first_bad=failures
        bad+=failures
        count+=np.bincount(fi,minlength=len(faces))
    assert np.array_equal(count,end[faces].sum(axis=1))
    if control:
        assert offset==len(ic) and not invalid.any()
    return invalid,np.column_stack((first_bad,bad,count)),parts


rejected,old,_=layers(tri,control=True)
assert np.array_equal(old.sum(axis=0),[2846,64588,2048219])
locks,corners=traces(root/"prebl.bin")
frozen=np.isin(c["wall"],list(corners|{v for edge in locks for v in edge}))
frozen[rim]=True
print("checked all stacks",len(tri),"locked",sum(frozen))
outer=t[outside]
surface=[[] for _ in c]
exterior=[[] for _ in c]
to_top=np.full(len(p),-1)
to_top[skin]=np.arange(len(c))
for i,face in enumerate(tri):
    for v in face: surface[v].append(i)
for i,vs in enumerate(to_top[outer]):
    for v in vs:
        if v>=0: exterior[v].append(i)

def link(cells,point):
    pieces=set()
    for row in cells:
        other=[int(v) for v in row if v!=point]
        for j in range(len(other)):
            pieces.update(frozenset(part) for part in combinations(other,j+1))
    return pieces


def match(a,b,sets):
    common=sets[a]&sets[b]
    return common=={piece-{b} for piece in sets[a] if b in piece and len(piece)>1}


def alternatives():
    top_links={u:link(outer[ids],skin[u]) for u,ids in enumerate(exterior)}
    side_links={u:link(tri[ids],u) for u,ids in enumerate(surface)}
    offered=0
    moves=[]
    top_of={skin[u]:L for u,L in top_links.items()}
    for u,ids in enumerate(surface):
        if frozen[u] or pinned[skin[u]]: continue
        for v in sorted(set(tri[ids].ravel())-{u}):
            offered+=1
            if (match(u,v,side_links) and match(skin[u],skin[v],top_of)):
                moves.append((u,v))
    print("directions after link",len(moves),offered)
    return np.array(moves)


def fan(rows,vertices,proposals):
    degree=np.array([len(rows[i]) for i in proposals[:,0]])
    take=np.repeat(np.arange(len(proposals)),degree)
    src=np.fromiter((i for u in proposals[:,0] for i in rows[u]),int,count=len(take))
    gone,keep=vertices[proposals[take]].T
    return take,src,gone,keep


def replace(cells,fan):
    take,src,gone,keep=fan
    emit=~(cells[src]==keep[:,None]).any(axis=1)
    new=cells[src[emit]].copy()
    i,j=np.nonzero(new==gone[emit,None])
    assert np.array_equal(i,np.arange(len(new)))
    new[i,j]=keep[emit]
    return take[emit],src[emit],new


def bulk(proposals):
    stars=fan(exterior,skin,proposals)
    group,parents,fresh=replace(outer,stars)
    points=x[fresh]
    vec=points[:,1:]-points[:,:1]
    ok=np.linalg.det(vec)>64*np.finfo(float).eps*np.linalg.norm(vec,axis=2).prod(axis=1)
    refuse=np.bincount(group[~ok],minlength=len(proposals))>0
    q,j,L=measures(points[ok],p["metric"][fresh[ok]]).T
    bad=(q<.2)|(j<.05)|(L>1.8)
    before=np.bincount(stars[0][was[outside][stars[1]]],minlength=len(proposals))
    after=np.bincount(group[ok][bad],minlength=len(proposals))
    print("outer inverted",sum(refuse),"more outside gates",sum((~refuse)&(after>before)))
    return refuse|(after>before),before-after,fresh,group,stars[:2]


def wall_fans(proposals):
    stars=fan(surface,np.arange(len(c)),proposals)
    group,parents,fresh=replace(tri,stars)
    assert np.all(np.bincount(group)==np.bincount(stars[0])-2)
    a=x[wall[tri[parents]]]
    b=x[wall[fresh]]
    orient=np.einsum("ni,ni->n",normal(a),normal(b))
    reject=np.bincount(group[orient<np.sqrt(.5)],minlength=len(proposals))>0
    # Lower limit on the reverse distance from the removed point to the replacement.
    dist=np.abs(np.einsum("ni,ni->n",normal(b),x[wall[proposals[group,0]]]-b[:,0]))
    limit=np.full(len(proposals),np.inf)
    np.minimum.at(limit,group,dist)
    print("folded",sum(reject),"removed outside all supporting planes",sum((~reject)&(limit>1e-4)))
    reject|=limit>1e-4
    return reject,group,fresh,stars[:2]


moves=alternatives()
reject,_,_,_,_=bulk(moves)
moves=moves[~reject]
reject,_,_,_=wall_fans(moves)
moves=moves[~reject]
reject,out_gain,fresh,blocks,old_blocks=bulk(moves)
assert not reject.any()
reject,group,faces,old_faces=wall_fans(moves)
assert not reject.any()
unique,back=np.unique(faces,axis=0,return_inverse=True)
back=back.ravel()
print("wall alternatives",len(moves),"panels",len(faces),"distinct",len(unique))
scores=[layers(unique[i:i+10000])[:2] for i in range(0,len(unique),10000)]
inadmissible=np.concatenate([a for a,_ in scores])[back]
quality=np.vstack([b for _,b in scores])[back]
reject=np.bincount(group[inadmissible],minlength=len(moves))>0
gain=np.zeros((len(moves),3),int)
np.add.at(gain,old_faces[0],old[old_faces[1]])
np.add.at(gain,group,-quality)
print("H9 or sign",sum(reject),"quality regression",sum((~reject)&(gain.min(axis=1)<0)))
good=np.flatnonzero((~reject)&(gain.min(axis=1)>=0))
# Visit disjoint stars in descending order of relief. Do not lose a single passing layer to improve the other side.
picked=np.zeros(len(moves),bool)
busy=set()
for i in good[np.lexsort((-gain[good,2],-gain[good,0],-gain[good,1]-out_gain[good]))]:
    u,v=moves[i]
    touched=set(tri[surface[u]].ravel())|set(to_top[outer[exterior[u]]].ravel())
    touched.discard(-1)
    if touched.isdisjoint(busy):
        busy.update(touched)
        picked[i]=True
print("admissible directions and independent choices",len(good),sum(picked))
print("optimistic independent total first, stack, cells, external",gain[picked].sum(axis=0),out_gain[picked].sum())
assert picked.any()

def rebuilt(cells,previous,fresh,group):
    keep=np.ones(len(cells),bool)
    ids=previous[1][picked[previous[0]]]
    assert len(np.unique(ids))==len(ids)
    keep[ids]=False
    return np.vstack((cells[keep],fresh[picked[group]]))


def signed_keys(a):
    s=np.sort(a,axis=1).astype(np.int64)
    assert (np.diff(s,axis=1)>0).all()
    same=(np.argmin(a,axis=1)+1)%3==np.argsort(a,axis=1)[:,1]
    key=(s[:,0]*len(x)+s[:,1])*len(x)+s[:,2]+1
    return np.where(same,key,-key)


def boundary(cells):
    key=np.concatenate([signed_keys(cells[:,face]) for face in [[1,2,3],[0,3,2],[0,1,3],[0,2,1]]])
    key=key[np.argsort(abs(key))]
    pair=np.r_[False,abs(key[1:])==abs(key[:-1])]
    assert not (pair[1:]&pair[:-1]).any() and np.array_equal(key[pair],-key[np.flatnonzero(pair)-1])
    return np.sort(key[~pair&~np.roll(pair,-1)])


panels=rebuilt(tri,old_faces,faces,group)
outer_new=rebuilt(outer,old_blocks,fresh,blocks)
assert len(panels)==len(tri)-2*sum(picked)
assert np.all(np.isin(np.unique(panels),np.setdiff1d(np.arange(len(c)),moves[picked,0])))
invalid,scores,cells=layers(panels,collect=True)
assert not invalid.any()
inner_new=np.vstack(cells)
assert np.array_equal(scores.sum(axis=0),old.sum(axis=0)-gain[picked].sum(axis=0))
assert np.array_equal(np.intersect1d(inner_new,outer_new),np.sort(skin[np.unique(panels)]))
after=report("rebuilt outer",measures(x[outer_new],p["metric"][outer_new]),np.arange(len(outer_new)))[-1]
assert after==initial[1]-out_gain[picked].sum()
boundary0=boundary(t)
boundary1=boundary(np.vstack((inner_new,outer_new)))
assert np.isin(-signed_keys(wall[tri]),boundary0).all()
assert np.isin(-signed_keys(wall[panels]),boundary1).all()
assert np.array_equal(np.setdiff1d(boundary0,-signed_keys(wall[tri])),np.setdiff1d(boundary1,-signed_keys(wall[panels])))
print("oriented boundary",len(boundary0),len(boundary1),"first, stack, count",scores.sum(axis=0),"total misses",after+scores[:,1].sum())
v=np.unique(panels)
print("steps saved",end.sum()-end[v].sum(),"full thickness quantiles",np.percentile(depth[v]/T[v],[0,10,50,100]))
np.savetxt("decisions.csv",np.column_stack((c["wall"][moves[picked]],gain[picked],out_gain[picked])),
           delimiter=",",header="from,to,first,stack,removed,external",fmt="%d",comments="")
np.savez("joint.npz",panels=panels,inner=p["id"][inner_new],outer=p["id"][outer_new],scores=scores)
