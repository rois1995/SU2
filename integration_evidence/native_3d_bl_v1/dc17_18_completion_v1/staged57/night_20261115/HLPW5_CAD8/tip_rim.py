"""Necessary chart checks on both sides of one trace cut. This never approves a mesh."""
from itertools import combinations
from pathlib import Path
import csv
import sys
from m6_region import groups, key, ring, edges
from rim_support import count

assert __debug__
wall, proposals, mode = sys.argv[1:]
assert mode in ("write", "check")
cuts = {12466: (8235, 8236), 330521: (25525, 25526), 330444: (25523, 25524)}
xyz, rows = {}, {}
with open(wall) as f:
    for row in csv.DictReader(f):
        if row["spec"] != "5":
            continue
        assert float(row["hausd"]) == .01
        ids = tuple(int(row["v"+str(i)]) for i in range(3))
        rows[key(ids)] = (int(row["tri"]), ids)
        for i, v in enumerate(ids):
            p = tuple(float(row[k+str(i)]) for k in "xyz")
            assert xyz.setdefault(v, p) == p
assert len(rows) == 95
points = {}
for line in Path(proposals).read_text().splitlines():
    a, b, placed, *coords = line.split()
    e = int(a), int(b)
    x = tuple(map(float, coords))
    assert len(x) == 9 and x[:6] == xyz[e[0]] + xyz[e[1]]
    assert e in cuts.values() and e not in points
    points[e] = int(placed), x[6:]

pairs, regions = [], {}
for group in groups(rows):
    tags = {rows[t][0] for t in group}.intersection(cuts)
    if not tags:
        continue
    tag, = tags
    loop = ring({rows[t][1] for t in group})
    e = cuts[tag]
    i, = [j for j, side in enumerate(edges(loop)) if key(side) == e]
    extra = -tag
    assert extra not in xyz
    extended = loop
    if e in points:
        xyz[extra] = points[e][1]
        extended = loop[:i+1] + (extra,) + loop[i+1:]
    sides = [e] + [key((v, extra)) for v in e if e in points]
    regions[tag] = loop, extended, sides
    for t in combinations(extended, 3):
        charts = range(6, 33) if any(set(side) <= set(t) for side in sides) else (32,)
        pairs.extend((t, f) for f in charts)
assert set(regions) == set(cuts) and len(set(pairs)) == len(pairs)
print("queries", len(pairs), "cuts", len(points))
if mode == "write":
    with open("rim.in", "x") as f:
        for i, (t, face) in enumerate(pairs):
            print(i, face, *(x for v in t for x in xyz[v]), file=f)
    sys.exit(0)

values = {}
with open("rim.out") as f:
    for i, line in enumerate(f):
        j, ok, dot, dist = line.split()
        assert int(j) == i and int(ok) in (0, 1)
        values[pairs[i]] = (bool(int(ok)), float(dot), float(dist))
assert len(values) == len(pairs)
for tag, (loop, extended, sides) in sorted(regions.items()):
    print("region", tag, "vertices", len(loop), "original_place", points.get(cuts[tag], (None,))[0])
    for seq in (loop, extended):
        scores = {key(t): values[t, 32] for t in combinations(seq, 3)}
        # Keep the two windings separate. Neither one proves the fluid side.
        paths = [count(seq, {t: d/.01 if ok and sign*dot > .05 else float("inf")
                             for t, (ok, dot, d) in scores.items()}) for sign in (-1, 1)]
        print("  insert", int(seq != loop), "chart32_counts_minus_plus", *paths)
    for side in sides:
        options = [(face, dot, d) for (t, face), (ok, dot, d) in values.items()
                   if ok and set(side) <= set(t) and set(t) <= set(extended)]
        near = [(face, dot) for face, dot, d in options if d <= .01]
        print("  side", side, "trim", len(options), "min_peak", min((d for _, _, d in options), default=None),
              "near", len(near), "negative_faces", sorted({f for f, n in near if n < -.05}),
              "positive_faces", sorted({f for f, n in near if n > .05}))
