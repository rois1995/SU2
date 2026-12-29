"""Find admissible edge orders on incident original tetrahedra without changing the configured floor."""
from pathlib import Path
import hashlib

source=Path("strip.py").read_bytes()
assert __debug__ and hashlib.sha256(source).hexdigest()=="c4846484f6da88c1944c025a900b98003341bf9c9f4b3d7024790b546830edc1"
exec(compile(source.decode().split("def report(")[0],"strip.py","exec"))
from collections import Counter
import heapq


def euclidean(tet):
    p=[xyz[v] for v in tet]
    area=max(np.linalg.norm(np.cross(b-a,c-a)) for a,b,c in combinations(p,3))
    length=max(np.linalg.norm(b-a) for a,b in combinations(p,2))
    return float(vol6(*p))/(area*length)


assert len(active)==430
focus=(8240,25525)
wanted={e:np.linalg.norm(feet[e]-(xyz[e[0]]+xyz[e[1]])/2)/wall[incident[e][0],-1] for e in active}
links={e:set() for e in active}
before=Counter()
patterns=Counter()
obstructed=set()
for c in bulk:
    verts=list(map(int,c["v"]))
    cuts=[key(pair) for pair in combinations(verts,2) if key(pair) in active]
    assert cuts
    floor=min(.004,euclidean(verts))
    options=[]
    for order in permutations(cuts):
        worst=min(euclidean(sub) for j in range(len(order)) for sub in split(verts,order[:j+1]))
        if focus in cuts: print("tip",c["id"],verts,"order",order,"required",floor,"least",worst)
        if worst>=floor: options.append(order)
    patterns[len(cuts),len(options)]+=1
    if not options:
        obstructed.update(cuts)
        continue
    for a,b in permutations(cuts,2):
        if all(o.index(a)<o.index(b) for o in options) and b not in links[a]:
            links[a].add(b)
            before[b]+=1
heap=[(-wanted[e],e) for e in active if not before[e]]
heapq.heapify(heap)
sequence=[]
while heap:
    _,e=heapq.heappop(heap)
    sequence.append(e)
    for nxt in sorted(links[e]):
        before[nxt]-=1
        if not before[nxt]: heapq.heappush(heap,(-wanted[nxt],nxt))
print("patterns",patterns,"mandatory",[(e,o) for e,o in links.items() if o],"unreachable",sorted(obstructed))
print("topological order",len(sequence),"of",len(active))

def replay(order):
    mesh=[list(map(int,c["v"])) for c in bulk]
    bad,passed=[],0
    for e in order:
        touched=[i for i,t in enumerate(mesh) if e[0] in t and e[1] in t]
        assert touched
        req=min(.004,min(euclidean(mesh[i]) for i in touched))
        fresh=[split(mesh[i],[e]) for i in touched]
        least=min(euclidean(t) for pair in fresh for t in pair)
        if least<req:
            bad.append((e,req,least))
            continue
        for i,(a,b) in zip(touched,fresh):
            mesh[i]=a
            mesh.append(b)
        passed+=1
    print("replay",passed,"failures",bad)

replay(sorted(active,key=lambda e:(-wanted[e],e)))
replay(sequence)
