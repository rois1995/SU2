"""Exact sign test for edge removal in the joint BL and volume stars, retaining their interface."""
from collections import defaultdict
from pathlib import Path
import csv
import subprocess
import sys
import numpy as np
from bridges import select
from stars_at_end import load
from regions import a,b,edge_ids
from obstructions import exact,passes
assert __debug__

def scores(left,right,order,p,m,closed):
    # Return bits for positivity, new diagonals in at least one pair of endpoint tensors, and in every pair.
    n=len(order)
    if n<3:return 0
    limits={}
    def diagonal(i,j):
        if j==i+1 or (closed and i==0 and j==n-1):return 7
        if (i,j) in limits:return limits[i,j]
        x,y=order[i],order[j]
        dx,dy,dz=(p[x]-p[y])
        def lengths(k):
            return [(u*dx*dx+v*dy*dy+w*dz*dz+2*(r*dx*dy+s*dx*dz+t*dy*dz))**.5
                    for u,r,s,v,t,w in m[k]]
        lo,hi=lengths(x),lengths(y)
        values=sorted((2./3)*(u+v-u*v/(u+v)) for u in lo for v in hi)
        assert values[0]>0
        limits[i,j]=1+2*int(values[0]<=1.8)+4*int(values[-1]<=1.8)
        return limits[i,j]
    q=exact({v:p[v] for v in (*order,left,right)})
    cells={(j,j+1):7 for j in range(n-1)}
    for width in range(2,n):
        for i in range(n-width):
            j=i+width
            f=diagonal(i,j)
            best=0
            for k in range(i+1,j):
                grade=cells[i,k]&cells[k,j]&f
                if grade<=best:continue
                x,y,z=order[i],order[k],order[j]
                if passes(q,(left,x,y,z)) and passes(q,(right,x,z,y)):
                    best=grade
            cells[i,j]=best
    return cells[0,n-1]

def evaluate(rows,u,v):
    nxt={}
    p={}
    types={}
    by_side=[defaultdict(list),defaultdict(list)]
    for row in rows:
        t=row['v'].tolist()
        ij=[t.index(u),t.index(v)]
        a,b=[j for j in range(4) if j not in ij]
        if (ij[0]+ij[1]-1+int(ij[0]>ij[1]))%2:a,b=b,a
        x,y=t[a],t[b]
        assert x not in nxt
        nxt[x]=y
        types[x]=int(row['k']>0)
        for j in [a,b]:
            w=t[j]
            by_side[types[x]][w].append(row['tensor'][j])
        for j,w in enumerate(t):
            if w in p:assert (p[w]==row['p'][j]).all()
            else:p[w]=row['p'][j]
    if set(nxt)!=set(nxt.values()):
        assert (rows['trace']!=0).any()
        return 'open',0,0
    ring=[min(nxt)]
    while nxt[ring[-1]]!=ring[0]:
        assert len(ring)<len(rows)
        ring.append(nxt[ring[-1]])
    assert len(ring)==len(rows)
    q=exact(p)
    assert all(passes(q,(u,v,x,nxt[x])) for x in ring)
    split=[i for i,w in enumerate(ring) if types[w]!=types[ring[i-1]]]
    if not split:
        value=scores(u,v,ring,p,by_side[types[ring[0]]],True)
        return 'single',int(value>0),value
    both={w:by_side[0][w]+by_side[1][w] for w in ring}
    free=int(scores(u,v,ring,p,both,True)>0)
    if len(split)!=2:return 'multiple',free,0
    i,j=split
    x=scores(u,v,ring[i:j+1],p,by_side[types[ring[i]]],False)
    y=scores(u,v,ring[j:]+ring[:i+1],p,by_side[types[ring[j]]],False)
    assert not (x&y) or free
    return 'joint',free,x&y

def check():
    p={i:np.array(x,dtype=float) for i,x in enumerate([(0,0,-1),(0,0,1),(1,0,0),(0,1,0),(-1,0,0),(0,-1,0)])}
    m={i:[[1,0,0,1,0,1]] for i in p}
    assert scores(0,1,[2,3,4,5],p,m,True)==1
    assert scores(1,0,[2,3,4,5],p,m,True)==0
    for i in p:m[i].append([.5,0,0,.5,0,.5])
    assert scores(0,1,[2,3,4,5],p,m,True)==3
    for i in p:m[i].pop(0)
    assert scores(0,1,[2,3,4,5],p,m,True)==7
    assert scores(0,1,[2,3],p,m,False)==0

def trial(path,k,out):
    subprocess.run(['sha256sum','--quiet','-c',f'event-{k}.sha256'],check=True,cwd=path)
    stars,bad=load(path,k)
    i,j,lo,hi,key,count=select(bad)
    links=edge_ids(stars['v']).ravel()
    order=np.argsort(links)
    start=np.searchsorted(links,key,sorter=order)
    end=np.searchsorted(links,key,sorter=order,side='right')
    assert np.all(end-start>=count)
    cases=defaultdict(list)
    for x,y,z,t,l,h in zip(i,j,start,end,lo,hi):
        u,v=int(bad['v'][x,l]),int(bad['v'][x,h])
        kind,free,value=evaluate(stars[order[z:t]//6],u,v)
        for cutoff in (1.8,4.):
            if bad['L'][x,y]<=cutoff:continue
            for label in ('all',kind):
                cases[cutoff,label].append([int(t-z),free,bool(value),bool(value&2),bool(value&4)])
    for (limit,kind),rows in sorted(cases.items()):
        r=np.array(rows)
        out.writerow([k,limit,kind,len(r),r[:,0].max(),int((r[:,0]>7).sum()),*r[:,1:].sum(axis=0)])

if __name__=='__main__':
    check()
    if len(sys.argv)>1:
        with open(sys.argv[2],'w') as stream:
            out=csv.writer(stream,lineterminator='\n')
            out.writerow('event cutoff ring total max_degree over7 free interface optimistic every'.split())
            for k in (1,2):trial(Path(sys.argv[1]),k,out)
