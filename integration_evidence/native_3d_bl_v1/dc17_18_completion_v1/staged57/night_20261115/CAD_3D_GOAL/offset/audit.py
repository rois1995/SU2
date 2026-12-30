"""Audit osculating sections on the same stars as the previous trials."""
from itertools import combinations
from pathlib import Path
import time
import numpy as np
from offset import generate,extension
from solve import repair,determinant,boundary,test
from fan import stats,dot,size
from volume import measures

assert __debug__
# Only the tested C interface and its controls. Leave the historical pinned trial untouched.
exec(Path("quality.py").read_text().split("def improve(")[0])


def check():
    x=np.array([[1.,0.,0.],[0.,1.,0.],[-1.,0.,0.],[0.,-1.,0.],[0.,0.,0.]])
    t=np.array([[0,1,4],[1,2,4],[2,3,4],[3,0,4]])
    n=np.tile([0.,0.,1.],(4,1))
    u=np.tile(n[0],(5,1))
    drive=u[t].copy()
    drive[t==0]=[1.,0.,0.]
    free,normal,solve=extension(t,x,n,np.full(5,2.),u,[0],drive)
    assert free.tolist()==[4] and np.array_equal(normal,u[free])
    assert np.array_equal(solve(np.zeros(5)),np.zeros((1,3)))
    assert np.allclose(solve(np.ones(5)),[[4./17,0.,0.]])
    assert np.allclose(solve(np.ones(5)*2),[[8./17,0.,0.]])


def length_failure(points,M,vertices,level,terminal):
    best=np.zeros(len(points))
    direct=best.copy()
    codes=np.zeros(len(points),int)
    # Match the six stored tensor coefficients and the evaluation order of volume.measures.
    six=M.reshape(-1,4,9)[:,:,[0,1,2,4,5,8]]
    metric=six[:,:,[0,1,2,1,3,4,2,4,5]].reshape(len(points),4,3,3)
    for i,j in combinations(range(4),2):
        d=points[:,j]-points[:,i]
        a,b=(np.sqrt(np.einsum("ni,nij,nj->n",d,metric[:,k],d)) for k in (i,j))
        hi=np.maximum(a,b)
        r=np.minimum(a,b)/hi
        length=hi*(2./3.)*(1+r+r*r)/(1+r)
        direct=np.maximum(direct,(2./3)*(a+b-a*b/(a+b)))
        # Equal stations on the same column can only be an angular arc.
        same=vertices[:,i]==vertices[:,j]
        diff=abs(level[:,i]-level[:,j])
        cat=np.select([diff>1,(diff==0)&same,diff==0,same],[4,3,2,1],default=0)
        np.copyto(codes,cat,where=length>best)
        best=np.maximum(best,length)
    changed=np.flatnonzero((direct>1.8)!=(best>1.8))
    if len(changed):
        i=changed[0]
        print("equivalent length rounding",len(changed),direct[i],best[i])
    return np.bincount(codes[best>1.8],minlength=5),np.sum((best>1.8)&terminal.any(axis=1))


