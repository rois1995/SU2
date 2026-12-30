"""Find conforming orders on the incident triangles without moving their proposed sites."""
from collections import Counter
import csv
from itertools import combinations,groupby,permutations
from pathlib import Path
import numpy as np
from obstructions import exact,passes
assert __debug__

def can_advance(x,faces,seen,v):
    return all(passes(x,[(u,u in seen) for u in t]+[(v,True)]) for t in faces if v in t)

def schedule(x,faces,free,fixed):
    # A prefix is characterized by the moved corners and the number of
    # untouched-order neighbours already advanced. At most 8*(n+1) states.
    states={frozenset():()}
    while states:
        other={}
        for seen,path in states.items():
            n=len(seen-set(free))
            if len(seen)==len(free)+len(fixed):return path
            for v in free+fixed[n:n+1]:
                if v in seen or seen|{v} in other:continue
                if can_advance(x,faces,seen,v):other[seen|{v}]=path+(v,)
        states=other
    return None

def assess(group,tri,stop):
    k,retry,seed=map(int,group[0][:3])
    faces={}
    nodes={}
    for row in group:
        assert len(row)==19
        f,v=map(int,row[3:5])
        faces.setdefault(f,[]).append(v)
        assert nodes.setdefault(v,row[5:])==row[5:]
    assert all(t==tri[f].tolist() for f,t in faces.items())
    active=sorted((v for v,a in nodes.items() if int(a[0])),key=lambda v:(float(nodes[v][2]),int(nodes[v][1])))
    slots=tuple(v for v in active if v in faces[seed])
    assert slots and all(stop[v]==3 for v in slots)
    fixed=tuple(v for v in active if v not in slots)
    x=exact({(v,i):r[5+3*i:8+3*i] for v,r in nodes.items() for i in range(2)})
    def original(t):
        return all(can_advance(x,[t],set(active[:j]),v) for j,v in enumerate(active) if v in t)
    assert not original(faces[seed])
    for n in range(len(slots),-1,-1):
        for take in combinations(slots,n):
            order=schedule(x,faces.values(),take,fixed)
            if order is not None:
                assert all(can_advance(x,faces.values(),set(order[:i]),v) for i,v in enumerate(order))
                assert set(order)==set(take+fixed)
                return k,retry,seed,slots,n,tuple(active),order,len(faces),sum(not original(t) for t in faces.values())
    return k,retry,seed,slots,-1,tuple(active),(),len(faces),sum(not original(t) for t in faces.values())

def main():
    tri=np.loadtxt('triangles.csv',delimiter=',',dtype=int)
    stop=np.loadtxt('stopping-1.csv',delimiter=',',skiprows=1,usecols=0,dtype=int,ndmin=1)
    votes=set()
    counts=Counter()
    with Path('slabs.csv').open() as f,Path('schedules.csv').open('w',newline='') as h:
        out=csv.writer(h,lineterminator='\n')
        out.writerow('layer retry panel stopped kept original alternative panels invalid'.split())
        for _,rows in groupby(csv.reader(f),lambda r:r[:3]):
            k,r,f,slots,n,active,order,total,bad=assess(list(rows),tri,stop)
            assert votes.isdisjoint(slots)
            votes.update(slots)
            counts[len(slots),n]+=1
            def join(sequence):return ' '.join(map(str,sequence))
            out.writerow([k,r,f,join(slots),n,join(active),join(order),total,bad])
    assert votes==set(np.flatnonzero(stop==3))
    print('Actual layer stops',len(votes),'individual alternatives',sum(max(0,n)*c for (_,n),c in counts.items()),sorted(counts.items()))

def test():
    # A lateral diagonal reverses one tetrahedron. Its opposite is valid.
    bot=[(0,0,0),(1,0,0),(0,1,0),(1,-1,0)]
    top=[(1.4,0,1),(1.,0,.5),(0,1,1),(1,-1,1)]
    faces=[[0,1,2],[1,0,3]]
    x=exact({(v,i):s[v] for i,s in enumerate([bot,top]) for v in range(4)})
    assert schedule(x,faces,(0,1),())==(1,0)
    assert schedule(x,faces,(),(0,1)) is None
    sample=[[2,0,0,i,v,int(v<2),v,1,0,1,*bot[v],*top[v],0,0,1] for i,t in enumerate(faces) for v in t]
    assert assess(sample,np.array(faces),[3,3,1,1])[4:7]==(2,(0,1),(1,0))
    for apex in [top[1],(0,0,0),(2,0,-1),bot[1]]:
        top[1]=apex
        x=exact({(v,i):s[v] for i,s in enumerate([bot,top]) for v in range(4)})
        for n in range(4):
            for free in combinations((0,1,2),n):
                for fixed in [(3,),(),tuple(v for v in (1,3) if v not in free)]:
                    choices={p for p in permutations(free+fixed) if tuple(v for v in p if v in fixed)==fixed
                             and all(can_advance(x,faces,set(p[:j]),v) for j,v in enumerate(p))}
                    assert schedule(x,faces,free,fixed) in (choices or {None})
    assert schedule(x,faces,(0,1),()) is None
    print('Incident order agrees with exhaustive permutations, including degenerate and inverted trials.')

if __name__=='__main__':
    test()
    main()
