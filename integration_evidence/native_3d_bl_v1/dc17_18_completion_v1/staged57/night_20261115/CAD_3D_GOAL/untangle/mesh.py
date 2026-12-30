"""One index for every station and angular node in both sheets and the intervening strip."""
import hashlib
from pathlib import Path
import numpy as np
from fan import arc, control, profile, stats, unit, vol6

assert __debug__
source=Path("transport.py").read_text()
assert hashlib.sha256(source.encode()).hexdigest()=="89934a5009ed02283dc2224a6767f07c361ba710e8ebb17511b6b3ee4952f95c"
def expand(a,b):
    global source
    assert source.count(a)==1
    source=source.replace(a,b)
expand("return result,free\n\n","return result,free,u\n\n")
expand("return p,M,u,steps,layer","return p,M,u,steps,layer,part")
expand("yield p,M,a,b,cur[a]","yield p,M,a,b,cur[a],level[a]\n        level[a,b]=k")
exec(source.split("def forced(")[0])

def generate(case):
    t,ids,x,pos,m,initial,original,step,depth,end,rank,n,term=control(case)
    basis=m,np.linalg.inv(m),step,term
    active,data,labels,ridge,rays,cut,_=profile(x,m,n,t,end,step,depth,original)
    angular,axis,first,d,div=profile_sections(active,x,initial,original,rays,cut,depth,basis)
    direction,free,smooth=transport(t,x,n,depth[:,-1],original,active,data)
    opening=depth[:,-1]>cut
    changed=opening.copy()
    changed[free]=True
    velocity=np.where(opening[t,None],data,direction[t])
    anchor=projected(d[t],velocity,axis[t])
    width=div.max()+1
    def index(v,k,b):
        assert np.all((b>=0)&(b<=div[v,k])) and np.all((k>=1)&(k<=end[v]))
        key=(v*depth.shape[1]+k)*width+b
        assert key.max()<2**31
        return key.astype(np.int32)
    for k in range(2,end.max()+1):
        faces=np.flatnonzero(changed[t].any(axis=1)&(end[t].max(axis=1)>=k))
        if not len(faces):continue
        f=t[faces]
        for p,M,i,j,top,level in panels(k,f,rank,end,depth,basis,first,original,velocity[faces],cut,anchor[faces],opening[f]):
            if not len(p):continue
            u=f[i]
            v=np.column_stack((u,u[np.arange(len(i)),j]))
            l=np.column_stack((level,np.full(len(i),k)))
            side=labels[faces[i]]
            b=np.column_stack((side,side[np.arange(len(i)),j]))*div[v,l]
            yield 0,k,index(v,l,b),p,M
        slab=strips(k,np.asarray(ridge),labels,t,rank,depth,end,angular,axis,div,cut,basis,first,d,original)
        if slab is not None:
            p,M,u,steps,level,part=slab
            yield 1,k,index(u,level,part),p,M
    def normal_field(keys):
        v,k=divmod(keys//width,depth.shape[1])
        b=keys%width
        counts=div[v,k]
        unlock=(counts>0)|np.isin(v,free)
        unlock&=k>1
        tangent=np.zeros_like(x)
        tangent[free]=smooth
        z=tangent[v]
        moving=np.flatnonzero(counts)
        z[moving]=arc(angular,v[moving],b[moving]/counts[moving])
        assert np.allclose(np.linalg.norm(z[unlock],axis=1),1)
        return unlock,z,ids[v],k,b,step[v,k],end[v]==k
    yield normal_field
