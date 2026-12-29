"""Find admissible three-column tetrahedralizations of each failed stack on a sealed M6 front."""
import hashlib
from pathlib import Path
import sys
import numpy as np

assert __debug__
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/"HLPW5_CAD8"))
source=(here/"columns.py").read_bytes()
assert hashlib.sha256(source).hexdigest()=="a348831e6bfea1f1d46665edf2cfb4ef0ce8a23efff514a8c54f0486d9516adf"
exec(source.decode().split("def run(")[0])


def inputs():
    path=root/"first"
    c=np.genfromtxt(path/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
    tri=np.loadtxt(path/"triangles.csv",dtype=int,delimiter=",")
    q=np.loadtxt(root/"quality-built.csv",delimiter=",",skiprows=1,dtype=int)
    nw,base,_=sidecar(path/"prebl.bin")
    _,nodes,cells=sidecar(path/"front-protected.bin")
    assert len(tri)==nw and np.array_equal(q[:,:3],c["wall"][tri])
    assert np.array_equal(np.loadtxt(path/"front-wall.txt",dtype="u8"),c["front"][tri])
    v=np.searchsorted(base["id"],c["wall"])
    assert np.array_equal(base["id"][v],c["wall"])
    end=c["layers"]
    assert end.min()>0 and end.max()<=48
    added=len(nodes)-len(c)-end.sum()
    assert added>=0 and 3*added+end[tri].sum()==len(cells)
    levels=np.zeros((len(c),1+end.max()),int)
    levels[:,0]=np.searchsorted(nodes["id"],c["wall"])
    assert np.array_equal(nodes["id"][levels[:,0]],c["wall"])
    offset=len(c)
    for k in range(1,levels.shape[1]):
        active=np.flatnonzero(k<=end)
        levels[active,k]=np.arange(offset,offset+len(active))
        offset+=len(active)+(added if k==1 else 0)
    top=levels[np.arange(len(c)),end]
    assert offset==len(nodes) and np.array_equal(nodes["id"][top],c["front"])
    assert np.array_equal(base["xyz"][v],nodes["xyz"][levels[:,0]])
    m=metric(base["metric"][v])
    return c,tri,q[:,-1],nodes["xyz"][levels],m,metric(nodes["metric"][top])-m


c,tri,bad,pos,m,term=inputs()
inv=np.linalg.inv(m)
h,g,T,end=[c[i] for i in ("h0","growth","target_T","layers")]
x=pos[:,0]
d=np.column_stack([c["d"+i] for i in "xyz"])
r1=d*c["miter"][:,None]
ray=d*np.minimum(c["miter"],2.85)[:,None]
ratio=np.einsum("ni,nji->nj",normal(x[tri]),(r1*np.minimum(h,T)[:,None])[tri])/h[tri].mean(axis=1)[:,None]
rank=first_order(tri,c["wall"],ratio)
stamp=np.zeros((len(c),1+end.max()))
height=np.zeros_like(h)
step=h.copy()
for k in range(1,stamp.shape[1]):
    inc=np.minimum(step,T-height)
    if k>1: stamp[:,k]=height+.5*inc
    height+=inc*(end>=k)
    step*=g


def advance(t,a,i):
    ix=np.arange(len(t))
    k=a[ix,i]+1
    v=t[ix,i]
    assert (k<=end[v]).all() and (a<=end[t]).all()
    points=np.concatenate([pos[t,a],pos[v,k,None]],axis=1)
    final=np.column_stack((a==end[t],k==end[v]))
    dh=h[t]*g[t]**(k[:,None]-1)
    mid=(dh-h[t])/(g[t]-1)+.5*dh
    off=r1[t]*np.minimum(h[t],mid)[:,:,None]+ray[t]*np.maximum(0,mid-h[t])[:,:,None]
    n=normal(x[t]+off)
    test=tetra(t,points,m,dh,n,inv,final,term,i,(a==0).all(axis=1),h)
    # Pair crossings against the actual simultaneous-row order. Each inversion is seen twice.
    w=stamp[v,k,None]
    z=stamp[t,k[:,None]]
    earlier=(z<w)|((w==z)&(rank[t]<rank[v,None]))
    old=np.minimum(end[t],k[:,None]-1+earlier)
    return test,np.abs(a-old).sum(axis=1)


def solve(faces):
    # The future depends on the three indices alone. Retain the cheapest prefix reaching each state.
    f=faces.copy()
    a=np.zeros((len(f),3),int)
    order=np.full((len(f),3*int(end.max())),-1,np.int8)
    cost=np.zeros(len(f),int)
    spans=end[tri[faces]].sum(axis=1)
    paths={}
    depth=np.zeros(len(tri),int)
    stop=np.zeros((len(tri),6),int)
    trials=0
    for level in range(int(spans.max())):
        origin,i=np.nonzero(a<end[tri[f]])
        if not len(i): break
        t=tri[f[origin]]
        check,change=advance(t,a[origin],i)
        trials+=len(i)
        valid=(check[:,[0,1,5]]==0).all(axis=1)
        # Last frontier without an admissible successor, before discarding the failed advances.
        active=f[origin]
        reached=np.zeros(len(tri),bool)
        reached[active[valid]]=True
        dead=~reached[active]
        if dead.any():
            rejected=check[dead][:,[0,2,3,5]]>0
            finish=(a[origin[dead]]==end[t[dead]]).any(axis=1)
            np.add.at(stop,active[dead],np.column_stack([np.ones(len(finish),int),rejected,finish]))
        ix=origin[valid]
        if not len(ix): break
        b=a[ix]
        b[np.arange(len(b)),i[valid]]+=1
        price=cost[ix]+change[valid]
        code=f[ix]
        for j in range(3): code=code*49+b[:,j]
        perm=np.lexsort((price,code))
        keep=perm[np.r_[True,np.diff(code[perm])!=0]]
        order=order[ix[keep]]
        order[:,level]=i[valid][keep]
        f,a,cost=f[ix[keep]],b[keep],price[keep]
        depth[f]=level+1
        done=(a==end[tri[f]]).all(axis=1)
        for j in np.flatnonzero(done):
            assert f[j] not in paths and cost[j]%2==0
            assert np.array_equal(np.bincount(order[j,:level+1],minlength=3),end[tri[f[j]]])
            paths[f[j]]=(cost[j]//2,order[j,:level+1].copy())
        f,a,cost,order=f[~done],a[~done],cost[~done],order[~done]
    assert np.array_equal(faces[depth[faces]==spans],np.sort(list(paths)))
    assert np.array_equal(stop[faces,0]>0,depth[faces]<spans)
    return paths,depth,trials,stop


def sides(fi,order):
    t=tri[fi]
    if order is None:
        column=np.repeat(t,end[t])
        k=np.concatenate([np.arange(1,1+e) for e in end[t]])
        column=column[np.lexsort((rank[column],stamp[column,k],k))]
    else:
        column=t[order]
    for v,w in zip(t,np.roll(t,1)):
        yield (min(v,w),max(v,w)),(column[(column==v)|(column==w)]==min(v,w)).tobytes()


failed=np.flatnonzero(bad)
controls=np.flatnonzero(~bad.astype(bool))
assert len(controls)
controls=controls[::max(1,len(controls)//100)]
patch,depth,trials,stop=solve(np.sort(np.r_[failed,controls]))
assert all(patch[f][0]==0 and dict(sides(f,None))==dict(sides(f,patch[f][1])) for f in controls)
assert all(f not in patch or patch[f][0]>0 for f in failed)
# Do not credit a changed triangulation where the two sides disagree.
edge={}
changed={f for f in failed if f in patch}
for f in range(len(tri)):
    for key,seq in sides(f,patch[f][1] if f in changed else None):
        edge.setdefault(key,[]).append((f,seq))
conflict=[]
for key,rows in edge.items():
    assert 1<=len(rows)<=2
    if len(rows)==2 and rows[0][1]!=rows[1][1]:
        assert any(f in changed for f,_ in rows)
        conflict.append(key)
blocked=np.array([i for i in failed if i not in patch],dtype=int)
print("wall",len(tri),"cells outside gates",bad.sum(),"failed stacks",len(failed),
      "controls",len(controls),"tested advances",trials)
print("no independent path",len(blocked),"original misses on those stacks",bad[blocked].sum(),
      "furthest reachable after 0-2 advances",np.sum(depth[blocked]<3),
      "independent repairs",len(changed),"conflicting sides",len(conflict))
print("first blocked face",blocked[:1],"depth",depth[blocked[:1]],"wall ids",c["wall"][tri[blocked[:1]]])
wall=np.genfromtxt(root/"wall-built.csv",delimiter=",",names=True)
assert np.array_equal(np.column_stack([wall[key] for key in "abc"]),c["wall"][tri])
for name,select in [("first",depth<3),("before termination",(depth>=3)&(stop[:,5]==0)),
                    ("with a terminated column",(depth>=3)&(stop[:,5]>0))]:
    rows=blocked[select[blocked]]
    if not len(rows): continue
    print(name,len(rows),"near crease",int(wall["near"][rows].sum()),
          "min length p10 p50 p90",np.percentile(wall["Lmin"][rows],[10,50,90]).tolist(),
          "interface long",int((wall["Linterface"][rows]>1.8).sum()),
          "all candidates blocked on invalid/shape/length/H9",np.sum(stop[rows,1:5]==stop[rows,:1],axis=0).tolist())
with open("paths.csv","w") as out:
    print("face,a,b,c,failures,steps,depth,candidates,invalid,shape,long,H9_low,terminated,inversions,independent_path",file=out)
    for f in failed:
        swaps,path=patch.get(f,(-1,()))
        print(f,*c["wall"][tri[f]],bad[f],end[tri[f]].sum(),depth[f],*stop[f],swaps,"".join(map(str,path)),sep=",",file=out)
