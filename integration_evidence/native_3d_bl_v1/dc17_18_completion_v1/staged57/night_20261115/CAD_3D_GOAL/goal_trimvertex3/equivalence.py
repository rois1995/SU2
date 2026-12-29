"""Measure the raw fields of the three pre-BL captures before attributing changes to surface work."""
from pathlib import Path
import numpy as np
from stars import sidecar

assert __debug__
walls,p,c=sidecar(Path('../goal_fresh2/input.bin'))
assert (walls,len(p),len(c))==(77264,219472,1224216)
for case in ('goal_pair2/input.bin','goal_crease1/updated.bin'):
    count,q,d=sidecar(Path('..')/case)
    print(case,count,len(q),len(d))
    assert count==walls
    for a,b in [(p,q),(c,d)]:
        for key in a.dtype.names:
            diff=np.count_nonzero(a[key]!=b[key])
            if key not in ('metric','owner'): assert diff==0,key
            if key=='owner':
                table=np.bincount(6*a[key]+b[key],minlength=36).reshape(6,6)
                print('different owners',diff,'transition',table)
            if key=='metric':
                delta=np.abs(a[key]-b[key])
                scale=np.maximum(abs(a[key]).max(axis=1),abs(b[key]).max(axis=1))
                assert (scale>0).all() and np.isfinite(delta).all()
                error=delta.max(axis=1)/scale
                worst=error.argmax()
                print('different entries',diff,'different nodes',int((error>0).sum()),'max abs',delta.max(),
                      'relative p50 p95 max',np.percentile(error,[50,95,100]),'worst',a['id'][worst],
                      a[key][worst],b[key][worst])
