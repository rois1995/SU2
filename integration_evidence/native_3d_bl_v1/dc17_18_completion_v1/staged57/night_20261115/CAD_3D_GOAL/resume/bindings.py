"""Find wall-support changes that can bypass the direct CAD-face lookup."""
from collections import Counter
import hashlib
from pathlib import Path
import numpy as np
from stars import sidecar
from supports import atlas

assert __debug__
def read(name):
    path=Path(name+'.bin')
    with path.open('rb') as f:
        h=hashlib.sha256()
        for data in iter(lambda:f.read(2**20),b''): h.update(data)
    assert h.hexdigest()+'  '+path.name in Path('results.sha256').read_text().splitlines()
    n,x,a=sidecar(path)
    p,_=atlas(path,x,a)
    print(path,n,sorted(Counter(zip(p['version'].tolist(),p['dim'].tolist())).items()))
    return p

source=read('input-1')
base=read('input-2')
out=read('prebl-2')
direct=lambda p:(p['version']==100)&(p['dim']==2)
for old in (source,base):
    keys=out[~direct(out)]
    ids,i,j=np.intersect1d(old['id'],keys['id'],assume_unique=True,return_indices=True)
    a=old[i]
    b=keys[j]
    assert np.array_equal(a['id'],b['id'])
    changed=(a['feature']!=b['feature'])|(a['version']!=b['version'])|(a['dim']!=b['dim'])
    print('direct at prior stage',direct(old).sum(),'now',direct(out).sum(),'remaining non-face',len(keys),'common',len(ids))
    print('was direct face, lost',direct(a).sum(),'other support changes',int((~direct(a)&changed).sum()))
    for r in np.flatnonzero(changed)[:3]:
        print(a[r],b[r])
    keep=~(a['version']==100)&(a['dim']==0)
    print('non-CAD reference vertex associations',keep.sum(),'not referencing own ID',(a['feature'][keep]!=a['id'][keep]).sum())
