"""Compare both complete end stars along the common line of prescribed offsets."""
import csv
from collections import Counter
from itertools import combinations
from pathlib import Path
import sys
import numpy as np

assert __debug__
sys.path.insert(0,str(Path(sys.argv[1])/'front/compress'))
from audit import cell, examine, score, signed

def domain(p,u,ends):
    # Each endpoint may move by at most half the original wall edge.
    shift=p-ends
    z=shift@u
    radius=np.sqrt(np.maximum(0.,.25-np.sum(shift**2,axis=1)+z*z))
    return (-z-radius).max(),(-z+radius).min()

def polynomials(cells,moving,p,u):
    x=cells['p'].copy()
    x[moving]=p
    v=np.zeros_like(x)
    v[moving]=u
    # Only one corner moves, so every signed determinant is affine.
    def determinant(w):return np.linalg.det(w[:,1:]-w[:,:1])
    metric=cells['metric'][:,:,[0,1,2,1,3,4,2,4,5]].reshape(len(x),4,3,3)
    mean=metric.mean(axis=1)
    scale=np.sqrt(np.linalg.det(mean))
    assert np.isfinite(scale).all() and (scale>0).all()
    base=determinant(x)
    slope=determinant(x+v)-base
    i,j=np.array(list(combinations(range(4),2))).T
    dx=x[:,i]-x[:,j]
    dv=v[:,i]-v[:,j]
    def edges(M):
        def form(a,b):return np.einsum('nli,nlij,nlj->nl',a,M,b)
        return form(dv,dv),form(dx,dv),form(dx,dx)
    return (base*scale,slope*scale),edges(mean[:,None]),edges(metric[:,i]),edges(metric[:,j])

def possible(polys,lo,hi):
    # Optimistic per-cell bounds for each interval, with the original incident
    # tensors. Determinants attain a maximum at an end and squared lengths are
    # convex quadratics. This is a floating point screen, not an exact proof.
    (d,m),mean,left,right=polys
    maximum=d+np.maximum(lo[:,None]*m,hi[:,None]*m)
    def minimum(abc):
        a,b,c=abc
        t=np.divide(-b,a,out=np.zeros_like(b),where=a>0)
        x=np.clip(t,lo[:,None,None],hi[:,None,None])
        return np.maximum(0.,c+x*(2*b+x*a))
    dist=minimum(mean)
    prod=np.ones((*maximum.shape,4))
    for k,(i,j) in enumerate(combinations(range(4),2)):
        prod[:,:,i]*=dist[:,:,k]
        prod[:,:,j]*=dist[:,:,k]
    q=12*np.cbrt(maximum/2.)**2/dist.sum(axis=-1)
    den=np.sqrt(prod.max(axis=-1))
    J=np.divide(np.sqrt(2.)*maximum,den,out=np.full_like(den,np.inf),where=den>0)
    a,b=np.sqrt(minimum(left)),np.sqrt(minimum(right))
    # Match the independent score's evaluation order even on frozen edges.
    top=np.maximum(a,b)
    r=np.divide(np.minimum(a,b),top,out=np.zeros_like(top),where=top>0)
    L=top*(2./3.)*(1+r+r*r)/(1+r)
    return maximum.min(axis=1),q.min(axis=1),J.min(axis=1),L.max(axis=(1,2))

