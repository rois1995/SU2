"""Measure the free CAD apices of opposed shallow triangles on SHA-checked stars."""
import csv
from itertools import permutations
from functools import lru_cache
from pathlib import Path
import numpy as np
import sys
from apices import load,pairs,norm
from stars import vol6,normals_angle
from volume import measures
import cad
from center import center as kernel
assert __debug__

def angle(n,m):
    return np.degrees(np.arctan2(norm(np.cross(n,m)),np.einsum('...i,...i->...',n,m)))

def normal(x):
    v=np.cross(x[:,1]-x[:,0],x[:,2]-x[:,0])
    return v/norm(v)[:,None]

def prism(x,m):
    # Three ordinary advances of an upright unit-height triangular prism.
    d=x-x[:,:1]
    u=d[:,1]/norm(d[:,1])[:,None]
    E=np.stack((u,np.cross(normal(x),u)),axis=1)
    cell=np.zeros((len(x),4,3))
    cell[:,:3,:2]=d@E.transpose(0,2,1)
    M=m[:,:,[0,1,2,1,3,4,2,4,5]].reshape(len(x),3,3,3)
    T=E[:,None]@M@E[:,None].transpose(0,1,3,2)
    s=np.zeros((len(x),4,6))
    s[:,:3,0],s[:,:3,1],s[:,:3,3]=T[:,:,0,0],T[:,:,0,1],T[:,:,1,1]
    s[:,:,5]=1.
    span=np.zeros(len(x))
    for j in range(3):
        delta=x[:,j]-x[:,j-1]
        a,b=[np.sqrt(np.einsum("ni,nij,nj->n",delta,M[:,i],delta)) for i in [j,j-1]]
        hi=np.maximum(a,b)
        r=np.minimum(a,b)/hi
        span=np.maximum(span,hi*(2./3.)*(1+r+r*r)/(1+r))
    best=np.zeros(len(x))
    longest=np.zeros(len(x))
    for order in permutations(range(3)):
        cell[:,:3,2]=0
        margin=1.8/np.maximum(np.finfo(float).tiny,span)
        for j in order:
            cell[:,3]=cell[:,j]
            cell[:,3,2]=1.
            s[:,3]=s[:,j]
            q,jac,l=measures(cell,s).T
            longest=np.maximum(longest,l)
            margin=np.minimum(margin,np.minimum(q/.2,jac/.05))
            cell[:,j,2]=1.
        best=np.maximum(best,margin)
    return 1/best,longest

def pack(x,metric):
    q,j,l=measures(x,metric).T
    return (min(q),min(j),max(l),sum((q<.2)|(j<.05)|(l>1.8)))

def bounds(tag,fan,limit,opposite):
    p=fan[0,0]
    samples=np.vstack((fan.mean(axis=1),(p+fan[:,1])/2))
    foot,n,uv=cad.project(tag,samples)
    dist=np.einsum('ij,ij->i',n,samples-foot)
    assert max(norm(samples-foot))<=limit
    w=np.repeat([1/3,1/2],len(fan))
    for sign in (-1,1):
        yield from zip(sign*w[:,None]*n,limit+sign*dist)
    u,v,z=opposite.transpose(1,0,2)
    r=np.cross(v-u,z-u)
    h=np.einsum('ij,ij->i',r,p-u)
    yield from zip(np.sign(h)[:,None]*r,abs(h))

