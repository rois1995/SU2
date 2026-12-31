"""Non-periodic, interior Green-Gauss stencils on the saved complete stars."""
from pathlib import Path
import subprocess
import sys
import csv
import numpy as np
from stars_at_end import load,bit
assert __debug__

def operator(x,t):
    # Centre is point 0, first index of each incident tetrahedron.
    edge=x[t]-x[0]
    vol=np.abs(np.linalg.det(edge))
    grad=np.linalg.inv(edge).transpose(0,2,1)
    D=(grad+grad.sum(axis=1,keepdims=True))*vol[:,None,None]
    B=np.zeros_like(x)
    np.add.at(B,t,D)
    B[0]=B.sum(axis=0)
    return B.T/(2*vol.sum())

def facets(x,t):
    # Independent integration of the two triangular dual faces per edge.
    D=np.zeros_like(x)
    volume=0.
    for cell in t:
        p=x[cell]-x[0]
        volume+=abs(np.dot(p[0],np.cross(p[1],p[2])))/24
        center=p.sum(axis=0)/4
        for i,j in enumerate(cell):
            mid=p[i]/2
            for k in range(3):
                if i==k:
                    continue
                face=(p[i]+p[k])/3
                normal=np.cross(center-mid,face-mid)/2
                D[j]+=normal*np.sign(p[i]@normal)
    D[0]=D.sum(axis=0)
    return D.T/(2*volume)

def measure(x,t):
    X=x-x.mean(axis=0)
    B=operator(x,t)
    assert np.allclose(B,facets(x,t),rtol=1.e-7,atol=1.e-8*np.abs(B).max())
    sv=np.linalg.svd(X@B,compute_uv=False)
    Q,R=np.linalg.qr(X)
    assert np.allclose(sv[:3],np.linalg.svd(R@B,compute_uv=False),rtol=1.e-8)
    identity=np.max(np.abs(B@X-np.eye(3)))
    const=np.linalg.norm(R@B.sum(axis=1))
    # Pull back to centred orthonormal coordinates before testing invariance.
    value=np.linalg.svd(operator(Q,t),compute_uv=False)[0]
    assert abs(value-sv[0])<1.e-7*value and value>=1.-1.e-10
    return value,identity,const

def check():
    # Opposite axial neighbours give a centred difference.
    p=np.vstack([np.zeros(3),np.eye(3),-np.eye(3)])
    t=np.array([[a,b,c] for a in (1,4) for b in (2,5) for c in (3,6)])
    assert abs(measure(p,t)[0]-1.)<1.e-13
    p[1]*=16
    first=measure(p,t)[0]
    assert first>1.1
    F=np.array([[1.,.2,0],[.5,1.,0.],[0.,0.,1.e-5]])
    value=measure(p@F+np.array([.5,.1,1]),t[::-1,::-1])[0]
    assert abs(first/value-1)<1.e-9

def main(folder,e):
    subprocess.run(['sha256sum','--quiet','-c',f'event-{e}.sha256'],cwd=folder,check=True)
    r,d=load(folder,e)
    i,j=np.where((r['keep'][:,None]&bit)!=0)
    ids=r['v'][i,j]
    order=np.argsort(ids)
    i,j=i[order],j[order]
    current,begin=np.unique(ids[order],return_index=True)
    q,jac=d['q'],d['J']
    severe=(q<.05)|(jac<.0125)
    groups={'severe':severe,'severe_BL':severe&(d['k']>0),'severe_outer':severe&(d['k']==0),
            'over4':d['L'].max(axis=1)>4,'shape':(q<.2)|(jac<.05)}
    masks={key:np.isin(current,d['v'][mask]) for key,mask in groups.items()}
    out=[]
    with open(f'gain-{e}.csv','w') as stream:
        writer=csv.writer(stream,lineterminator='\n')
        writer.writerow(['id','x','y','z','degree','tets',*masks,'gain','affine','constant'])
        for at,(start,end) in enumerate(zip(begin,np.r_[begin[1:],len(i)])):
            s=i[start:end]
            c=j[start:end]
            if ((r['trace'][s]&(15^bit[c]))!=0).any():
                continue
            assert np.all(r['p'][s,c]==r['p'][s[0],c[0]])
            keep=np.arange(4)[None,:]!=c[:,None]
            sites,first,where=np.unique(r['v'][s][keep],return_index=True,return_inverse=True)
            t=where.reshape(-1,3)+1
            x=np.vstack((r['p'][s[0],c[0]],r['p'][s][keep][first]))
            v=measure(x,t)
            writer.writerow([current[at],*x[0],len(sites),len(t),*[int(m[at]) for m in masks.values()],*v])
            out.append((at,*v))
    a,g,h,k=np.array(out).T
    print('interior',len(a),'boundary',len(current)-len(a),'errors',max(h),max(k))
    assert max(h)<1.e-7 and max(k)<1.e-7
    masks['other']=~(masks['severe']|masks['over4'])
    for name,m in masks.items():
        g0=g[m[a.astype(int)]]
        if len(g0):
            print(name,len(g0),np.round(np.percentile(g0,[50,95,99,100]),5))

if __name__=='__main__':
    check()
    main(Path(sys.argv[1]),int(sys.argv[2]))
