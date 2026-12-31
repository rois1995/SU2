"""Private simultaneous motion on complete, already smoothed stars."""
import csv
from pathlib import Path
import subprocess
import sys
import numpy as np
from obstructions import exact, passes
from regions import a,b,labels
from stars_at_end import load,bit
from volume import measures

assert __debug__
eps=np.finfo(float).eps
face=np.array([[1,2,3],[0,2,3],[0,1,3],[0,1,2]])

def dot(x,y):
    return np.einsum('...i,...i->...',x,y)

def norm(x):
    return np.sqrt(dot(x,x))

def ratio(p):
    u,v,w=(p[:,f] for f in face.T)
    longest=norm(p[:,a]-p[:,b]).max(axis=1)
    return np.linalg.det(p[:,1:]-p[:,:1])/(longest*norm(np.cross(v-u,w-u)).max(axis=1)),longest

def axes(folder,e,r):
    def data(name,kind=float,header=1):
        return np.loadtxt(folder/f'{name}-{e}.csv',delimiter=',',dtype=kind,skiprows=header,ndmin=2)
    cols=data('columns')
    tri=data('triangles',int,0)
    frames={int(x[1]):x for x in data('sectors')}
    fan={}
    for col,k,station,start,count,reverse in data('arcs',int):
        x=frames[col]
        assert x[3] and not reverse and count>0
        angle=x[8]*np.arange(count+1)[:,None]/count
        rays=x[9:12]*np.cos(angle)+x[12:15]*np.sin(angle)
        for i,n in enumerate(rays):
            assert start+i not in fan and abs(norm(n)-1)<1e-10
            fan[start+i]=n
    layer=r['k']>0
    corner=r['corner']%128
    normals=np.zeros_like(r['p'])
    partial=np.zeros(len(r),bool)
    fixed=(r['trace'][:,None]&(15^bit)!=0)|(r['k'][:,None]==1)
    fixed |= layer[:,None]&((corner==3)|(corner>=6))
    i,j=np.where(layer[:,None]&(corner!=3))
    col=tri[r['panel'][i],corner[i,j]%3]
    assert (col>=0).all() and (col<len(cols)).all()
    np.logical_or.at(partial,i,cols[col,13]<r['k'][i])
    normals[i,j]=cols[col,17:20]
    for ii,jj in zip(i,j):
        n=fan.get(r['v'][ii,jj])
        if n is not None:
            normals[ii,jj]=n
    group=np.select([~layer&(r['skin']!=0),~layer,(r['corner']>=128).any(axis=1),partial,r['skin']!=0],
                    [4,5,1,2,3],0)
    return normals,fixed,group

def support(folder,e,r,d):
    required=np.unique(d['v'][(d['q']<.05)|(d['J']<.0125)])
    r=r[np.isin(r['v'],required).any(axis=1)]
    normals,fixed,group=axes(folder,e,r)
    step=np.where(r['k']>0,r['step'].min(axis=1),np.inf)
    clearance,longest=ratio(r['p'])
    floor=np.minimum(.004*np.minimum(1,step/longest),np.where(r['k']>0,.5,1.)*clearance)
    mobile=[]
    for vertex in required:
        i,j=np.where(r['v']==vertex)
        assert np.all(r['keep'][i]&bit[j])
        if fixed[i,j].any():
            continue
        n=normals[i,j][r['k'][i]>0]
        if len(n) and not (n[0]==n).all():
            continue
        x=r['p'][i[0],j[0]]
        assert (r['p'][i,j]==x).all()
        lengths=norm(r['p'][i]-x)[r['v'][i]!=vertex]
        h=min(step[i].min(),lengths.min())
        assert h>0
        mobile.append((vertex,x,h,n[0] if len(n) else np.zeros(3)))
    v,p,h,n=map(np.array,zip(*mobile))
    idx=np.searchsorted(v,r['v'])
    idx[~np.isin(r['v'],v)]=-1
    i,j=idx[:,a].ravel(),idx[:,b].ravel()
    take=(i>=0)&(j>=0)
    label=labels(len(v),i[take],j[take])
    sizes=np.bincount(label)
    print('affected',len(r),'severe vertices',len(required),'mobile',len(v),'components',len(sizes),
          'coupled',sum(sizes>1),'largest',max(sizes),'groups',np.bincount(group))
    return r,group,floor,idx,label,p,h,n

def gaps(qjl):
    return np.maximum(0,np.log(qjl/[.2,.05,1.8])*[-1,-1,1])

