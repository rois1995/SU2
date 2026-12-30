"""Reopen the complete signed initial state at the distributed feasibility boundary."""
import sys
import numpy as np
from pathlib import Path
from projected import apply,check,chords,ratio,reserve
assert __debug__
def load(path):
    with open(path,'rb') as f:
        ver,n,r,first,c=map(int,np.fromfile(f,'<u8',5))
        assert ver==2 and path.stat().st_size==40+80*n+64*r+16*c
        v=np.fromfile(f,dtype=[('id','<u8'),('wall','<u8'),('skin','<u8'),('x','<f8',3),('a','<f8',3),('h','<f8')],count=n)
        rows=np.fromfile(f,dtype=[('id','<u8'),('t','<u8',4),('bl','<u8'),('dual','<f8'),('floor','<f8')],count=r)
        pairs=np.fromfile(f,dtype='<u8',count=c*2).reshape(-1,2)
    assert max(pairs.max(),rows['t'].max())<n and n<2**31
    assert len(np.unique(v['id']))==n and np.all(rows['id'][1:]>rows['id'][:-1])
    assert np.all(v['id'][pairs[:,0]]+1==v['id'][pairs[:,1]])
    assert np.all(v['wall'][pairs[:,0]]==v['wall'][pairs[:,1]])
    return v,rows,first,pairs.astype(np.int32)

def report(v,rows,first,edges,x):
    t=rows['t'].astype(np.int32)
    p=x[t]
    signed=np.linalg.det(p[:,1:]-p[:,:1])
    height=ratio(x,t)
    ratio_bad=(signed<=0)|(height<=rows['floor'])
    # Include tangential separation on all arc chords.
    def delta(p):return p[edges[:,1]]-p[edges[:,0]]
    dot=lambda a,b:np.einsum('ij,ij->i',a,b)
    d=delta(v['x'])
    along=dot(d,delta(x))/dot(d,d)
    print('negative',np.count_nonzero(signed<=0),'clearance',ratio_bad.sum(),'chords',(along<=.5).sum(),
          'min',along.min(),'reversed',(along<=0).sum())
    cover=rows['id']>=first
    kinds=[('outer',(rows['bl']==0)&~cover),('cap',(rows['bl']==0)&cover),('sheet',(rows['bl']==1)&~cover),
           ('strip',(rows['bl']==1)&cover)]
    for name,mask in kinds:
        if not mask.sum(): continue
        bad=mask&ratio_bad
        print(name,mask.sum(),'bad',bad.sum(),'negative',np.count_nonzero(bad&(signed<=0)),
              'mobile distribution',np.bincount((v['h'][t[bad]]>0).sum(axis=1),minlength=5))
    return np.flatnonzero(ratio_bad),np.flatnonzero(along<=.5)

def main(path):
    check()
    chords()
    v,rows,first,edges=load(path)
    x=v['x'].copy()
    a=v['a'].copy()
    h=v['h'].copy()
    t=rows['t'].astype(np.int32)
    print('initial',len(v),len(rows),'first cap',first,'chords',len(edges))
    report(v,rows,first,edges,x)
    trial,ok=apply(x,t,a,h,rows['floor'],edges)
    assert np.array_equal(trial[h==0],x[h==0])
    error=np.abs(((trial-x)*a).sum(axis=1))
    print('max axial error',error.max(),'step',np.max(error[h>0]/h[h>0]))
    bad,arcs=report(v,rows,first,edges,trial)
    vertices=np.unique(np.r_[t[bad].ravel(),edges[arcs].ravel()])
    print('sites',len(vertices),'mobile',np.count_nonzero(h[vertices]),'on skin',v['skin'][vertices].sum())
    # Keep one complete star for each moving degree of freedom in the unresolved cells.
    active=vertices[h[vertices]>0]
    incident=np.flatnonzero(np.isin(t,active).any(axis=1))
    ridge=np.flatnonzero(np.isin(edges,active).any(axis=1))
    print('incident',len(incident),'ridge',len(ridge),'still admissible',ok)
    if len(vertices):
        print('bbox',x[vertices].min(axis=0),x[vertices].max(axis=0))
        for i in bad[:3]:
            print('tet',rows['id'][i],t[i],v['id'][t[i]],v['wall'][t[i]],h[t[i]])
    np.savez('residual.npz',p=trial,bad=bad,arcs=arcs,sites=vertices,incident=incident,ridge=ridge)
if __name__=='__main__':main(Path(sys.argv[1]))
