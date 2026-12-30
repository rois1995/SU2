"""Check the unit-triangle pullback on ordered disks touching the rank-zero refusals."""
from collections import defaultdict
from fractions import Fraction
from itertools import combinations
from pathlib import Path
import numpy as np
import sys
from stars import sidecar
assert __debug__
g=Path(sys.argv[1])
root=g/'checkpoints'
nw,nodes,_=sidecar(root/'goal_traceends2/prebl.bin')
assert nw==168649
def load(path,*cols):
    return np.loadtxt(path,delimiter=',',usecols=cols,dtype=np.int64,skiprows=int(path.name=='columns.csv'))
wall=load(root/'goal_integral2/columns.csv',0)
t=wall[load(root/'goal_integral2/triangles.csv',0,1,2)]
centers=set(load(g/'goal_foot1/hlp/foot-0-0.csv',1,2,3).ravel())
stars=defaultdict(dict)
for i in range(3):
    for v,a,b in t[np.isin(t[:,i],list(centers))][:,[i,(i+2)%3,(i+1)%3]]:
        assert a not in stars[v]
        stars[v][a]=b
assert set(stars)==centers
options=[]
for v,s in sorted(stars.items()):
    if len(s)>14 or set(s)!=set(s.values()):continue
    a=min(s)
    ring=[a]
    while s[ring[-1]]!=a:
        ring.append(s[ring[-1]])
        assert len(ring)<=len(s)
    assert len(ring)==len(s)
    for u,b,c in combinations(ring,3):
        options.extend(((v,u,b,c),(v,u,c,b)))
options=np.array(options)
p=np.searchsorted(nodes['id'],options[:,1:])
assert np.array_equal(options[:,1:],nodes['id'][p])
x=nodes['xyz'][p]
a,b,c=np.moveaxis(x,1,0)
e,f=b-a,c-a
m=nodes['metric'][p]
def dot(u,w):
    a,b,c=np.moveaxis(u,1,0)[:,:,None]
    x,y,z=np.moveaxis(w,1,0)[:,:,None]
    xx,xy,xz,yy,yz,zz=np.moveaxis(m,2,0)
    return a*(xx*x+xy*y+xz*z)+b*(xy*x+yy*y+yz*z)+c*(xz*x+yz*y+zz*z)

def failures(e,f):
    xx,xy,yy=dot(e,e),dot(e,f),dot(f,f)
    passed=np.all(xx*yy>xy*xy,axis=1)
    result=[]
    print('passed individual diagonals',passed.sum())
    for slot in range(3):
        tri=[.25*(a[:,0]+a[:,1]+a[:,2]+a[:,slot]) for a in (xx,xy,yy)]
        A,B,C=tri
        candidates=np.flatnonzero(passed&(A*C-B*B<=np.sqrt(np.finfo(float).eps)*A*C))
        for i in candidates:
            a,b,c=map(lambda z: Fraction(float(z[i])),tri)
            d=a*c-b*b
            if d<=0:
                result.append((i,slot))
                if len(result)<=3:
                    print('loss',options[i],slot,'Gram',*[float(z) for z in (a,b,c)],'exact det',float(d))
                    print('xyz',*[r.tolist() for r in x[i]])
    return result
print('centers',len(centers),'ordered triangles',len(options))
before=failures(e,f)
print('total indefinite mean',len(before))
assert before
area=np.cross(e,f)
length=np.linalg.norm(area,axis=1)
good=length>1.e-30
axis=e/np.linalg.norm(e,axis=1)[:,None]
normal=area/np.where(good,length,1.)[:,None]
other=np.cross(normal,axis)
print('degenerate excluded by CADUnitNormal',sum(~good))
assert not failures(axis,other)
assert np.all(np.linalg.eigvalsh(m[:,:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3))>0)
print('all parent metrics positive')