def search(old,a,b,p,axes,side,n=128):
    # Parameter t is measured in wall-edge lengths.
    u=np.cross(*axes)
    u/=np.linalg.norm(u)
    ends=np.stack([old['p'][old['v']==v][0] for v in [a,b]])
    lo,hi=domain(np.zeros(3),u,(ends-p)/side)
    assert lo<0<hi
    u*=side
    samples=np.linspace(lo,hi,n+1)
    mask=np.isin(old['v'],[a,b])
    keep=mask.sum(axis=1)==1
    assert (mask.sum(axis=1)>0).all()
    labels=['sign','q','J','length']
    active=np.ones(n,bool)
    counts={}
    for layer,name in [(True,'layer'),(False,'outer')]:
        before=(old['level']>0)==layer
        subset=keep&before
        control=score(old[before])
        polys=polynomials(old[subset],mask[subset],p,u)
        D,Q,J,L=possible(polys,samples[:-1],samples[1:])
        valid=D>0
        target=-control[5]
        counts[name+'_q_floor']=target
        counts[name+'_q_upper']=Q[valid].max() if valid.any() else ''
        # Round out the preliminary screen. The final direct test is unchanged.
        slack=64*np.finfo(float).eps
        for key,bound in zip(labels,(valid,Q>=target*(1-slack),J>=-control[6]*(1-slack),L<=control[7]*(1+slack))):
            active&=bound
            counts[name+'_'+key]=int(active.sum())
    points=(samples[:-1]+samples[1:])*.5
    status='no_interval' if not active.any() else 'no_sample'
    for i in np.argsort(abs(points)):
        if not active[i]:continue
        point=p+points[i]*u
        if examine(old,a,b,point)=='candidate':
            assert np.max(np.abs(np.sum((point-ends)*axes,axis=1)))<=256*np.finfo(float).eps*(np.linalg.norm(ends)+side)
            return dict(counts,status='candidate',t=points[i],x=point[0],y=point[1],z=point[2])
    return dict(counts,status=status,t='',x='',y='',z='')

def run(folder):
    folders=[signed(folder,f'ends-{rank}.bin','raw.sha256') for rank in range(6)]
    data=np.concatenate([np.fromfile(p,dtype=cell) for p in folders])
    with signed(folder,'columns.csv','verified.sha256').open() as stream:
        cols={int(r['wall']):[float(r[x]) for x in ('dx','dy','dz')] for r in csv.DictReader(stream)}
    out=[]
    with signed(folder,'pairs.csv','verified.sha256').open() as stream:
        for record in csv.DictReader(stream):
            a,b=int(record['a']),int(record['b'])
            old=data[np.isin(data['v'],[a,b]).any(axis=1)]
            p=np.array([float(record[c]) for c in 'xyz'])
            initial=examine(old,a,b,p)
            if initial in ('link','physical','open'):continue
            axes=np.array([cols[int(record['wall_'+c])] for c in 'ab'])
            ends=[old['p'][old['v']==v][0] for v in [a,b]]
            side=np.linalg.norm(ends[1]-ends[0])/float(record['ratio'])
            result=search(old,a,b,p,axes,side)
            if initial=='candidate':
                assert result['outer_length']>0,(a,b,result)
                result.update(status='candidate',t=0.,x=p[0],y=p[1],z=p[2])
            out.append(dict(a=a,b=b,k=record['k'],ratio=record['ratio'],midpoint=initial,**result))
    if out:
        with (folder/'line.csv').open('w',newline='') as stream:
            dst=csv.DictWriter(stream,fieldnames=out[0].keys(),lineterminator='\n')
            dst.writeheader()
            dst.writerows(out)
    print(folder.name,len(out),'topologically eligible',Counter(r['status'] for r in out))

def test():
    # At zero interval width all three limits recover the independent cell score.
    r=np.zeros(1,dtype=cell)
    r['p'][0,1:]=np.eye(3)
    r['metric'][:,:,[0,3,5]]=[.25,4.,1.]
    r['metric'][0,0,1]=.1
    x=np.array([.03,.02,.1])
    u=np.array([.1,.2,-.03])
    polys=polynomials(r,np.array([[True,False,False,False]]),x,u)
    t=np.linspace(-1.,1.,9)
    D,Q,J,L=possible(polys,t,t)
    assert (D>0).all()
    from volume import measures
    old=np.repeat(r,len(t))
    old['p'][:,0]=x+t[:,None]*u
    direct=measures(old['p'],old['metric'])
    assert np.allclose(direct,np.column_stack([Q,np.minimum(1,J),L]))
    _,a,b,c=possible(polys,t[:-1],t[1:])
    assert ((Q[:-1]<=a+1.e-12)&(J[1:]<=b+1.e-12)&(L[:-1]>=c-1.e-12)).all()
    ends=np.array([[-.03,0.,0.],[.03,0.,0.]])
    lo,hi=domain(np.zeros(3),np.array([1.,0.,0.]),ends)
    assert lo==-.47 and hi==.47
if __name__=='__main__':
    test()
    for d in sys.argv[2:]:run(Path(d))
