"""Upper bounds for first-row shape on a fixed triangle under the original H9 constraint."""
import csv
import re
import numpy as np
assert __debug__

def bounds(area,edges,lower,upper):
    # area is twice triangle area. The sum of apex squared distances is
    # S/3 + 3h^2 + 3||projection - centroid||^2 in transformed space.
    s=edges.sum(axis=1)
    h=np.clip(np.sqrt(2*s/9),lower,upper)
    q=12*np.cbrt(area*h*.5)**2/(4*s/3+3*h*h)
    pair=np.sqrt((edges*np.roll(edges,1,axis=1)).max(axis=1))
    j=np.minimum(1.,np.sqrt(2.)*area/np.maximum(pair,lower**2))
    return q,j

def test():
    # A regular tetrahedron attains equality. A thin base limits every apex.
    q,j=bounds(np.array([np.sqrt(.75),.001]),np.array([[1.,1.,1.],[1.,1.+1.e-6,1.e-6]]),.5,2.)
    assert abs(q[0]-1.)<1.e-14 and j[0]==1. and q[1]<.2 and j[1]<.05
    assert bounds(np.array([np.sqrt(.75)]),np.array([[1.,1.,1.]]),10.,12.)[1][0]<.05

    for step in (1.,1.e-5):
        h=np.full((1,3),step)
        face=np.array([[[0.,0.,0.],[1.,0.,0.],[0.,1.,0.]]])
        m=np.broadcast_to(np.eye(3),(1,3,3,3))
        normal=np.array([[0.,0.,1.]])
        ref={'q':12.*.5**(2./3.)/9.,'J':np.sqrt(.5)}
        limit,error,radius=ceilings(m,h,normal,face,step*normal,.1,ref)
        assert np.isclose(radius.min(),1./.9) and error[0]<1.e-12 and limit[0]>=ref['q']/.2

def ceilings(m,h,normal,face,apex,tolerance,observed):
    # Keep the normal update separate from the sensor to avoid cancellation
    # between nearly parallel rows of the highly anisotropic tensor.
    gain=np.maximum(0.,1./h**2-1./np.einsum('bi,bkij,bj->bk',normal,np.linalg.inv(m),normal))
    x=face-face[:,0:1]
    y=np.concatenate((x,(apex-face[:,0])[:,None]),axis=1)
    area=np.cross(x[:,1],x[:,2])
    volume=np.abs(np.einsum('ij,ij->i',area,y[:,3]))
    target=np.linalg.norm(area,axis=1)*h.mean(axis=1)
    assert np.all(np.abs(volume/target-1)<=tolerance+1.e-9)
    i,j=np.tril_indices(4,-1)
    dx=y[:,i]-y[:,j]
    projection=np.einsum('bki,bi->bk',dx,normal)
    result=[]
    radius=np.zeros((len(face),3))
    discrepancy=[]
    # A column, an averaged side, or the H9 interior point supplies the fourth tensor.
    basis=np.eye(3)
    for weights in np.vstack((basis,(1-basis)*.5,basis.mean(axis=0))):
        w=(1.+weights)/4.
        a=np.einsum('k,bkij->bij',w,m)
        g=gain@w
        factor=np.sqrt(np.linalg.det(a)*(1.+g*np.einsum('bi,bij,bj->b',normal,np.linalg.inv(a),normal)))
        edges=np.einsum('bki,bij,bkj->bk',dx,a,dx)+g[:,None]*projection**2
        # The six minors of the two transformed base edges give the area
        # without subtracting nearly equal squared lengths.
        u=np.concatenate((x[:,1:]@np.linalg.cholesky(a),projection[:,[0,1],None]*np.sqrt(g)[:,None,None]),axis=2)
        double=np.linalg.norm(u[:,0,i]*u[:,1,j]-u[:,0,j]*u[:,1,i],axis=1)
        height=target*factor/double
        q,jac=bounds(double,edges[:,:3],height*(1-tolerance),height*(1+tolerance))
        radius=np.maximum(radius,np.sqrt(edges[:,:3])/(height[:,None]*(1.-tolerance)))
        result.append(np.minimum(q/.2,jac/.05))
        # Recover the reported q and J independently for one of the apex tensors.
        q0=12*np.cbrt(.5*volume*factor)**2/edges.sum(axis=1)
        products=[edges[:,(i==v)|(j==v)].prod(axis=1) for v in range(4)]
        j0=np.minimum(1.,np.sqrt(2.)*volume*factor/np.sqrt(np.max(products,axis=0)))
        discrepancy.append(np.maximum(abs(q0/observed['q']-1.),abs(j0/observed['J']-1.)))
    return np.max(result,axis=0),np.min(discrepancy,axis=0),radius

