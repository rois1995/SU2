"""Exhaust exact positive tet incidence on each of the 5- or 6-node M6 mixed disks."""
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
import rim_support as test
import m6_region as mesh
from m6_region import signed, key
from rim_verify import faces, parity


def fills(old, target, selected):
    ids=sorted({v for c in old for v in c})
    assert len(ids)<=6 and set(ids)=={v for f in target for v in f}
    cells=[]
    for c in combinations(ids,4):
        if signed(c):
            cells.append(c if signed(c)>0 else (c[1],c[0],*c[2:]))
    rows={t:i for i,t in enumerate(combinations(ids,3))}
    def incidence(shell):
        rhs = np.zeros(len(rows),dtype=np.int32)
        for f in shell:
            rhs[rows[key(f)]]+=parity(f)
        return rhs
    matrix=np.vstack([incidence(faces(c)) for c in cells])
    assert np.array_equal(incidence(mesh.boundary(old)),sum(incidence(faces(c)) for c in old))
    subsets=(np.arange(2**len(cells),dtype=np.int32)[:,None]>>np.arange(len(cells),dtype=np.int32))&1
    mask=(subsets@matrix==incidence(target)).all(axis=1)
    wall={key(e) for f in target for e in mesh.edges(f)}
    target_volume=sum(signed(f+(ids[0],)) for f in target)
    floor=mesh.prebl_floor(old)
    valid=[]
    for result in subsets[mask]:
        if (result@abs(matrix)).max()>2:
            continue
        plan=[cells[i] for i in np.flatnonzero(result)]
        assert sum(map(signed,plan))==target_volume>0
        new_edges={e for c in plan for e in combinations(sorted(c),2)}-wall
        conflict=any(test.stars[e]-selected for e in new_edges)
        ratio=min(mesh.shape(t) for t in plan)
        print("candidate",plan,"ratio",ratio,"conflict",conflict)
        if ratio>=floor and not conflict:
            valid.append(plan)
    print("summary",len(ids),"nodes",len(subsets),"subsets",mask.sum(),"exact incidence",len(valid),
          "screened, floor",floor)
    return valid


assert __debug__
_,regions,_=test.setup("M6", Path(sys.argv[1]))
controls=0
for tag,_,_,group,loop,selected,old,fixed,base,_ in regions:
    if len(loop)!=4:
        continue
    alt, = [disk for disk in mesh.triangulations(loop) if not group.intersection(map(key,disk))]
    print("case",tag, "old",old,"surface",alt)
    assert set(map(key,alt)).isdisjoint(fixed)
    choices=fills(old,list(fixed.values())+list(alt),selected)
    if tag in {"2777","5171"}:
        assert choices
        controls+=1
assert controls==2