def derivatives(p,t):
    # Derivative of the logarithmic residuals on the active branches.
    metric=t[:,:,[0,1,2,1,3,4,2,4,5]].reshape(len(p),4,3,3)
    d=p[:,a]-p[:,b]
    u=np.einsum('nij,nkj->nki',metric.mean(axis=1),d)
    ss=dot(u,d)
    inc=np.eye(4)[a]-np.eye(4)[b]
    gvol=np.linalg.inv(p[:,1:]-p[:,:1]).transpose(0,2,1)
    gvol=np.concatenate((-gvol.sum(axis=1,keepdims=True),gvol),axis=1)
    gq=2*np.einsum('nep,ei->nip',u,inc)/ss.sum(axis=1)[:,None,None]-2./3*gvol
    corner=(np.log(ss)@abs(inc)).argmax(axis=1)
    gj=np.einsum('nep,ei,ne->nip',u/ss[:,:,None],inc,abs(inc.T[corner]))-gvol
    u,w=(np.einsum('nkij,nkj->nki',metric[:,k],d) for k in (a,b))
    s,z=np.sqrt(dot(u,d)),np.sqrt(dot(w,d))
    l=2./3*(s+z-s*z/(s+z))
    i=np.arange(len(p)),l.argmax(axis=1)
    k=(s+z)**2
    g=(u[i]*((1-z*z/k)/s)[i][:,None]+w[i]*((1-s*s/k)/z)[i][:,None])*2/(3*l[i][:,None])
    gl=inc[i[1]][:,:,None]*g[:,None]
    return np.stack((gq,gj,gl),axis=1)

