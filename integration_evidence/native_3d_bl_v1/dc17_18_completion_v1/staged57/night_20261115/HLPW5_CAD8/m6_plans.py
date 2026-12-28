"""Materialize the three M6 candidates, including the neighbors that acquire a wall."""
from pathlib import Path
import numpy as np
from m6_region import boundary, key, signed, shape, triangulations, prebl_floor
import rim_support as previous
import rim_volume as volume

queries, regions, physical = previous.setup("M6", "prebl.bin")
with open("M6-support.in", "x") as stream:
    for i, row in enumerate(queries):
        print(i, *row, file=stream)
with open("M6-support.out") as stream:
    data = {int(i):(int(ok),float(dot),float(d)) for i,ok,dot,d in map(str.split,stream)}
assert len(data)==len(queries)==42
cells, stars = previous.cells, previous.stars
plans = {}
for tag, fid, tol, group, loop, selected, old, fixed, base, asks in regions:
    for tris in triangulations(loop):
        if any(base[key(f)] > 1 for f in tris):
            continue
        tests = [data[asks[key(f)]] for f in tris]
        if not any(all(ok and s*dot > .05 and d <= tol for ok,dot,d in tests) for s in (1,-1)):
            continue
        new = []
        outcome = volume.check(tris, fixed, selected, old, stars, physical, cells, new)
        if outcome != "all_exposed" and not outcome.startswith("exposed="):
            continue
        assert tag not in plans
        exposed = set(map(key,tris)) & fixed.keys()
        neighbors = set()
        for a,b,c in exposed:
            neighbor, = [j for j in stars[a,b]-selected if c in cells["v"][j]]
            neighbors.add(neighbor)
        retained = [tuple(map(int,cells["v"][i])) for i in sorted(neighbors)]
        initial, after = old+retained, new+retained
        assert 0 < len(initial) <= 64 and 0 < len(after) <= 128 and exposed
        ids = sorted({v for cell in initial for v in cell})
        pos = np.searchsorted(volume.nodes["id"],ids)
        assert np.array_equal(volume.nodes["id"][pos],ids)
        previous.mesh.point.update(zip(ids,volume.nodes["xyz"][pos]))
        assert all(signed(t)>0 for t in initial+after)
        assert min(map(shape,after)) >= prebl_floor(initial)
        before_skin, after_skin = boundary(initial), boundary(after)
        assert {key(f) for f in before_skin if key(f) in group} == group
        # boundary() places the smallest or largest ID first, the rim triangulator starts at the split.
        def oriented(f):
            return min(f, f[1:]+f[:1], f[2:]+f[:2])
        unchanged = {oriented(f) for f in before_skin if key(f) not in group}
        assert unchanged.isdisjoint(map(oriented,tris))
        assert unchanged | set(map(oriented,tris)) == set(map(oriented,after_skin))
        assert sum(map(signed,after)) == sum(signed(t+(min(ids),)) for t in after_skin)
        print(tag, "target", fid, "exposed", len(exposed), "retained",len(retained),
              "cells",len(initial),len(after),"min_ratio",min(map(shape,after)))
        # SU2's oriented wall winding is opposite the direction toward the incident apex.
        plans[tag] = fid, initial, after, sorted(group), [f[::-1] for f in tris]
assert set(plans) == {"8173", "11329", "12982"}
with Path("proposals.dat").open("x") as stream:
    print(len(plans),file=stream)
    for tag,(fid,initial,after,remove,faces) in sorted(plans.items()):
        print(tag,fid,len(initial),len(after),len(remove),len(faces),file=stream)
        for t in initial+after+remove+faces:
            print(*t,file=stream)