def study(event,d,signed,path):
    test()
    signed('stars.py','receipt.list')
    from stars import sidecar
    cfg=signed('run.cfg','receipt.list').read_text()
    setting=re.search(r'^ADAP_BL_FIRST_HEIGHT_TOL\s*=\s*(\S+)',cfg,re.M)
    tol=float(setting[1]) if setting else .1
    _,v,_=sidecar(signed(f'prebl-{event}.bin'))
    columns=np.genfromtxt(signed(f'columns-{event}.csv'),delimiter=',',names=True)
    t=np.loadtxt(signed(f'triangles-{event}.csv'),delimiter=',',dtype=int)
    markers=np.loadtxt(signed(f'panels-{event}.csv'),dtype=int)
    names=[r[0] for r in csv.reader(signed(f'markers-{event}.csv').open())]
    assert len(t)==len(markers) and columns['layers'].min()>1
    d=d[(d['k']>0)&((d['crease']&128)==0)]
    shape=np.minimum(d['q']/.2,d['J']/.05)
    parents=d['panel']
    assert np.array_equal(markers[parents],d['marker'])
    first=d[(d['k']==1)&((d['station']==0).sum(axis=1)==3)]
    p=first['panel']
    assert len(np.unique(p))==len(p)
    ids=columns['wall'].astype('u8')
    at=np.searchsorted(v['id'],ids)
    x=np.column_stack([columns[j] for j in 'xyz'])
    assert np.array_equal(v['id'][at],ids) and np.array_equal(v['xyz'][at],x)
    xyz=x[t]
    area=.5*np.linalg.norm(np.cross(xyz[:,1]-xyz[:,0],xyz[:,2]-xyz[:,0]),axis=1)
    a=t[p]
    assert np.array_equal(np.sort(first['v'][first['station']==0].reshape(-1,3)),np.sort(ids[a]))
    apex=first['p'][first['station']!=0]
    m=v['metric'][at[a]][:,:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3,3)
    h=columns['h0'][a]
    ray=np.column_stack([columns['d'+j] for j in 'xyz'])
    mid=xyz[p]+.5*(h*columns['miter'][a])[:,:,None]*ray[a]
    n=np.cross(mid[:,1]-mid[:,0],mid[:,2]-mid[:,0])
    n/=np.linalg.norm(n,axis=1)[:,None]
    limit,error,radius=ceilings(m,h,n,xyz[p],apex,tol,first)
    assert np.isfinite(limit).all() and np.isfinite(error).all()
    # Report the reconstruction accuracy separately from all strict decisions.
    observed=np.minimum(first['q']/.2,first['J']/.05)
    assert np.all(observed*(1-error)<=limit*(1+1.e-8))
    # Same fixed-edge bound as slabs/envelope.py, now on the published sheets.
    z=np.sqrt(.2**3/24.)
    floor=6*z/(1+np.sqrt(1-24*z*z))
    assert abs(24*floor**2/(2*floor**2+3)**2-.2**3)<1.e-16
    u,w=np.tril_indices(3,-1)
    pairs=np.sort(a[:,np.stack((u,w),axis=1)],axis=2)
    short=np.unique(pairs[radius<floor*(1.-2.e-6)],axis=0)
    # An edge between wall markers is an interface independently of the CAD face numbers.
    key=lambda u,w:np.minimum(u,w)*len(columns)+np.maximum(u,w)
    on=np.isin(key(t,np.roll(t,-1,axis=1)),key(*short.T))
    links={tuple(edge):set() for edge in short}
    for panel,side in zip(*np.nonzero(on)):
        edge=tuple(sorted((t[panel,side],t[panel,(side+1)%3])))
        links[edge].add(markers[panel])
    assert all(links.values())
    print('short at base',len(links),'interfaces',sum(len(m)>1 for m in links.values()),
          'H9 edge ratio floor',floor,'near shape bound',sum(abs(limit-1.)<=2.e-6))
    groups=np.zeros(len(t),int)
    groups[parents[d['k']==1]]=1
    groups[p]=2
    groups[p[observed<1.]]=3
    groups[p[(observed<1.)&(limit<1.-2.e-6)]]=4
    bands=('first_clear','other_first','base_length_only','base_shape','base_shape_bound')
    qmax=np.full(len(t),np.inf)
    qmax[p]=limit
    print('first wall cells rejected',len(p),'shape',sum(observed<1.),'limited',sum(groups==4),
          'reconstruction residual p50 p99 max',np.percentile(error,[50,99,100]))
    with path.open('w') as stream:
        writer=csv.writer(stream,lineterminator='\n')
        writer.writerow('marker category panels area strict shape severe L k1_shape k2_10_shape k11_20_shape later_shape panel_bound_min bound_min'.split())
        for patch in [-1]+list(range(len(names))):
            mask=np.ones(len(t),bool) if patch<0 else markers==patch
            for z,label in enumerate(bands):
                where=mask&(groups==z)
                if not where.any():continue
                match=where[parents]
                poor=match&(shape<1.)
                k=d['k'][poor]
                index=np.argmin(np.where(where,qmax,np.inf))
                writer.writerow(['all' if patch<0 else names[patch],label,where.sum(),area[where].sum(),
                    match.sum(),poor.sum(),(shape[match]<.25).sum(),(d['L'][match].max(axis=1)>1.8).sum(),
                    (k==1).sum(),((k>1)&(k<=10)).sum(),((k>10)&(k<=20)).sum(),(k>20).sum(),
                    *([index,qmax[index]] if np.isfinite(qmax[index]) else ['',''])])