def run(case):
    ledgers=[]
    for item in generate(case):
        if callable(item):
            field=item
            break
        ledgers.append(item)
    keys,idx=np.unique(np.concatenate([row[2] for row in ledgers]).ravel(),return_inverse=True)
    cells=idx.reshape(-1,4).astype('i4')
    free,n,wall,level,sector,h,skin,m,v=field(keys)
    assert np.all(level[free]>1)
    count=0
    x=np.empty((len(keys),3))
    blocks=[]
    for tag,k,_,p,M in ledgers:
        zone=slice(count,count+len(p))
        count+=len(p)
        x[cells[zone]]=p
        blocks.append((tag,k,zone,M))
    assert count==len(cells)
    for (_,_,zone,_),(_,_,_,p,_) in zip(blocks,ledgers):
        assert np.max(abs(p-x[cells[zone]]))<=32*np.finfo(float).eps*np.max(abs(p))
    del ledgers
    boundary(cells[free[cells].any(axis=1)],free,skin)
    def audit(stage):
        totals=np.zeros((2,7),int)
        with open(f"{case}-{stage}.csv","w") as out:
            print("part,step,total,inverted,q,J,shape,long,union,Lmax,diagonal,riser,section,arc,bridge,terminal",file=out)
            for tag,k,zone,M in blocks:
                u=cells[zone]
                p=x[u]
                where=[None,0.]
                row=stats(p,M,where)
                if row[1] and not totals[tag,1]:
                    bad=u[where[0][0]]
                    print("first inversion",tag,k,"ids",wall[bad],"levels",level[bad],"sector",sector[bad],"free",free[bad])
                loc=determinant(p,True)>0
                g=u[loc]
                counts,top=length_failure(p[loc],M[loc],v[g],level[g],skin[g])
                assert counts.sum()==row[-2],(case,stage,tag,k,counts,row)
                totals[tag]+=row
                print(tag,k,*row,where[1],*counts,top,sep=",",file=out)
        print(stage,"sheet",totals[0],"strip",totals[1],"all",totals.sum(axis=0),flush=True)
        return totals
    # Keep one shared station array and only the six independent entries of each row tensor.
    s=np.empty((len(cells),4,6))
    ledger=np.empty((len(cells),2),np.uint8)
    for tag,k,zone,M in blocks:
        s[zone]=M.reshape(-1,4,9)[:,:,[0,1,2,4,5,8]]
        ledger[zone]=[tag,k]
    np.savez(f"section-{case}.npz",cell=cells,xyz=x,axis=n,step=h,free=free,skin=skin,
             column=v,wall=wall,level=level,slot=sector,ledger=ledger,sensor=s)
    del s,ledger
    start=audit("built")
    ref=x.copy()
    if start[:,1].any():
        neg=np.concatenate([cells[z][determinant(x[cells[z]],True)<=0] for _,_,z,_ in blocks])
        center=np.zeros_like(free)
        center[neg]=True
        center&=free
        move=np.zeros_like(free)
        move[cells[center[cells].any(axis=1)]]=True
        move&=free
        chosen=cells[move[cells].any(axis=1)]
        if len(chosen):
            local,key=np.unique(chosen.ravel(),return_inverse=True)
            active=key.reshape(-1,4).astype('i4')
            x[local]=repair(active,x[local],n[local],h[local],move[local])
        if audit("oriented")[:,1].any():
            return False
    M=np.concatenate([item[3] for item in blocks])
    active=np.zeros(len(cells),bool)
    weights=np.empty(len(cells))
    locked=np.zeros(7,int)
    for tag,k,zone,matrix in blocks:
        g=cells[zone]
        q,j,L=measures(x[g],matrix.reshape(-1,4,9)[:,:,[0,1,2,4,5,8]]).T
        active[zone]=(q<.2)|(j<.05)|(L>1.8)
        weights[zone]=np.sqrt(np.linalg.det(matrix.mean(axis=1)))
        fixed=~free[g].any(axis=1)
        if fixed.any():locked+=stats(x[g[fixed]],matrix[fixed],[None,0.])
    print("locked",locked)
    descend(x,cells,M,weights,n,free,active,int(level.max()))
    assert np.array_equal(x[~free],ref[~free])
    change=x-ref
    assert np.max(abs(dot(change,n)))<=512*np.finfo(float).eps*np.max(abs(ref))
    dist=np.linalg.norm(change,axis=1)
    moved=dist>0.
    if moved.any():
        for label,y in [('physical',dist),('step',dist/h),('metric',size(change,m))]:
            print("movement",label,"p50 p95 p99 max",np.quantile(y[moved],[.5,.95,.99,1.]))
    end=audit("final")
    assert end[:,1].sum()==0 and end[:,-1].sum()<=active.sum()
    return end[:,-1].sum()==0


if __name__=="__main__":
    check()
    test()
    selfcheck()
    results=[]
    for case in [1,2]:
        start=time.monotonic()
        results.append(run(case))
        print("case",case,"seconds",time.monotonic()-start)
    print("complete quality",results)
    if not all(results):raise SystemExit(2)
