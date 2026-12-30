"""One-ring evidence for the 690174 final active set. No access to CAD or CFD state."""
from hashlib import sha256
from pathlib import Path
import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

assert __debug__
path=Path('input.npz')
assert sha256(path.read_bytes()).hexdigest()=='86b51e8b7d038ce2c52900ddb2b259c15b7e6fefe997e0112b9b5a4a853e46ec'
data=np.load(path)
t=data['cells']
x0=data['start']
x=data['final']
axes=data['axes']
weights=data['weights']
minimum=data['minimum']
core=np.zeros(len(x),bool)
core[t[data['residual']<=0]]=True
assert np.max(np.abs(np.sum((x-x0)*axes,axis=1)))<1.e-10
assert not np.any(x[weights==0]!=x0[weights==0])
assert np.array_equal(np.unique(t),np.arange(len(x)))

def mag(q):
    return np.sqrt(np.sum(q*q,axis=-1))
def dot(p,q):
    return np.sum(p*q,axis=-1)
def projection(delta,v):
    a=axes[v]
    return (delta-dot(delta,a)[...,None]*a)*weights[v][...,None]
def evaluate(points,rows=t,grad=True):
    ids=np.arange(len(rows))
    p=points[rows]
    a,b,c=np.moveaxis(p[:,1:]-p[:,:1],1,0)
    vol=dot(a,np.cross(b,c))
    faces=(np.arange(4)[:,None]+np.arange(1,4))%4
    normals=np.cross(p[:,faces[:,1]]-p[:,faces[:,0]],p[:,faces[:,2]]-p[:,faces[:,0]])
    areas=mag(normals)
    edge=np.triu_indices(4,1)
    dif=p[:,edge[0]]-p[:,edge[1]]
    lengths=mag(dif)
    longest=lengths.argmax(axis=1)
    largest=areas.argmax(axis=1)
    length=lengths[ids,longest]
    area=areas[ids,largest]
    value=vol-minimum*area*length
    margin=32.*np.finfo(float).eps*(np.abs(p).max(axis=(1,2))+length)*length*length
    if not grad:return value
    db,dc,dd=np.cross(b,c),np.cross(c,a),np.cross(a,b)
    jacobian=np.stack((-(db+dc+dd),db,dc,dd),axis=1)
    face=faces[largest]
    normal=normals[ids,largest]/area[:,None]
    for j in range(3):
        e=p[ids,face[:,(j+1)%3]]-p[ids,face[:,(j+2)%3]]
        jacobian[ids,face[:,j]]-=(minimum*length)[:,None]*np.cross(e,normal)
    along=(minimum*area/length)[:,None]*dif[ids,longest]
    jacobian[ids,edge[0][longest]]-=along
    jacobian[ids,edge[1][longest]]+=along
    return value,margin,projection(jacobian,rows),vol/(length*area)

def groups(idx,live):
    v=t[idx]
    active=live[v]
    graph=coo_matrix((np.ones(active.sum()),(np.nonzero(active)[0],v[active])),shape=(len(idx),len(x))).tocsr()
    _,label=connected_components(graph@graph.T,directed=False)
    return sorted([idx[label==k] for k in np.unique(label)],key=lambda a:-len(a))

if __name__=='__main__':
    initial,margin,g,old_ratio=evaluate(x0)
    current,_,jac,ratio=evaluate(x)
    scaled=np.maximum(margin,mag(g.reshape(len(t),-1)))
    assert np.max(abs(current-data['residual']))<1.e-12
    deficit=margin-current
    bad=current<=0
    assert np.sum(bad)==92 and np.sum(ratio<=0)==31
    print('sites cells core',len(x),len(t),core.sum(),'movable',np.sum(core&(weights>0)))
    print('inverted',np.sum(ratio<=0),'minimum ratio',np.min(ratio),'start',np.min(old_ratio),
          'clearance violations',np.sum(bad),'active',np.sum(deficit>0))
    print('depth scaled deficits',np.percentile((deficit/scaled)[bad],[0,25,50,90,100]))
    print('first and last active BL rows',data['rows'][bad&(minimum==0)][[0,-1]])
    for idx in groups(np.flatnonzero(bad),weights>0):
        sites=np.unique(t[idx])
        p=x[sites]
        v=sites[weights[sites]>0]
        ids,inv=np.unique(t[idx].ravel(),return_inverse=True)
        a=np.zeros((len(idx),len(ids),3))
        a[np.arange(len(idx))[:,None],inv.reshape(-1,4)]=jac[idx]/scaled[idx,None,None]
        a=a.reshape(len(idx),-1)
        u,s,w=np.linalg.svd(a,full_matrices=False)
        d=deficit[idx]/scaled[idx]
        print('component',len(idx),'row min',data['rows'][idx].min(),'BL',np.sum(minimum[idx]==0),
              'inv',np.sum(ratio[idx]<=0),'free',len(v),'sliding',np.sum(mag(axes[v])>0),
              'sigma',s.min(),'unconstrained norm',np.linalg.norm((u.T@d)/s),
              'gap',d.max(),'center',p.mean(axis=0))
