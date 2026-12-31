"""Read the owner set and physical facets at both free apices and their fixed rims."""
from pathlib import Path
import numpy as np
from apices import atlas,sidecar
from hashlib import sha256
import sys
assert __debug__
def inspect(path,signature,apices):
    with path.open('rb') as f:assert sha256(f.read()).hexdigest()==signature
    _,nodes,c=sidecar(path)
    p,traces=atlas(path,nodes,c)
    fixed=set()
    for u in apices:
        assert np.any(c['v']==u)
        star=c[(c['v']==u).any(axis=1)]
        for row in star:
            for j in range(4):
                if row['mask']&(1<<j) and row['v'][j]!=u:
                    wall=[int(b) for b in np.delete(row['v'],j)]
                    print('center',u,'triangle',wall,'facet',int(row['facets'][j]))
                    fixed.update(wall)
    for u in sorted(fixed):
        binding=p[np.searchsorted(p['id'],np.uint64(u))]
        assert binding['id']==u
        star=c[(c['v']==u).any(axis=1)]
        owners,counts=np.unique(star['owner'],return_counts=True)
        print(u,'binding',binding['feature'],binding['dim'],'counts',dict(zip(map(int,owners),map(int,counts))),
              'traces',sum(u in edge for edge in traces))
if __name__=='__main__':
    root=Path(sys.argv[1])
    for event,apices in ((1,(266389,317812)),(2,(1841836,261431))):
        print('event',event)
        fname=f'prebl-{event}.bin'
        sig,=[s.split()[0] for s in (root/f'wall-{event}.sha256').read_text().splitlines() if s.endswith('  '+fname)]
        inspect(root/fname,sig,apices)
