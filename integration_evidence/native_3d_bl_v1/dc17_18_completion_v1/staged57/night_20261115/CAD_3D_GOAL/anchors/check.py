"""Compare geometry, CAD differential, directions and height plans before any elasticity."""
import numpy as np
from pathlib import Path
assert __debug__
names="id x y z valid nx ny nz k1 k2 sx sy sz gx gy gz ax ay az p1 p2 miter h0 raw T rows fixed uncapped altitude spec".split()
def read(stem):
    t=Path(stem+'.log').read_text(errors='replace')
    assert t.count("WALL_FRAME matched_fixed=128301 samples=88126 ")==1
    data=np.fromfile(stem+'.bin',dtype='=f8').reshape((128301,len(names)))
    assert np.isfinite(data).all() and len(np.unique(data[:,0]))==len(data)
    assert np.sum(data[:,4])==123710
    print(stem,'range',np.percentile(data[:,22],[0,10,50,90,100]),
          'rows',np.percentile(data[:,25],[0,10,50,90,100]),'T',np.percentile(data[:,24],[0,10,50,90,100]))
    return data

a=read('memory')
b=read('disk')
c=read('repeat')
failed=False
for title,u,v in [('reattachment',a,b),('projection',b,c)]:
    first=np.flatnonzero((u.view('u8')!=v.view('u8')).any(axis=1))
    print(title,'bit differences',len(first),'numeric',np.count_nonzero((u!=v).any(axis=1)))
    for k,name in enumerate(names):
        rows=np.flatnonzero(u[:,k].view('u8')!=v[:,k].view('u8'))
        if rows.size:
            i=rows[0]
            print(name,len(rows),'first ID',int(u[i,0]),'values',u[i,k],v[i,k],'max abs',np.abs(u[:,k]-v[:,k]).max())
    failed|=len(first)>0
assert not failed
