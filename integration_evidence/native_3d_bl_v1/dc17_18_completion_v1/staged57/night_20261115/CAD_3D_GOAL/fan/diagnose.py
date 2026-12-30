"""One read-only attribution of sheet inversions. No second extrusion."""
import sys
import numpy as np
import fan as z

assert __debug__
for case in (1,2):
    t,ids,x,pos,m,initial,ray,step,depth,end,rank,n,term=z.control(case)
    v,vec,labels,ridge,rays,start,div=z.profile(x,m,n,t,end,step,depth,ray)
    change=(depth[:,-1]>start)
    r=np.loadtxt(f"layer-{case}.csv",delimiter=',',dtype=str,skiprows=1)
    count=np.zeros(4,dtype=int)
    alone=done=normal=flipped=0
    first=True
    broken=set()
    for rec in r[r[:,0]=='opened']:
        k,wanted=int(rec[1]),int(rec[3])
        if wanted==0:continue
        chosen=np.flatnonzero(((depth[t,k]>start[t]).any(axis=1))&(end[t].max(axis=1)>=k))
        f=t[chosen]
        begun=depth[f,k]>start[f]
        h=step[f,1]
        def pose(d):
            return x[f]+initial[f]*h[...,None]+(np.minimum(d,start[f])-h)[...,None]*ray[f]+np.maximum(0,d-start[f])[...,None]*vec[chosen]
        a=pose(depth[f,k-1])
        b=pose(depth[f,k])
        rev=z.dot(z.normal(b),n[chosen])<=0.
        found=0
        for j in z.rings(f,k,rank,depth,end).T:
            active=np.flatnonzero(end[f[np.arange(len(f)),j]]>=k)
            slot=j[active]
            nn=z.normal(a[active])
            E=z.dot(nn,b[active,slot]-a[active,slot])
            fail=active[E<=0]
            if len(fail):
                found+=len(fail)
                count+=np.bincount(begun[fail].sum(axis=1),minlength=4)
                done+=np.count_nonzero((end[f[fail]]<k).any(axis=1))
                flipped+=np.count_nonzero(rev[fail])
                normal+=np.count_nonzero(z.dot(n[chosen[fail]],b[fail,j[fail]]-a[fail,j[fail]])<=0.)
                alone+=np.count_nonzero((change[f[fail]].sum(axis=1)==begun[fail].sum(axis=1)))
                broken.update(chosen[fail])
                if first:
                    i=fail[0]
                    axis=b[i,j[i]]-a[i,j[i]]
                    p=f[i]
                    print("case",case,"k",k,"panel",chosen[i],"wall",ids[p],"moving",ids[p[j[i]]])
                    print("depth",depth[p,k],"split depth",start[p],"ended",end[p],"advance dot wall",z.dot(n[chosen[i]],axis),"current",E[E<=0][0])
                    first=False
            a[active,slot]=b[active,slot]
        assert found==wanted
    print("by open corners",count,"all possible started",alone,"at least one terminated",done,
          "inward on base",normal,"flipped after step",flipped,"distinct panel count",len(broken))
