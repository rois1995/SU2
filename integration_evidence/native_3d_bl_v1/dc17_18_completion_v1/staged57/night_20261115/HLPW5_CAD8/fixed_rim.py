"""Optimistic test of fixed-boundary retriangulation, using production point samples only."""
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import combinations
import csv
from pathlib import Path
import sys
import numpy as np
from m6_region import groups, key, sidecar, triangulations


def circle(patch):
    sides = Counter(e for f in patch for e in combinations(f, 2))
    assert max(sides.values()) == 2
    adj = defaultdict(list)
    for (a,b), count in sides.items():
        if count == 1:
            adj[a].append(b)
            adj[b].append(a)
    assert len(adj) == len({v for t in patch for v in t}) == len(patch)+2
    assert all(len(n) == 2 for n in adj.values())
    loop = [min(adj)]
    loop.append(min(adj[loop[0]]))
    while len(loop) < len(adj):
        v, = set(adj[loop[-1]]) - set(loop)
        loop.append(v)
    assert loop[0] in adj[loop[-1]]
    return tuple(loop)


def minimum(loop, distances):
    def error(t):
        return distances[key(t)]

    @lru_cache(None)
    def solve(i, j):
        if j == i+1:
            return 0., ()
        choices = []
        for m in range(i+1, j):
            left, a = solve(i, m)
            right, b = solve(m, j)
            triangle = (loop[i],loop[m],loop[j])
            choices.append((max(left, right, error(triangle)), a+b+(triangle,)))
        return min(choices)

    value, faces = solve(0, len(loop)-1)
    assert len(faces) == len(loop)-2 and max(map(error, faces)) == value
    if len(loop) <= 6:
        assert value == min(max(map(error, ts)) for ts in triangulations(loop))
    return value, faces


if __name__ == "__main__":
    with open(sys.argv[1]) as f:
        rows = {key((r["a"],r["b"],r["c"])):r for r in csv.DictReader(f)}
    assert len(rows) == 405
    severity = lambda t: float(rows[t]["ratio"])
    regions = [g for g in groups(rows) if max(map(severity, g)) > 10]
    assert len(regions) == 8 and sum(severity(t)>10 for g in regions for t in g) == 33
    assert sorted(map(len, regions)) == [8,10,10,11,12,14,23,30]
    print("regions",len(regions),"defects",sum(map(len,regions)))
    trials = {}
    for g in regions:
        tol, = {float(rows[t]["tol"]) for t in g}
        spec, = {int(rows[t]["marker"]) for t in g}
        for t in combinations(sorted(circle(g)),3):
            assert trials.setdefault(t,(spec,tol)) == (spec,tol)
    labels = sorted(trials)
    if len(sys.argv) > 2:
        n, nodes, cells = sidecar(Path(sys.argv[2]))
        assert n == 394194
        ids = sorted({v for t in labels for v in t})
        lookup = np.searchsorted(nodes["id"],ids)
        assert np.array_equal(nodes["id"][lookup],ids)
        points = dict(zip(ids,nodes["xyz"][lookup]))
        with open("compare.csv","x",newline="") as stream:
            out = csv.writer(stream, lineterminator="\n")
            out.writerow("tri,v0,v1,v2,x0,y0,z0,x1,y1,z1,x2,y2,z2,spec,hausd".split(","))
            for i,t in enumerate(labels):
                out.writerow([i,*t,*np.concatenate([points[v] for v in t]).tolist(),*trials[t]])
        print("vertices", len(ids), "triples", len(trials))
    else:
        distances = {}
        for file in sorted(Path(".").glob("witness-*.csv")):
            with file.open() as stream:
                for r in csv.reader(stream):
                    t = labels[int(r[0])]
                    assert t not in distances and np.isfinite(float(r[3]))
                    distances[t] = float(r[3])
        assert distances.keys() == trials.keys()
        # Check the same minimax recurrence against explicit enumeration before using the larger rings.
        small = circle(regions[0])[:6]
        minimum(small, distances)
        with open("plans.csv", "x", newline="") as stream:
            out = csv.writer(stream, lineterminator="\n")
            out.writerow(["region","a","b","c","sample_error","tol"])
            for g in regions:
                row = rows[max(sorted(g),key=severity)]
                worst = max(distances[t] for t in g)
                tol = float(row["tol"])
                gap = max(abs(distances[t]-float(rows[t]["distance"])) for t in g)
                new, plan = minimum(circle(g), distances)
                assert new <= worst
                print("tri",row["tri"],"support",row["face"],"count",len(g),"tol",tol,
                      "old",worst,"best",new,"factor",new/tol,"input_delta",gap)
                for t in plan:
                    out.writerow([row["tri"],*t,distances[key(t)],tol])
