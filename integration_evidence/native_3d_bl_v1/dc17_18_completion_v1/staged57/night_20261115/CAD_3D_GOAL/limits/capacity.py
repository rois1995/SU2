"""Upper bounds on first-cell q and J on frozen bases, excluding first-section terminations."""
import csv
import hashlib
from pathlib import Path
import struct
import sys
from collections import Counter, defaultdict
import numpy as np

assert __debug__
root=Path(sys.argv[1]).resolve()
data=root/'checkpoints'
sys.path.insert(0,str(root/'goal_iges2'))
from stars import sidecar
from supports import atlas

def checked(p,manifest,original=None):
    with p.open('rb') as stream:
        digest=hashlib.file_digest(stream,'sha256').hexdigest()
    assert digest+'  '+(original or p.name) in manifest.read_text().splitlines(),p
    return p

def reference(case,cycle=None):
    d='goal_disk1/base' if case=='m6' else 'goal_traceends2'
    a='goal_stage1/first' if case=='m6' else d
    manifest=root/'goal_ortho1/bases.sha256'
    path=checked(data/a/'initial.native_ref',manifest,'../'+d+'/initial.native_ref')
    if cycle:
        path=checked(data/cycle/'adapted_mesh_adap_00001.su2.native_ref',root/cycle/'results.sha256')
    with path.open() as f:
        assert f.readline().strip()=='SU2_NATIVE_REFERENCE_3D 9'
        nm,nf=map(int,f.readline().split()[:2])
        names=[f.readline().strip().strip('"') for _ in range(nm)]
        markers={}
        original=defaultdict(list)
        for _ in range(nf):
            r=f.readline().split()
            k,m,a,b,c=(int(r[i]) for i in (0,1,2,6,10))
            markers[k]=m
            for x,y in ((a,b),(b,c),(c,a)):
                original[min(x,y),max(x,y)].append(m)
        assert len(markers)==nf and all(len(v)==2 for v in original.values())
    return names,markers,original

