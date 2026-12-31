"""Find close opposing vertices across a long diagonal before BL growth."""
import subprocess
import numpy as np
from stars import sidecar
from supports import atlas
assert __debug__

def pairs(t):
    # For each edge, join both opposite vertices, maintaining orientation.
    cyc=np.concatenate([np.roll(t,k,axis=1) for k in range(3)])
    key=np.sort(cyc[:,:2],axis=1)
    order=np.lexsort(key.T)
    match=np.flatnonzero((key[order[1:]]==key[order[:-1]]).all(axis=1))
    assert np.all(np.diff(match)>1)
    x,y=cyc[order[match]],cyc[order[match+1]]
    assert np.array_equal(x[:,:2],y[:,1::-1])
    return np.column_stack((x,y[:,2]))

def load(root,event):
    subprocess.run(['sha256sum','-c','--quiet',f'wall-{event}.sha256'],cwd=root,check=True)
    file=root/f'prebl-{event}.bin'
    _,v,c=sidecar(file)
    p,traces=atlas(file,v,c)
    t=np.loadtxt(root/f'triangles-{event}.csv',dtype=int,delimiter=',')
    def data(name):
        return np.loadtxt(root/f'{name}-{event}.csv',delimiter=',',skiprows=1)
    a=data('columns')
    index=np.searchsorted(p['id'],a[:,0].astype('u8'))
    assert np.array_equal(a[:,0],p['id'][index]) and np.array_equal(a[:,2:5],p['xyz'][index])
    s=data('stopping')
    assert len(a)==len(s) and np.all(a[:,13]>0)
    return t,a,s,p[index],traces,v,c

def norm(x):
    return np.linalg.norm(x,axis=-1)