def run(root,e):
    t,a,s,p,traces,v,c=load(root,e)
    x=a[:,2:5]
    z=s[:,1]/a[:,12]
    quads=pairs(t)
    b,d,i,j=quads.T
    aspect=norm(x[i]-x[j])/norm(x[b]-x[d])
    assert np.array_equal(a[:,0],p['id'])
    print('stopped',np.sum(s[:,0]>=2),'short',sum(z<.5),'pairs',len(aspect))
    for k in (.1,.25,.5,1.):
        w=np.unique(quads[aspect<k,2:])
        print('ratio below',k,sum(s[w,0]>=2),'short',sum(z[w]<.5))
    # Do not assume that CAD importers number the faces the same way.
    w=np.argmin(z)
    quad=quads[np.argmin(np.where((i==w)|(j==w),aspect,np.inf))]
    tags=[]
    for tag in cad.visible(x[w]):
        foot,n,uv=cad.project(tag,x[w])
        if norm(foot[0]-x[w])<1.e-7 and np.allclose(uv,p['uv'][w],rtol=0.,atol=1.e-6):
            tags.append(tag)
    tag,=tags
    y=x[quad]
    foot,n,uv=cad.project(tag,y)
    assert max(norm(foot-y))<1.e-7
    print('worst',p['id'][quad],p['feature'][quad],p['dim'][quad],'CAD surface',tag, 'step distances',norm(foot-y))
    print('diagonal/width',norm(y[1]-y[0]),norm(y[2]-y[3]),'traced',tuple(sorted(p['id'][quad[:2]])) in traces,
          'dihedral',normals_angle(*y),'CAD spread',angle(n[:,None],n).max())
    columns=p['id'][quad[2:]]
    ci,local=np.where(np.isin(c['v'],columns))
    assert len(set(ci))==len(ci)
    rows=c[ci]
    ids=np.searchsorted(v['id'],rows['v'])
    print('outer owners',np.unique(rows['owner']),'incident',len(rows))
    star=t[np.isin(t,quad[2:]).any(axis=1)]
    m=v['metric'][np.searchsorted(v['id'],p['id'][star])]
    base=x[star]
    labels=np.loadtxt(root/f'panels-{e}.csv',dtype=int)
    limits=np.loadtxt(root/f'markers-{e}.csv',delimiter=',',usecols=2)
    (limit,)=np.unique(limits[labels[np.isin(t,quad[2:]).any(axis=1)]])
    print("chord limit",limit)
    assert len(np.unique(rows['owner']))==1 and np.all(rows['sensor']==1)
    assert np.array_equal(rows['v'],v['id'][ids])
    steps=np.array([0.,1.,.5,.25])
    alt=np.zeros((3,2,4,3))
    for r,index in enumerate(quad[2:]):
        ring=np.unique(t[(t==index).any(axis=1)])
        faces=t[(t==index).any(axis=1)]
        fan=np.array([np.roll(h,-list(h).index(index)) for h in faces])
        assert p[index]['dim']==2 and p[index]['feature']==p[w]['feature']
        assert all(tuple(sorted(p['id'][[index,j]])) not in traces for j in ring if j!=index)
        fixed=rows['v']!=p[index]['id']
        select=fixed.sum(axis=1)==3
        opposite=v['xyz'][ids[select][fixed[select]]].reshape(-1,3,3)
        constraints=bounds(tag,x[fan],limit,opposite)
        directions=(x[ring[ring!=index]].mean(axis=0)-x[index],
                    kernel(x[fan],n[r+2]),kernel(x[fan],n[r+2],constraints))
        for mode,direction in enumerate(directions):
            trial=alt[mode,r]
            trial[:],_,uv=cad.project(tag,x[index]+steps[:,None]*direction)
            trial[0]=x[index]
            assert max(norm(cad.model.getValue(2,tag,uv.ravel()).reshape(-1,3)/cad.unit-trial))<1.e-7
            assert all(cad.model.isInside(2,tag,q,parametric=True) for q in uv)
        print('vertex',index,'valence',len(ring)-1,'steps',alt[:,r,1]-x[index])
    assert np.all(np.isin(quad[2:],star))
    @lru_cache(None)
    def distance(x):
        pt,_,param=cad.project(tag,x)
        return norm(pt[0]-x),1-cad.model.isInside(2,tag,param[0],parametric=True)
    def chord(y):
        samples=np.vstack((y.mean(axis=1), ((y+np.roll(y,1,axis=1))/2).reshape(-1,3)))
        dist,out=zip(*(distance(tuple(sample)) for sample in samples))
        return max(dist),sum(out)
    for method,proposals in zip(('centroid','free','bounded'),alt):
        result=[]
        for r in range(4):
            for k in range(4):
                q=y.copy()
                q[2:]=proposals[0,r],proposals[1,k]
                B=base.copy()
                points=v['xyz'][ids].copy()
                for u,source in zip(quad[2:],q[2:]):
                    B[star==u]=source
                    points[rows['v']==p['id'][u]]=source
                tilt=angle(normal(B),normal(base))
                test=all(vol6(*tet)>0 for tet in points)
                debt,longest=prism(B,m)
                summary=[steps[r],steps[k],round(normals_angle(*q),4),max(tilt),max(debt),sum(np.maximum(debt-1,0)),max(longest),int(test)]
                if test:
                    summary.extend(pack(points,v['metric'][ids]))
                else:
                    summary.extend(['']*4)
                summary.extend(chord(B))
                result.append(summary)
        with open(method+'.csv','w') as stream:
            writer=csv.writer(stream,lineterminator='\n')
            writer.writerow('first second angle tilt worst_prism debt longest_diag positive qmin jmin Lmax rejected sample_max outside'.split())
            writer.writerows(result)
        ref=result[0]
        print(method,'before',ref)
        good=[row for row in result if row[7] and row[13]==0 and row[12]<=limit and
              row[8]>=ref[8] and row[9]>=ref[9] and row[10]<=ref[10] and row[11]<=ref[11] and
              row[4]<=ref[4] and row[5]<=ref[5] and row[6]<=max(1.8,ref[6])]
        print('preserved',len(good),'min angle',min(good,key=lambda r:r[2]))
        print('volume positive',sum(v[7] for v in result),'min debt',min((v for v in result if v[7]),key=lambda row:row[5]))
    cad.gmsh.finalize()
if __name__=='__main__':
    run(Path(sys.argv[1]),int(sys.argv[2]))