def mobility(path,nodes,cells,reference):
    names,markers,original=reference
    points,traces=atlas(path,nodes,cells)
    with path.open('rb') as f:
        f.seek(48+80*(len(nodes)+len(cells)))
        _,_,_,_,n,s,_,_,_=struct.unpack('<8Qd',f.read(72))
        assert n==len(points)
        f.seek(72*n,1)
        tr=np.fromfile(f,'<u8',4*s).reshape(-1,4)
        tag,generation,identity,_,nr,*_=struct.unpack('<3Qd7Q',f.read(88))
        assert tag==1 and generation in (1,2) and identity and nr==len(names)
        roles={a:b//4 for a,b in struct.iter_unpack('<2Q',f.read(nr*16))}
    mixed_roles=len(set(roles.values()))>1
    print('mobility version',generation,'identity',identity,'mixed',mixed_roles)
    edges=sorted(original)
    mixed={e for e,(i,j) in original.items() if roles[i]!=roles[j]}
    fixed={v for e in mixed for v in e}
    dims={r['id']:(int(r['feature']),int(r['version']),int(r['dim'])) for r in points}
    incident=defaultdict(set)
    faces={}
    for a,b,c,k in tr:
        m=markers[k]
        faces[tuple(sorted((a,b,c)))]=m
        for v in a,b,c:
            incident[v].add(roles[m])
    assert len(faces)==len(tr)
    def frozen(v):
        if not mixed_roles:
            return False
        feature,version,dim=dims[v]
        assert dim<=2 and version in (7,100,101),(v,version,dim)
        if dim==2 or version==101:
            return False
        if version==7:
            return edges[feature] in mixed if dim else feature in fixed
        return len(incident[v])>1
    return traces,faces,frozen

def area_vector(x):
    return np.cross(x[:,1]-x[:,0],x[:,2]-x[:,0])

def norm(v):
    return np.linalg.norm(v,axis=-1)

def bounds(x,m,h,n):
    # Seven possible apex sensors in the current first row, as in slabs/envelope.py.
    n=n/norm(n)[:,None]
    dual=np.einsum('ni,nkij,nj->nk',n,np.linalg.inv(m),n)
    assert np.min(dual)>0
    M=m+np.maximum(0,1/h**2-1/dual)[:,:,None,None]*np.einsum('ni,nj->nij',n,n)[:,None]
    apex=[*M.transpose(1,0,2,3),*((M+np.roll(M,-1,axis=1))*.5).transpose(1,0,2,3),M.mean(axis=1)]
    delta=np.roll(x,-1,axis=1)-x
    physical=h.mean(axis=1)*norm(area_vector(x))
    best=np.zeros((len(x),4))
    radius=np.zeros((len(x),3))
    for other in apex:
        L=np.linalg.cholesky((M.sum(axis=1)+other)/4)
        sides=delta@L
        lengths=norm(sides)
        A=norm(np.cross(sides[:,0],sides[:,1]))
        height=physical*L[:,0,0]*L[:,1,1]*L[:,2,2]/A
        S=(lengths**2).sum(axis=1)
        z=np.clip(np.sqrt(2*S/9),.9*height,1.1*height)
        q=12*np.cbrt(A*z*.5)**2/(4*S/3+3*z*z)
        corner=(lengths*np.roll(lengths,-1,axis=1)).max(axis=1)
        scatter=np.sqrt(2)*A/corner
        J=np.minimum(scatter,np.sqrt(2)*A/(.9*height)**2)
        best=np.maximum(best,np.column_stack([q,J,np.minimum(q/.2,J/.05),scatter]))
        radius=np.maximum(radius,lengths/(.9*height[:,None]))
    assert np.isfinite(best).all() and np.min(radius)>0
    return best,radius

def progression(c,tri):
    h,T,g=c[:,10],c[:,12],c[:,21]
    assert (h>0).all() and (T>0).all() and (g>1).all()
    predicted=np.log1p((g-1)*T/h)/np.log(g)
    assert np.allclose(predicted,c[:,8],rtol=1.e-13,atol=1.e-13)
    a=tri.ravel()
    b=np.roll(tri,-1,axis=1).ravel()
    L=norm(c[a,2:5]-c[b,2:5])
    for u,v in ((a,b),(b,a)):
        assert np.all(h[v]<=np.maximum(c[v,5],np.minimum(1.14*h[u],h[u]+.05*L))*(1+1.e-12))
        assert np.all(T[v]<=np.maximum(h[v],T[u]+.4*L)*(1+1.e-12))
    print('columns',len(c),'h0',h.min(),h.max(),'altitude changes',np.count_nonzero(c[:,9]!=h),
          'fixed sampled effective actual means',c[:,[6,7,8,13]].mean(axis=0),
          'built below floor of prediction',np.count_nonzero(c[:,13]<np.floor(predicted)))

def assess(case,event,ref):
    if event=='prior':
        directory='goal_integral1' if case=='m6' else 'goal_integral2'
        base='goal_disk1/base' if case=='m6' else 'goal_traceends2'
        path=checked(data/base/'prebl.bin',root/'goal_ortho1/bases.sha256','../'+base+'/prebl.bin')
        suffix=''
    elif event=='surface':
        directory='goal_ortho1/'+case
        path=checked(data/directory/'result.bin',root/directory/'results.sha256')
        suffix=''
    else:
        directory='goal_iges2' if case=='m6' else 'goal_crm2'
        suffix='-'+event
        path=checked(data/directory/('prebl'+suffix+'.bin'),root/directory/'results.sha256')
    print(case,event,path.relative_to(data))
    def table(name,dtype):
        fn=checked(data/directory/(name+suffix+'.csv'),root/directory/'results.sha256')
        return np.loadtxt(fn,delimiter=',',dtype=dtype,skiprows=int(name=='columns'))
    c=table('columns',float)
    tri=table('triangles',int)
    nw,nodes,cells=sidecar(path)
    assert c.shape[1]==22 and len(tri)==nw and np.array_equal(np.unique(tri),np.arange(len(c)))
    progression(c,tri)
    vi=c[:,0].astype('u8')
    v=np.searchsorted(nodes['id'],vi)
    assert np.array_equal(nodes['id'][v],vi) and np.array_equal(nodes['xyz'][v],c[:,2:5])
    traces,faces,frozen=mobility(path,nodes,cells,ref)
    marker=np.fromiter((faces[tuple(sorted(t))] for t in vi[tri]),int)
    known=(c[tri,13]>1).all(axis=1)
    panels=np.flatnonzero(known)
    tri=tri[known]
    x=c[tri,2:5]
    ids=vi[tri]
    h=c[tri,10]
    mid=x+.5*(h*c[tri,20])[:,:,None]*c[tri,17:20]
    m=nodes['metric'][v][:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)[tri]
    best,radius=bounds(x,m,h,area_vector(mid))
    planar,_=bounds(x,m,h,area_vector(x))
    tol=2.e-6
    locked=best[:,2]<1-tol
    angle=best[:,3]<.05-tol
    ideal=planar[:,2]<1-tol
    t=np.sqrt(.2**3/24.)
    floor=6*t/(1+np.sqrt(1-24*t*t))
    assert abs(24*floor**2/(2*floor**2+3)**2-.2**3)<1.e-16
    shortest=radius.argmin(axis=1)
    short=radius.min(axis=1)<floor*(1-tol)
    print('panels',nw,'excluded',nw-len(tri),'blocked',locked.sum(),'q',(best[:,0]<.2-tol).sum(),
          'J',(best[:,1]<.05-tol).sum(),'angle',angle.sum(),'short',short.sum(),
          'wall-normal diagnostic',ideal.sum(),'both normals',(ideal&locked).sum())
    area=norm(area_vector(x))*.5
    current=marker[known]
    for k in sorted(set(current)):
        mask=current==k
        print(ref[0][k],mask.sum(),'area',area[mask].sum(),'blocked',(mask&locked).sum(),
              'area',area[mask&locked].sum(),'angle',(angle&mask).sum(),'short',(short&mask).sum())
    records={}
    narrow=set()
    immobile=set()
    with Path(case+'-'+event+'.csv').open('w') as stream:
        out=csv.writer(stream,lineterminator='\n')
        out.writerow('panel,marker,a,b,fixed,trace,short,angle,x,y,z,area,side,h0,r_max,q_max,J_max,margin_upper,wall_normal_margin'.split(','))
        for i in np.flatnonzero(locked|short):
            j=shortest[i]
            k=(j+1)%3
            a,b=sorted(ids[i,[j,k]])
            fixed=int(frozen(a))+int(frozen(b))
            if short[i]:
                narrow.add((a,b))
                if fixed==2:
                    immobile.add((a,b))
            records[panels[i]]=[radius[i,j],*best[i,:3]]
            out.writerow([panels[i],ref[0][current[i]],a,b,fixed,int((a,b) in traces),int(short[i]),int(angle[i]),
                          *x[i].mean(axis=0),area[i],norm(x[i,j]-x[i,k]),h[i].mean(),*records[panels[i]],planar[i,2]])
    print('distinct short',len(narrow),'frozen at both ends',len(immobile),'least margin',best[:,2].min())
    if event=='prior':
        d=root/'goal_slabs1'/case
        with checked(d/'obstruction.csv',d/'band.sha256').open() as stream:
            prior={int(r['panel']):[float(r[k]) for k in ('r_max','q_max','J_max','margin_upper')]
                   for r in csv.DictReader(stream) if known[int(r['panel'])]}
        assert prior.keys()==records.keys(),(len(prior),len(records),sorted(prior.keys()^records.keys())[:5])
        error=np.max(np.abs(np.array([records[i] for i in prior])-np.array(list(prior.values()))))
        print('previous envelopes',len(prior),'max abs difference',error)
        assert error<tol
        if case=='hlp':
            assert len(immobile)==78
    assert np.all(angle<=locked)
    return immobile

if __name__=='__main__':
    for case in sys.argv[2:]:
        assert case in ('m6','hlp')
        ref=reference(case)
        prior=assess(case,'prior',ref)
        for event in ('surface','1','2'):
            if event!='surface' and not (data/('goal_iges2' if case=='m6' else 'goal_crm2')/('prebl-'+event+'.bin')).is_file():
                print('pending',case,event)
                continue
            if event=='1':
                updated=reference(case,'goal_iges2' if case=='m6' else 'goal_crm2')
                # Facet IDs are local to the stored atlas. Verify the labeled edge incidence separately.
                assert updated[0]==ref[0] and Counter(updated[1].values())==Counter(ref[1].values())
                print('reference facet IDs with different marker',sum(updated[1][k]!=m for k,m in ref[1].items()))
                assert updated[2].keys()==ref[2].keys()
                assert all(sorted(mm)==sorted(ref[2][e]) for e,mm in updated[2].items())
                ref=updated
            current=assess(case,event,ref)
            print('previous frozen ID pairs still short',len(current&prior),'different short ID pairs',len(current-prior))
