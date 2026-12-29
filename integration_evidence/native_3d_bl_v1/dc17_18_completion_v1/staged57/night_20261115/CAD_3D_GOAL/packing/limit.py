"""Trace the binding thickness estimates on stars at the worst measured interfaces."""
from pathlib import Path
import math
import sys
import re
import numpy as np
assert __debug__
home=Path(sys.argv[1])
source=(Path(__file__).with_name("check_span.py")).read_text()
exec(source[source.index('def data('):source.index('def endpoint_lengths')])
xyz=table[:,:3]
T=table[:,9]
H=T.max()
n=np.cross(xyz[initial[:,1]]-xyz[initial[:,0]],xyz[initial[:,2]]-xyz[initial[:,0]])
n/=np.linalg.norm(n,axis=1)[:,None]
pair=np.stack((initial,np.roll(initial,-1,axis=1)),axis=2)
edges,idx,count=np.unique(np.sort(pair.reshape(-1,2),axis=1),axis=0,return_inverse=True,return_counts=True)
idx=np.argsort(idx.ravel())
p=(count.cumsum()-count)[count==2]
left,right=idx[p]//3,idx[p+1]//3
co=np.einsum("ni,ni->n",n[left],n[right])
sharp=co<.5
e=edges[count==2][sharp]
co=np.clip(co[sharp],-1.,1.)
opposite=initial[right[sharp],(idx[p+1][sharp]+2)%3]
concave=np.einsum("ni,ni->n",xyz[opposite]-xyz[e[:,0]],n[left[sharp]])>0
tan=np.tan(.5*np.maximum(.05,np.pi-np.arccos(co)))
factor=np.full(nv,np.inf)
for end in e[concave].T: np.minimum.at(factor,end,tan[concave])
kinds=np.zeros(nv,dtype=int)
kinds[e]=1
kinds[e[concave]]=2
print("sharp, concave",len(e),sum(concave))
if home.name=="hlp":
    cols=np.loadtxt(home.parent.parent/"goal_frame1/hlp/frames.csv",delimiter=",",skiprows=1,usecols=(0,1,10,11))
    assert np.array_equal(cols[:,0],ids) and np.array_equal(cols[:,3],T)
    print("different crease classifications",sum(kinds!=cols[:,1]))
    assert np.array_equal(kinds,cols[:,1])
def describe(v):
    incident=edges[(edges==v).any(axis=1)]
    other=incident.sum(axis=1)-v
    L=np.linalg.norm(xyz[other]-xyz[v],axis=1)
    i=L.argmin()
    iso=max(.1*H,1.5*L[i]/max(.05,table[v,8]-1))
    u=np.argmin(T[other]+.40*L)
    print("id",ids[v],"kind",kinds[v],"T",T[v],"shortest to",ids[other[i]],L[i],"cap",iso,"slope from",ids[other[u]],T[other[u]]+.40*L[u])
    if kinds[v]!=2:
        for i in np.flatnonzero(kinds[other]==2):
            lim=.80*L[i]*factor[other[i]]
            print("  concave neighbour",ids[other[i]],"angle deg",math.degrees(2*math.atan(factor[other[i]])),"distance",L[i],"cap",lim)
            if L[i]==min(L) and abs(T[v]-lim)<=1.e-12*H: return "corner"
    if abs(T[v]-iso)<=1.e-12*H: return "edge"
    if abs(T[v]-T[other[u]]-.40*L[u])<=1.e-12*H: return "slope"
    if kinds[v]==2 and abs(T[v]-.1*H)<=1.e-12*H: return "crease"
    return "unresolved"

records=Path(sys.argv[2]).read_text()
keys=np.unique([[int(i),int(j)] for i,j in re.findall(r"^side \[(\d+), (\d+)\]",records,re.M)])
assert len(keys)>=2
for key in keys:
    v,=np.flatnonzero(ids==key)
    print("active",describe(v))
