from stars import sidecar
from pathlib import Path
import numpy as np
_,a,u=sidecar(Path('../goal_elastic2/first/front-outer.bin'))
_,b,v=sidecar(Path('outer.bin'))
assert len(a)==len(b) and len(u)==len(v)
for x,y in ((a,b),(u,v)):
    for key in x.dtype.names:
        z=x[key]!=y[key]
        i=np.flatnonzero(z if z.ndim==1 else z.any(axis=1))
        if not len(i): continue
        print(key,len(i),x["id"][i[:4]],x[key][i[0]],y[key][i[0]],abs(x[key][i]-y[key][i]).max())
_,a,u=sidecar(Path('../goal_elastic2/first/front-protected.bin'))
_,b,v=sidecar(Path('explicit.bin'))
ix=np.searchsorted(a['id'],b['id'])
for k in ('xyz','metric'):
    print("explicit",k,sum(np.any(a[k][ix]!=b[k],axis=1)))
