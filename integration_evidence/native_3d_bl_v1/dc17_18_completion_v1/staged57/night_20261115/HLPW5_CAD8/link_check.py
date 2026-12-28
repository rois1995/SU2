"""Private test of the existing RemoveEdgePlan connectivity on a captured open ring."""
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import combinations
from pathlib import Path
import numpy as np
from stars import vol6


def links(cells, u, v):
    adjacent = defaultdict(list)
    for tet in cells:
        a, b = sorted(set(tet) - {u, v})
        adjacent[a].append(b)
        adjacent[b].append(a)
    ends = sorted(a for a, near in adjacent.items() if len(near)==1)
    assert len(ends)==2 and len(adjacent)==len(cells)+1
    ring = [ends[0]]
    while ring[-1] != ends[1]:
        a, = set(adjacent[ring[-1]]) - set(ring)
        ring.append(a)
    assert len(ring)==len(adjacent)
    return ring


@lru_cache(None)
def triangulations(ids):
    if len(ids) == 2:
        return ((),)
    return tuple(left + right + ((ids[0], k, ids[-1]),)
                 for i,k in enumerate(ids[1:-1],1)
                 for left in triangulations(ids[:i+1])
                 for right in triangulations(ids[i:]))


def main():
    with Path("aft.dat").open() as f:
        nv, nc, nf, ng, _ = map(int,next(f).split())
        points = {}
        for _ in range(nv):
            row = next(f).split()
            points[int(row[0])] = np.array(row[1:4],dtype=float)
        cells = [tuple(map(int,next(f).split()[1:5])) for _ in range(nc)]
        for _ in range(nf):
            next(f)
        focus = [tuple(map(int,next(f).split())) for _ in range(ng)]
    @lru_cache(None)
    def signed(t):
        return vol6(*(points[i] for i in t))
    @lru_cache(None)
    def ratio(t):
        p = [points[i] for i in t]
        a = max(np.linalg.norm(np.cross(y-x,z-x)) for x,y,z in combinations(p,3))
        d = max(np.linalg.norm(x-y) for x,y in combinations(p,2))
        return float(signed(t))/(a*d)
    for u,v in focus:
        star = [c for c in cells if u in c and v in c]
        if len(star)==2:
            continue
        assert all(signed(c)>0 for c in star)
        ring = links(star,u,v)
        if signed((u,v,ring[0],ring[1]))<0:
            ring.reverse()
        assert all(signed((u,v,i,j))>0 for i,j in zip(ring,ring[1:]))
        outside = {e for c in cells if c not in star for e in combinations(sorted(c),2)}
        shell = [f for i,j in zip(ring,ring[1:]+ring[:1]) for f in [(u,i,j),(v,j,i)]]
        rim = {tuple(sorted(f)) for f in shell}
        shell6 = sum(signed(f+(u,)) for f in shell)
        assert shell6 > 0
        floor = min(1.e-4, min(ratio(c) for c in star))
        print("edge",u,v,"link",ring,"tets",len(star),"min_r",floor,"shell6",float(shell6))
        for apex in ring[1:-1]:
            cone = [f+(apex,) for f in shell if apex not in f]
            assert sum(map(signed,cone))==shell6
            worst = min(cone,key=signed)
            print("apex",apex,"invisible",sum(signed(t)<=0 for t in cone),
                  "worst",worst,"vol6",float(signed(worst)), "min_r",min(map(ratio,cone)))
        counts = Counter()
        for triangles in triangulations(tuple(ring)):
            trial = [t for i,k,j in triangles for t in [(u,i,k,j),(v,k,i,j)]]
            assert sum(map(signed,trial))==shell6
            if min(map(signed,trial))<=0:
                counts["inverted"]+=1
                continue
            if min(map(ratio,trial))<floor:
                counts["small"]+=1
                continue
            faces = Counter(f for t in trial for f in combinations(sorted(t),3))
            assert max(faces.values())==2 and {f for f,n in faces.items() if n==1}==rim
            old = {e for t in star for e in combinations(sorted(t),2)}
            new = {e for t in trial for e in combinations(sorted(t),2)}
            if outside.intersection(new-old):
                counts["existing"]+=1
                continue
            counts["candidate"]+=1
            if counts["candidate"]==1:
                print("possible link",triangles,"new_tets",len(trial),"min_r",min(map(ratio,trial)))
                with open("link.dat","w") as f:
                    print(u,v,len(star),len(trial),file=f)
                    for tet in star+trial:
                        print(*tet,file=f)
        print("enumerated",sum(counts.values()),dict(counts))


if __name__ == "__main__":
    assert __debug__ and len(triangulations(tuple(range(7))))==42
    main()
