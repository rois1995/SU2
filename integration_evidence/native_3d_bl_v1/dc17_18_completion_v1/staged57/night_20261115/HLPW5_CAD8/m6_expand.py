"""Add the unchanged cells of each pinched edge. Keep the candidate geometry and the mixed-support control."""
from collections import Counter
from itertools import combinations
from pathlib import Path
import numpy as np
import m6_region as mesh


def pins(tets):
    uses = Counter(e for f in mesh.boundary(tets) for e in combinations(sorted(f),2))
    return sorted(e for e,count in uses.items() if count != 2)


def rotated(f):
    return min(f,f[1:]+f[:1],f[2:]+f[:2])


n, nodes, cells = mesh.sidecar(Path("prebl.bin"))
assert n == 15833
mesh.point = {}
with open("../proposals.dat") as source, open("proposals.dat","x") as output:
    count = int(next(source))
    assert count == 3
    print(count,file=output)
    for _ in range(count):
        tag, fid, nold, nnew, nr, na = map(int,next(source).split())
        old, fresh, remove, add = [[tuple(map(int,next(source).split())) for _ in range(k)]
                                   for k in (nold,nnew,nr,na)]
        a = {x for c in old for x in c}
        loc = np.searchsorted(nodes["id"],sorted(a))
        assert np.array_equal(nodes["id"][loc],sorted(a))
        mesh.point.update(zip(sorted(a),nodes["xyz"][loc]))
        assert not pins(old)
        edge, = pins(fresh)
        # All cells outside the original replacement must keep their exact ordered vertices.
        star = [tuple(map(int,t)) for t in cells["v"][(cells["v"]==edge[0]).any(1) & (cells["v"]==edge[1]).any(1)]]
        assert all(t in star for t in old if set(edge) <= set(t))
        extra = [c for c in star if c not in old]
        assert extra and not set(extra) & set(fresh)
        ids = sorted({x for t in extra for x in t})
        loc = np.searchsorted(nodes["id"],ids)
        assert np.array_equal(nodes["id"][loc],ids)
        mesh.point.update(zip(ids,nodes["xyz"][loc]))
        expanded, replacement = old+extra, fresh+extra
        assert len(expanded)<=64 and len(replacement)<=128
        assert all(mesh.signed(t)>0 for t in expanded+replacement)
        previous = min(mesh.prebl_floor(old),min(map(mesh.shape,extra)))
        assert min(map(mesh.shape,replacement)) >= previous
        delta = sum(map(mesh.signed,old))-sum(map(mesh.signed,fresh))
        assert delta==sum(map(mesh.signed,expanded))-sum(map(mesh.signed,replacement))
        fixed = {rotated(t) for t in mesh.boundary(expanded) if mesh.key(t) not in remove}
        assert fixed | {rotated(t[::-1]) for t in add} == set(map(rotated,mesh.boundary(replacement)))
        print(tag, "pin", edge, "star", len(star), "extra",len(extra), "old",len(expanded), "fresh",len(replacement),
              "remaining",pins(expanded),pins(replacement),"required",previous)
        assert not pins(expanded) and not pins(replacement)
        print(tag,fid,len(expanded),len(replacement),nr,na,file=output)
        for t in expanded+replacement+remove+add:
            print(*t,file=output)
    assert not source.read().strip()
