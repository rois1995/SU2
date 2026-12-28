"""Evaluate the fixed-rim, existing-vertex hypothesis on the six M6 defect components."""
from collections import Counter, defaultdict
import csv
from functools import lru_cache
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
from stars import sidecar, vol6, normals_angle
from link_check import triangulations


def key(v):
    return tuple(sorted(map(int, v)))


def faces(tet):
    return {f if signed(f+(d,)) > 0 else f[::-1] for d in tet for f in [key(set(tet)-{d})]}


def boundary(tets):
    count = Counter(key(f) for t in tets for f in faces(t))
    assert max(count.values()) <= 2
    return {f for t in tets for f in faces(t) if count[key(f)] == 1}


def edges(f):
    return list(zip(f, f[1:] + f[:1]))


def rim(faces):
    sides = Counter(e for t in faces for e in edges(t))
    assert max(sides.values()) == 1
    return {e for e in sides if e[::-1] not in sides}


def ring(tris):
    # Recover the directed boundary from positively oriented adjacent tets.
    sides = rim(tris)
    loop = [min(min(e) for e in sides)]
    while len(loop) < len(sides):
        following, = [b for a,b in sides if a == loop[-1]]
        assert following not in loop
        loop.append(following)
    assert (loop[-1],loop[0]) in sides and len(loop) == len(tris)+2
    return tuple(loop)


@lru_cache(None)
def signed(t):
    return vol6(*(point[i] for i in t))


def shape(t):
    p = [point[i] for i in t]
    area = max(np.linalg.norm(np.cross(y-x,z-x)) for x,y,z in combinations(p,3))
    length = max(np.linalg.norm(x-y) for x,y in combinations(p,2))
    return abs(float(signed(t))) / (area * length)


def prebl_floor(old):
    # Both captured configurations use ADAP_ARMAX=1e6 and the default BL surface AR cap of 5.
    # NativeRemeshRun and Mesh::Prepare also respect an already smaller input ratio.
    base = 1.0 / (50 * 5)
    return min(base, min(map(shape, old)))


def cones(shell, old):
    sides = Counter(e for t in shell for e in edges(t))
    repeated = [(e,n) for e,n in sides.items() if n > 1]
    if repeated:
        print("  excluded repeated interface edges", sorted(repeated))
        return []
    assert not rim(shell)
    vertices = {v for f in shell for v in f}
    if vertices != {v for t in old for v in t}:
        print("  excluded hidden vertex")
        return []
    least = prebl_floor(old)
    expected = sum(signed(f+(min(vertices),)) for f in shell)
    out = []
    for v in sorted(vertices):
        new = [f+(v,) for f in shell if v not in f]
        assert sum(signed(t) for t in new) == expected
        if not new or len(new) > 128 or any(signed(t) <= 0 for t in new):
            continue
        if {key(f) for f in boundary(new)} != {key(f) for f in shell}:
            continue
        if min(map(shape, new)) >= least:
            out.append((v, len(new)))
    return out


def groups(rows):
    pending = set(rows)
    while pending:
        group = {min(pending)}
        while True:
            nxt = {x for x in pending-group if any(len(set(x)&set(y)) == 2 for y in group)}
            if not nxt:
                break
            group |= nxt
        pending -= group
        yield group


def turn(tris, original):
    new = defaultdict(list)
    for t in tris:
        for a,b in edges(t):
            new[key((a,b))].append(next(i for i in t if i not in (a,b)))
    angles = []
    for (a,b), opposite in new.items():
        opposite += [x for x in adjacent[a,b] if key((a,b,x)) not in original]
        if len(opposite) != 2 or opposite[0] == opposite[1]:
            return float("inf")
        c,d = opposite
        angles.append(normals_angle(*(point[i] for i in (a,b,c,d))))
    return max(angles)


def examine(group, observation):
    old_rows = [rows[t] for t in group]
    target = max(old_rows, key=lambda x: float(x["distance"]))
    raw = Counter(key(e) for f in group for e in edges(f))
    internal = {edge for edge,n in raw.items() if n == 2}
    assert len(internal) == len(group)-1
    # Whole stars of every removed interior diagonal, including nonsurface tetrahedra.
    indexes = set()
    for a,b in internal:
        indexes.update(np.flatnonzero(np.any(cells["v"] == a,axis=1) & np.any(cells["v"] == b,axis=1)))
    old = [tuple(map(int,cells["v"][i])) for i in sorted(indexes)]
    assert len(old) <= 128 and all(signed(t) != 0 for t in old)
    shell = boundary(old)
    removed = {f for f in shell if key(f) in group}
    assert len(removed) == len(group)
    loop = ring(removed)
    candidates = triangulations(loop)
    assert len(candidates) == (14 if len(group) == 4 else 2)
    if not observation:
        return list(combinations(sorted(loop),3))
    distance = lambda t: observation[key(t)][1]
    assert all(abs(distance(t)-float(rows[t]["distance"])) < 1e-9 for t in group)
    scores = []
    for tris in candidates:
        assert rim(tris) == rim(removed)
        worst = max(map(distance,tris))
        # An admissible candidate must first pass this relaxed screen on the full IGES.
        turns = turn(tris, group)
        plans = []
        if worst <= 1e-4 and np.isfinite(turns):
            fixed = shell-removed
            overlap = set(map(key, fixed)).intersection(map(key, tris))
            if overlap:
                print("  excluded interface faces exposed by removal", sorted(overlap))
            else:
                plans = cones(fixed | set(tris), old)
        scores.append((worst * 1000, turns, plans, tris))
    feasible = [row for row in scores if row[0] <= .1]
    best = min(scores)
    print("tri", target["tri"], "f", target["face"], "old", len(group), len(old), "rim", loop,
          "choices", len(scores), "sample_ok", len(feasible), "cone_ok", sum(bool(v[2]) for v in feasible),
          "before_mm", float(target["distance"])*1000, "best_mm", best[0], "max_turn", best[1])
    for result in feasible:
        print("  candidate", result)


if __name__ == "__main__":
    n, nodes, cells = sidecar(Path(sys.argv[1]))
    assert n == 15833
    point = {int(row["id"]):row["xyz"] for row in nodes}
    with open("../m6-angle-witness.csv") as f:
        rows = {key((r["a"],r["b"],r["c"])):r for r in csv.DictReader(f)}
    panels = list(groups(rows))
    assert sorted(map(len,panels)) == [2,2,2,4,4,4]
    adjacent = defaultdict(list)
    with open("wall.csv") as f:
        for r in csv.DictReader(f):
            v = (int(r["v0"]),int(r["v1"]),int(r["v2"]))
            for a,b,c in (v, v[1:]+v[:1], v[2:]+v[:2]):
                adjacent[key((a,b))].append(c)
    probe = [t for panel in panels for t in examine(panel, {})]
    assert len(probe) == len(set(probe)) == 72
    if len(sys.argv) == 2:
        with open("compare.csv","x",newline="") as stream:
            out = csv.writer(stream, lineterminator="\n")
            out.writerow("tri,v0,v1,v2,x0,y0,z0,x1,y1,z1,x2,y2,z2,spec,hausd".split(","))
            for i,t in enumerate(probe):
                out.writerow([i,*t,*np.concatenate([point[v] for v in t]).tolist(),0,1e-4])
    else:
        with open("witness-0.csv") as stream:
            observation = {probe[int(r[0])]:(int(r[1]),float(r[3])) for r in csv.reader(stream)}
        assert set(probe) == set(observation)
        for panel in panels:
            examine(panel, observation)