def check():
    x=np.array([[[0.,0.,0.],[3.,1.,0.],[.2,3.,0.],[.1,.2,.001]]])
    t=np.array([[[1.+i,.1,.2,1.,.1,3.] for i in range(4)]])
    residual=gaps(measures(x,t))
    assert np.all(residual>0)
    model=derivatives(x,t)
    for k in range(12):
        h=np.eye(12)[k].reshape(x.shape)*1e-8
        delta=(gaps(measures(x+h,t))-gaps(measures(x-h,t)))/2e-8
        np.testing.assert_allclose(delta,model[:,:,k//3,k%3],atol=2e-7,rtol=1e-6)
    assert np.allclose(model.sum(axis=2),0.)

def ledger(values):
    q,j,l=values.T
    x,y,z=q<.2,j<.05,l>1.8
    return np.array([x.sum(),y.sum(),z.sum(),(x|y).sum(),(x|y|z).sum(),
                     ((q<.05)|(j<.0125)).sum(),(l>4.).sum(),
                     -q.min(initial=.2),-j.min(initial=.05),l.max(initial=1.8)])

def descent(H,v,active):
    # Minimum-norm combination of the normalised gradients in the GN norm.
    # This is the steepest common descent direction for the model and all
    # movable extrema. Singular conflicts can leave no common direction.
    from scipy.optimize import minimize
    A=np.vstack([v,active])
    A=A[norm(A)>0]
    if not len(A):
        return np.zeros_like(v)
    inv=np.linalg.solve(H,A.T).T
    scale=np.sqrt(dot(A,inv))
    A/=scale[:,None]
    inv/=scale[:,None]
    M=A@inv.T
    result=minimize(lambda w:(.5*w@M@w,M@w),np.ones(len(A))/len(A),jac=True,
                    method='SLSQP',bounds=[(0.,1.)]*len(A),options={'ftol':1.e-12},
                    constraints={'type':'eq','fun':lambda w:w.sum()-1,'jac':lambda w:np.ones_like(w)})
    assert result.success,result.message
    z=-result.x@inv
    d=-v@z
    if not (d>0 and (A@z<0).all()):
        return np.zeros_like(v)
    return z*(d/(z@H@z))

def extremes(g,res,rows,k):
    active=np.zeros(len(rows),bool)
    for group in np.unique(g):
        active|=(g[rows]==group)&(res[rows,k]==res[g==group].max(axis=0)[k])
    return active

def solve(r,g,f,ix,x,h,n,joint,constrained):
    original=r['p']
    edges=original[:,a]-original[:,b]
    rotated=n[:,:,None]*n[:,None,:]
    divisor=dot(n,n)
    P=(np.eye(3)-rotated/np.where(divisor,divisor,1.)[:,None,None])*h[:,None,None]
    groups=[g==k for k in np.unique(g)]
    def score(p):
        values=measures(p,r['tensor'])
        return np.array([ledger(values[k]) for k in groups]),gaps(values)
    def trial(y):
        return np.where((ix>=0)[:,:,None],y[ix],original)
    y=x.copy()
    old,res=score(original)
    first=.5*dot(res.ravel(),res.ravel())
    cost=first
    steps=0
    stops=dict.fromkeys(('trust','volume','ledger','merit','exact'),0)
    for it in range(4):
        rows,k=np.where(res>0)
        if not len(rows):
            break
        p=trial(y)
        der=derivatives(p[rows],r['tensor'][rows])[np.arange(len(rows)),k]
        J=np.zeros((len(rows),len(x),3))
        i,j=np.where(ix[rows]>=0)
        u=ix[rows[i],j]
        J[i,u]=np.einsum('np,npq->nq',der[i,j],P[u])
        J=J.reshape(len(rows),-1)
        H=J.T@J
        if not joint:
            pairs=np.arange(H.shape[0])//3
            H[pairs[:,None]!=pairs]=0
        v=J.T@res[rows,k]
        H+=np.eye(len(H))
        if constrained:
            step=descent(H,v,J[extremes(g,res,rows,k)]).reshape(-1,3)
            step/=max(1.,max(norm(step)))
        else:
            step=-np.linalg.solve(H,v).reshape(-1,3)
            step/=np.maximum(1.,norm(step))[:,None]
        slope=v@step.ravel()
        if slope>=0:
            break
        step=np.einsum('nij,nj->ni',P,step)
        for k in range(53):
            alpha=.5**k
            z=y+alpha*step
            if (z==y).all():
                break
            if (norm(z-x)>h).any() or (abs(dot(z-x,n))>64*eps*(norm(x)+h)).any():
                stops['trust']+=1
                continue
            t=trial(z)
            if (dot(t[:,a]-t[:,b],edges)<.5*dot(edges,edges)).any() or (ratio(t)[0]<f).any():
                stops['volume']+=1
                continue
            new,d=score(t)
            if (new>old).any():
                stops['ledger']+=1
                continue
            value=.5*dot(d.ravel(),d.ravel())
            if value>=cost or value-cost>1e-4*alpha*slope:
                stops['merit']+=1
                continue
            points=exact(dict(zip(r['v'].ravel(),t.reshape(-1,3))))
            if not all(passes(points,ids,q) for ids,q in zip(r['v'],f)):
                stops['exact']+=1
                continue
            y,old,res,cost=z,new,d,value
            steps+=1
            break
        if steps<=it:
            break
    return trial(y),[len(r),len(x),steps,first,cost,max(norm(y-x)/h),*stops.values()]

def compare(state,event):
    r,g,f,idx,label,x,h,n=state
    initial=measures(r['p'],r['tensor'])
    before=ledger(initial)
    print('before',before[:7].astype(int),before[7:])
    with open(f'blocks-{event}.csv','w') as stream:
        writer=csv.writer(stream,lineterminator='\n')
        writer.writerow('constrained joint component cells free steps before after motion trust volume ledger merit exact strict0 strict1 severe0 severe1'.split())
        for constrained,joint in ((False,False),(False,True),(True,False),(True,True)):
            values=initial.copy()
            total=np.zeros(11)
            used=np.zeros(len(r),bool)
            for c in np.unique(label):
                sites=label==c
                k=((idx>=0)&sites[idx]).any(axis=1)
                assert not used[k].any()
                used[k]=True
                local=np.where(idx[k]>=0,np.cumsum(sites)[idx[k]]-1,-1)
                p,counts=solve(r[k],g[k],f[k],local,x[sites],h[sites],n[sites],joint,constrained)
                total+=counts
                values[k]=measures(p,r['tensor'][k])
                old,new=ledger(initial[k]),ledger(values[k])
                writer.writerow([int(constrained),int(joint),c,*counts,*map(int,(old[4],new[4],old[5],new[5]))])
            after=ledger(values)
            assert np.all(after<=before) and np.array_equal(initial[~used],values[~used])
            print('constrained',int(constrained),'joint',int(joint),'after',after[:7].astype(int),after[7:],
                  'steps',int(total[2]),'cost',total[3:5],'blocked',total[6:].astype(int))

if __name__=='__main__':
    check()
    H=np.eye(2)
    v=np.array([1.,0.])
    np.testing.assert_allclose(descent(H,v,[[0.,1.]]),[-.5,-.5],atol=1.e-8)
    np.testing.assert_allclose(descent(H,v,[[-1.,0.]]),[0.,0.])
    folder=Path(sys.argv[1])
    e=int(sys.argv[2])
    subprocess.run(['sha256sum','--quiet','-c',f'event-{e}.sha256'],cwd=folder,check=True)
    state=support(folder,e,*load(folder,e))
    compare(state,e)
