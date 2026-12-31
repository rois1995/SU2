"""Decompose the maximum recorded length per bridge into two independent diagnostics."""
import subprocess
import numpy as np
from pathlib import Path
from stars_at_end import dtype,neighbour
from bridges import select
def check(e):
    p=Path('goal_iges5')
    subprocess.run(['sha256sum','--quiet','-c',f'event-{e}.sha256'],cwd=p,check=True)
    d=np.concatenate([np.fromfile(p/f'failed-{e}-{r}.bin',dtype) for r in range(6)])
    ss=np.concatenate([np.fromfile(p/f'neighbours-{e}-{r}.bin',neighbour) for r in range(6)])
    c=np.loadtxt(p/f'columns-{e}.csv',delimiter=',',skiprows=1)
    tri=np.loadtxt(p/f'triangles-{e}.csv',delimiter=',',dtype=int)
    i,j,l,h,key,n=select(d)
    top=ss[np.argsort(ss['id'])[np.searchsorted(np.sort(ss['id']),d['id'][i])]]
    assert np.array_equal(top['v'],d['v'][i])
    pair=np.column_stack((l,h))
    x=np.arange(len(i))[:,None]
    v=tri[top['panel'][:,None],(top['corner'][x,pair]&127)%3]
    w=c[v]
    length=d['L'][i,j]
    tangent=d['tangent'][i,j]
    normal=d['normal'][i,j]
    wall=w[:,1,2:5]-w[:,0,2:5]
    gap=d['station'][i,h].astype(int)-d['station'][i,l]
    u=top['normal']
    proj=lambda y:np.abs(np.einsum('ij,ij->i',u,y))
    ds=top['p'][np.arange(len(i)),h]-top['p'][np.arange(len(i)),l]
    scale=1/top['step'][x,pair].mean(axis=1)
    assert np.allclose(proj(ds)*scale,normal,rtol=1.e-12)
    assert len(np.unique(key))==len(key)
    print(e,len(i),np.round(np.quantile(c[:,10],[0,.5,1]),9))
    for label,y in [('L',length),('dt',tangent),('dn',normal),('wall',proj(wall)*scale),('dd',proj(ds-wall)*scale),('wT',w[:,1,12]/w[:,0,12]),('h0',w[:,1,10]/w[:,0,10]),('align',np.einsum('ij,ij->i',w[:,0,17:20],w[:,1,17:20])),('gap',gap)]:
        print(label, np.round(np.quantile(y[length>4],[0,.1,.5,.9,1]),3),np.sum((y>1.8)&(length>4)))
assert __debug__
check(1)
check(2)
