"""Necessary geometric conditions for a common ending of two advancing regular rays."""
from pathlib import Path
import numpy as np
from hashlib import sha256
from scipy.sparse import coo_matrix
import sys
assert __debug__
def norm(v):
    return np.linalg.norm(v,axis=-1)
def dot(a,b):
    return np.sum(a*b,axis=-1)

def meet(x,n,y,m):
    # Nearest point of the intersection of the prescribed tangent planes to the chord midpoint.
    dx=(y-x)*.5
    a=-dot(dx,n)
    cosine=dot(n,m)
    normal=m-cosine[:,None]*n
    sine=norm(normal)
    # Nearly parallel normals carry insufficient information on a common location. Count them separately.
    stable=(sine>np.sqrt(np.finfo(float).eps))&(cosine>0.)
    b=(dot(dx,m)-cosine*a)/np.where(stable,sine*sine,1.)
    p=x+dx+a[:,None]*n+b[:,None]*normal
    error=np.maximum(abs(dot(p-x,n)),abs(dot(p-y,m)))
    return p,stable,error

def test():
    n=np.array([[1.,0.,0.],[1,0,0],[1,0,0]])
    m=np.array([[.6,.8,0.],[1,0,0],[-.6,.8,0]])
    x=np.array([[1.,2.,3.],[1,0,0],[1,0,0]])
    y=np.array([[5.,0.,5.],[2,0,0],[2,0,0]])
    p,ok,e=meet(x,n,y,m)
    assert np.allclose(p[0],[1.,3.,4.]) and ok.tolist()==[True,False,False] and e[0]<1.e-14
    r,good,_=meet(y,m,x,n)
    assert np.allclose(r[good],p[good])

def read(folder,event):
    def manifest(name):
        return {v:k for k,v in (s.split('  ',1) for s in (folder/name).read_text().splitlines())}
    def file(name,table):
        path=folder/name
        assert sha256(path.read_bytes()).hexdigest()==table[name],name
        return path
    file('results.sha256',manifest('receipt.list'))
    solver=manifest('results.sha256')
    c=np.loadtxt(file(f'columns-{event}.csv',solver),skiprows=1,delimiter=',')
    t=np.loadtxt(file(f'triangles-{event}.csv',solver),dtype=np.int32,delimiter=',')
    assert c.shape[1]==22 and t.shape[1]==3 and t.max()<len(c) and not t.min()
    return c,t

def run(folder,event):
    c,t=read(folder,event)
    x,p,n=c[:,2:5],c[:,14:17],c[:,17:20]
    assert np.max(abs(norm(n)-1.))<1.e-12
    n=n/norm(n)[:,None]
    a=t.ravel()
    b=np.roll(t,-1,axis=1).ravel()
    adj=coo_matrix((np.ones(len(a),np.int8),(a,b)),shape=(len(p),len(p))).tocsr()
    assert adj.max()==1
    e=adj+adj.T
    i,j=e.nonzero()
    i,j=i[i<j],j[i<j]
    rim=np.zeros(len(p),bool)
    open_side=np.asarray(e[i,j]).ravel()==1
    rim[i[open_side]]=True
    rim[j[open_side]]=True
    # BuildBLWallFrame uses incident face dihedral, independent of the miter correction.
    text=(folder/'run.cfg').read_text()
    theta,=[float(z.split('=')[1]) for z in text.splitlines() if z.startswith('ADAP_ANGLE=')]
    assert theta==60.
    cross=np.cross(x[t[:,1]]-x[t[:,0]],x[t[:,2]]-x[t[:,0]])
    normals=cross/norm(cross)[:,None]
    index=coo_matrix((np.repeat(np.arange(len(t)),3),(a,b)),shape=adj.shape).tocsr()
    both=~open_side
    turn=dot(normals[np.asarray(index[i,j]).ravel()],normals[np.asarray(index[j,i]).ravel()])
    sharp=both&(turn<np.cos(np.deg2rad(theta)))
    feature=np.zeros(len(p),bool)
    feature[i[sharp]]=True
    feature[j[sharp]]=True
    regular=~feature&~rim&(c[:,13]>=2)
    assert regular.any() and feature.any()
    print('angle',theta,'feature',feature.sum(),'rim',rim.sum(),'regular',regular.sum())
    raw=p[j]-p[i]
    edge=x[j]-x[i]
    ratio=norm(raw)/norm(edge)
    equal=c[i,13]==c[j,13]
    smooth=regular[i]&regular[j]
    shrink=ratio<.5
    print(folder.name,event,'vertices',len(c),'sides',len(i),'factor max',ratio.max(),
          'expanded >2',np.sum(ratio>2),'smooth',np.sum(smooth&(ratio>2)),'in half',np.sum(shrink),
          'smooth',np.sum(smooth&shrink),'same k',np.sum(equal&smooth&shrink),
          'reversed projection',np.sum(dot(edge,raw)<=0))
    candidate=np.flatnonzero(equal&smooth&(ratio<1.))
    u,v=i[candidate],j[candidate]
    links=e.copy()
    links.data[:]=1
    common=links[u].multiply(links[v])
    link=np.diff(common.indptr)==2
    pos,stable,error=meet(p[u],n[u],p[v],n[v])
    move=np.maximum(norm(pos-p[u]),norm(pos-p[v]))/norm(edge[candidate])
    good=link&stable&(move<.5)
    assert np.all(error[good]<1.e-10)
    for r in (.5,.75,1.):
        test=ratio[candidate]<r
        print('  ratio',r,'pairs',test.sum(),'link',np.sum(test&link),'stable',np.sum(test&link&stable),
              'near',np.sum(test&good),'max error',error[test&good].max(initial=0.))
    if good.any():
        idx=np.argmin(np.where(good,ratio[candidate],np.inf))
        print('  smallest',int(c[u[idx],0]),int(c[v[idx],0]),'k',c[u[idx],13],'ratio',ratio[candidate[idx]],
              'motion',move[idx],'p',pos[idx])
if __name__=='__main__':
    test()
    g=Path(sys.argv[1]) if len(sys.argv)>1 else Path('path').read_text().strip()
    for case in ('goal_iges2','goal_crm2'):
        for event in (1,2):run(Path(g)/case,event)
