"""Materialize screened disks, including the neighbors that acquire a wall."""
from pathlib import Path
import sys
import numpy as np
from m6_region import boundary, key, signed, shape, triangulations, prebl_floor
import rim_support as previous
import rim_volume as volume

assert sys.argv[1:] in ([],["--aft"])
aft = bool(sys.argv[1:])
case = "HLPW5" if aft else "M6"
queries, regions, physical = previous.setup(case, "prebl.bin")
with open(case+"-support.in", "x") as stream:
    for i, row in enumerate(queries):
        print(i, *row, file=stream)
with open(case+"-support.out") as stream:
    data = {int(i):(int(ok),float(dot),float(d)) for i,ok,dot,d in map(str.split,stream)}
assert len(data)==len(queries)==(756 if aft else 42)
cells, stars = previous.cells, previous.stars
plans = {}
for tag, fid, tol, group, loop, selected, old, fixed, base, asks in regions:
    if aft and tag not in ("1067","306736"):
        continue
    choices = []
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
        exposed = set(map(key,tris)) & fixed.keys()
        neighbors = set()
        for a,b,c in exposed:
            neighbor, = [j for j in stars[a,b]-selected if c in cells["v"][j]]
            neighbors.add(neighbor)
        retained = [tuple(map(int,cells["v"][i])) for i in sorted(neighbors)]
        initial, after = old+retained, new+retained
        assert 0 < len(initial) <= 64 and 0 < len(after) <= 128 and (aft or exposed)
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
        # SU2's oriented wall winding is opposite the direction toward the incident apex.
        score = max(base[key(f)] for f in tris), previous.mesh.turn(tris,group)
        choices.append((score,(fid,initial,after,sorted(group),[f[::-1] for f in tris]),len(exposed),len(retained)))
    if choices:
        score,plan,exposed,retained = min(choices)
        assert len(choices) == ({"1067":16,"306736":2}[tag] if aft else 1)
        print(tag, "target", fid, "exposed",exposed, "retained",retained,
              "cells", len(plan[1]), len(plan[2]), "min_ratio",min(map(shape,plan[2])),
              "choices",len(choices),"ratio",score[0],"turn",score[1])
        plans[tag] = plan
assert set(plans) == ({"1067","306736"} if aft else {"8173","11329","12982"})
with Path("proposals.dat").open("x") as stream:
    print(len(plans),file=stream)
    for tag,(fid,initial,after,remove,faces) in sorted(plans.items()):
        print(tag,fid,len(initial),len(after),len(remove),len(faces),file=stream)
        for t in initial+after+remove+faces:
            print(*t,file=stream)
