"""Check an oriented closed patch around a stationary vertex on an anisotropic BL."""
from advance import Cavity,boundary,Ineligible
from stars_at_end import neighbour,measures
import numpy as np
assert __debug__

def ring(heights):
    g=1.2
    m=heights[0]
    col=np.zeros((5,22))
    col[:,10]=col[:,20]=1.
    col[:,13]=heights
    col[:,21]=g
    col[:,1]=[v*100+k for v,k in enumerate(heights)]
    stop=np.zeros((len(col),3))
    def depth(k):
        return (g**k-1)/(g-1)
    stop[:,1]=[depth(k) for k in heights]
    points=[(0,0),(2,0),(0,2),(-2,0),(0,-2)]
    top=(0,0,depth(max(heights))+1.)
    def position(idx):
        if idx==700:return top
        return (*points[idx//100],depth(idx%100))
    panels=np.array([(0,j,j%4+1) for j in range(1,5)])
    cells=[]
    def add(f,k,t,x):
        r=np.zeros(1,dtype=neighbour)
        r['id']=len(cells)+1
        r['v']=[t]
        r['p']=[[position(v) for v in t]]
        r['corner']=[x]
        r['panel']=f
        r['station']=[[v%100 for v in t]]
        r['k']=k
        r['tensor']=[.25,0,0,.25,0,1/g**(2*(k-1)) if k else .25]
        cells.append(r)
    for f,(_,b,c) in enumerate(panels):
        face=[m,100*b+min(m,heights[b]),100*c+min(m,heights[c])]
        for k in range(m+1,max(heights[b],heights[c])+1):
            for j in sorted((1,2),key=lambda j:panels[f,j]):
                v=panels[f,j]
                if k>heights[v]:continue
                add(f,k,face+[100*v+k],[0,1,2,j])
                face[j]=100*v+k
        add(0,0,face+[700],[0]*4)
    rows=np.concatenate(cells)
    def create(r,levels=None):
        return Cavity(r,0,col,stop,range(4),panels,measures(r["p"],r["tensor"]),levels)
    cavity=create(rows)
    for reverse in [True,False]:
        stats=cavity.test(reverse)
        assert all(q[6]>0 and q[7]>0 for q in stats)
        assert stats[1][0]>cavity.orig[1][0]
    for start in range(heights[0]+1,max(heights)):
        for rev in (False,True):create(rows,(start,)).test(rev)
    for altered,reason in [(rows[1:],'slab_size'),(rows.copy(),'physical')]:
        if reason=='physical':altered['trace']=1
        try:create(altered)
        except Ineligible as error:assert str(error)==reason,(error,reason)
        else:raise AssertionError
    print('closed patch',heights,cavity.orig[0][0],stats[0][0])
if __name__=='__main__':
    ring([1,4,4,4,4])
    ring([1,4,2,3,1])
    ring([2,4,1,5,4])
