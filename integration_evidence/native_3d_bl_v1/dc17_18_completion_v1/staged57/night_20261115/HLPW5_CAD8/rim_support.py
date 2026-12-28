"""Repeat the fixed-rim measurement with a single trimmed face and signed normals per component."""
import csv
from collections import defaultdict
from functools import lru_cache
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
from fixed_rim import minimum
import m6_region as mesh
from m6_region import groups, key, ring, boundary, turn, signed, triangulations
import rim_volume as volume


def feasible(loop, scores):
    @lru_cache(None)
    def visit(i,j):
        if j == i+1:
            return [()]
        out = []
        for k in range(i+1,j):
            t = (loop[i],loop[k],loop[j])
            if scores[key(t)] <= 1:
                out.extend(a+b+(t,) for a in visit(i,k) for b in visit(k,j))
        return out
    return visit(0,len(loop)-1)


def count(loop, values):
    @lru_cache(None)
    def paths(i, j):
        if j == i + 1:
            return 1
        return sum(paths(i, k) * paths(k, j) for k in range(i+1, j)
                   if values[key((loop[i], loop[k], loop[j]))] <= 1)
    result = paths(0, len(loop)-1)
    if len(loop) <= 6:
        assert result == sum(all(values[key(f)] <= 1 for f in plan) for plan in triangulations(loop))
    return result


def setup(name, checkpoint):
    global stars, cells
    source = "m6-angle" if name == "M6" else "active"
    folder = Path("six-rims" if name == "M6" else "eight-rims")
    with open(source+"-witness.csv") as f:
        rows = {key(r[k] for k in "abc"):r for r in csv.DictReader(f)}
    with (folder/"compare.csv").open() as f:
        labels = [key(r[k] for k in ("v0","v1","v2")) for r in csv.DictReader(f)]
    samples = {}
    for table in sorted(folder.glob("witness-*.csv")):
        with table.open() as f:
            for r in csv.reader(f):
                samples[labels[int(r[0])]] = float(r[3])
    assert len(samples) == len(labels) == (72 if name == "M6" else 9030)
    _, volume.nodes, cells = mesh.sidecar(Path(checkpoint))
    wanted = [g for g in groups(rows) if name == "M6" or max(float(rows[t]["ratio"]) for t in g)>10]
    mesh.adjacent, mesh.point = defaultdict(list), {}
    stars, physical = volume.index(cells, np.unique(labels))
    regions = []
    queries = []
    for g in wanted:
        assert g <= physical
        fid, = {int(rows[t]["face"]) for t in g}
        tol, = {float(rows[t]["tol"]) for t in g}
        tag = rows[max(sorted(g), key=lambda t: float(rows[t]["ratio"]))]["tri"]
        selected = set().union(*(stars[e] for e in volume.diagonals(g)))
        old = [tuple(map(int,cells["v"][i])) for i in sorted(selected)]
        ids = sorted({i for c in old for i in c} | {v for f in g for e in mesh.edges(f)
                                                   for v in mesh.adjacent[key(e)]})
        loc = np.searchsorted(volume.nodes["id"],ids)
        assert np.array_equal(volume.nodes["id"][loc],ids)
        mesh.point.update(zip(ids,volume.nodes["xyz"][loc]))
        shell = boundary(old)
        loop = ring({f for f in shell if key(f) in g})
        fixed = {key(f):f for f in shell if key(f) not in g}
        assert len(old) <= 128 and all(map(signed,old))
        base = {key(f):samples[key(f)]/tol for f in combinations(loop,3)}
        asks = {}
        for face in combinations(loop,3):
            if key(face) in g or base[key(face)] <= 1:
                asks[key(face)] = len(queries)
                queries.append([fid, *np.concatenate([mesh.point[v] for v in face]).tolist()])
        regions.append((tag, fid, tol, g, loop, selected, old, fixed, base, asks))
    return queries, regions, physical


if __name__ == "__main__":
    name, path, mode = sys.argv[1:]
    queries, regions, physical = setup(name,path)
    if mode == "write":
        with open(name+"-support.in", "x") as f:
            for i, row in enumerate(queries):
                print(i,*row,file=f)
        print(name, len(queries), "queries")
        sys.exit(0)
    assert mode == "check"
    with open(name+"-support.out") as f:
        data = {int(i):(int(valid),float(dot),float(worst)) for i,valid,dot,worst in map(str.split,f)}
    assert sorted(data) == list(range(len(queries)))
    votes = defaultdict(list)
    for _,fid,_,g,*_,asks in regions:
        votes[fid].extend(data[asks[t]][1] for t in sorted(g) if abs(data[asks[t]][1]) > .25)
    for fid, values in votes.items():
        print(name, "face",fid,"local + / - votes",sum(d>0 for d in values),sum(d<0 for d in values))
    for tag,fid,tol,g,loop,selected,old,fixed,base,asks in regions:
        # The checkpoint lacks the full sign table. Inspect both possible signs independently.
        def scores(sign):
            d = dict(base)
            for t, i in asks.items():
                valid,dot,dist = data[i]
                d[t] = max(d[t],dist/tol) if valid and sign*dot>.05 else float("inf")
            return d
        plus,minus = scores(1), scores(-1)
        nplus,nminus = count(loop,plus),count(loop,minus)
        print(name, tag, "raw",count(loop,base),"trim_signed",nplus,nminus,end=" ")
        for sign, scoreset, n in [(1,plus,nplus),(-1,minus,nminus)]:
            if not n:
                continue
            err, choice = minimum(loop,scoreset)
            assert err <= 1 and mesh.rim(choice) == mesh.rim({f for f in boundary(old) if key(f) in g})
            result = volume.check(choice,fixed,selected,old,stars,physical,cells)
            print("sign",sign,"factor",round(err,5),"turn",round(turn(choice,g),3),result,end=" ")
        print("done")
