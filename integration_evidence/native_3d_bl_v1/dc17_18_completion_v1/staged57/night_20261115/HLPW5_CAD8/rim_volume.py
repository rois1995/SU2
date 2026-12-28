"""Audit fixed-rim solutions against the whole stars of their removed edges, without publishing cells."""
from collections import Counter, defaultdict
import csv
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
import m6_region as mesh
from m6_region import groups, key, ring, edges, boundary, turn, signed, shape, triangulations


def incident_pairs(cells, node_ids):
    count = np.zeros(len(cells), np.uint8)
    for i in range(4):
        count += np.isin(cells["v"][:, i], node_ids)
    return np.flatnonzero(count >= 2)


def index(cells, node_ids):
    support = np.unique(cells["v"][incident_pairs(cells, node_ids)])
    stars, physical = defaultdict(set), set()
    for idx in incident_pairs(cells, support):
        c = cells[idx]
        ids = key(c["v"])
        for e in combinations(ids, 2):
            stars[e].add(idx)
        for k, v in enumerate(c["v"]):
            if (int(c["mask"]) >> k) & 1:
                f = key(set(ids)-{int(v)})
                physical.add(f)
                for a,b,o in (f,f[1:]+f[:1],f[2:]+f[:2]):
                    mesh.adjacent[key((a,b))].append(o)
    return stars, physical


def diagonals(tris):
    counts = Counter(key(e) for f in tris for e in edges(f))
    return {e for e,n in counts.items() if n == 2}


def inspect(group, path, stats, stars, physical, cells, nodes):
    assert group <= physical
    selected = set().union(*(stars[e] for e in diagonals(group)))
    old = [tuple(map(int,cells["v"][i])) for i in sorted(selected)]
    ids = sorted({i for c in old for i in c} | {v for f in group for e in edges(f)
                                               for v in mesh.adjacent[key(e)]})
    loc = np.searchsorted(nodes["id"],ids)
    assert np.array_equal(nodes["id"][loc],ids)
    mesh.point.update(zip(ids,nodes["xyz"][loc]))
    shell = boundary(old)
    removed = {f for f in shell if key(f) in group}
    assert len(removed) == len(group) and len(old) <= 128 and all(map(signed,old))
    loop = ring(removed)
    fixed = {key(f):f for f in shell-removed}
    old_edge_degree = max(Counter(e for t in shell for e in edges(t)).values())
    choices = triangulations(loop) if path is None else [path]
    valid = []
    for trial in choices:
        err = max(stats[key(t)] for t in trial)
        if err > 1:
            continue
        if mesh.rim(trial) != mesh.rim(removed):
            trial = tuple(f[::-1] for f in trial)
        assert mesh.rim(trial) == mesh.rim(removed)
        result = check(trial, fixed, selected, old, stars, physical, cells)
        valid.append((err, turn(trial,group), result))
    print("cells",len(old),"pinched_before",old_edge_degree>1,"turn_before", round(turn(group,group),3),
          "candidates",[(round(r,4),round(angle,3),out) for r,angle,out in sorted(valid)])
    return len(valid)


def check(tris, fixed, selected, old, stars, physical, cells, replacement=None):
    # An interface facet can become physical only on a retained neighbor, with the opposite winding.
    published = {key(f):f for f in tris}
    overlap = set(fixed) & set(published)
    for t in overlap:
        if t in physical or set(edges(fixed[t])) & set(edges(published[t])):
            return "invalid_exposure"
        after = [i for i in stars[t[:2]]-selected if t[2] in cells["v"][i]]
        if len(after) != 1:
            return "missing_neighbor"
        neighbor, = set(map(int,cells["v"][after[0]]))-set(t)
        if neighbor not in mesh.point:
            pos = np.flatnonzero(nodes["id"] == neighbor)
            assert len(pos)==1
            mesh.point[neighbor] = nodes["xyz"][pos[0]]
        assert signed(published[t]+(neighbor,)) > 0
    leftover = {f for t,f in (*published.items(),*fixed.items()) if t not in overlap}
    if not leftover:
        assert len(overlap) == len(tris)
        return "all_exposed"
    counts = Counter(e for t in leftover for e in edges(t))
    if max(counts.values()) != 1 or mesh.rim(leftover):
        return "pinched_shell"
    # The cone is a necessary geometry check only. No global contact or feature transaction is simulated.
    vertices = {v for f in leftover for v in f}
    if {v for t in old for v in t} - vertices - {v for f in overlap for v in f}:
        return "hidden_vertex"
    rim_edges = {key(e) for f in leftover for e in edges(f)}
    target = sum(signed(f+(min(vertices),)) for f in leftover)
    if target <= 0:
        return "nonpositive_volume"
    floor = mesh.prebl_floor(old)
    for apex in sorted(vertices):
        candidate = [t+(apex,) for t in leftover if apex not in t]
        assert sum(map(signed,candidate)) == target
        if not candidate or len(candidate)>128 or min(map(signed,candidate)) <= 0:
            continue
        if min(map(shape,candidate)) < floor:
            continue
        introduced = {e for c in candidate for e in combinations(sorted(c),2)} - rim_edges
        if any(stars[e]-selected for e in introduced):
            continue
        if set(map(key, boundary(candidate))) == set(map(key,leftover)):
            if replacement is not None:
                replacement.extend(candidate)
            return f"exposed={len(overlap)},apex={apex},out={len(candidate)}"
    return "no_cone"


if __name__ == "__main__":
    is_m6 = sys.argv[1] == "M6"
    file = "m6-angle-witness.csv" if is_m6 else "active-witness.csv"
    with open(file) as f:
        rows = {key((r["a"],r["b"],r["c"])):r for r in csv.DictReader(f)}
    n, nodes, cells = mesh.sidecar(Path(sys.argv[2]))
    assert n == (15833 if is_m6 else 394194)
    groups_used = [g for g in groups(rows) if is_m6 or max(float(rows[t]["ratio"]) for t in g)>10]
    mesh.adjacent = defaultdict(list)
    mesh.point = {}
    stars, physical = index(cells, np.array(sorted({v for g in groups_used for t in g for v in t}),dtype=np.uint64))
    plans, ratio = defaultdict(list), {}
    if is_m6:
        with open("six-rims/compare.csv") as f:
            ids = [key((t["v0"],t["v1"],t["v2"])) for t in csv.DictReader(f)]
        with open("six-rims/witness-0.csv") as f:
            ratio = {ids[int(t[0])]:float(t[3])/1e-4 for t in csv.reader(f)}
        assert len(ratio) == 72
    else:
        with open("eight-rims/plans.csv") as f:
            for t in csv.DictReader(f):
                face = tuple(int(t[k]) for k in "abc")
                plans[t["region"]].append(face)
                ratio[key(face)] = float(t["sample_error"])/float(t["tol"])
    total = 0
    for g in groups_used:
        row = max((rows[t] for t in sorted(g)),key=lambda t: float(t["ratio"]))
        print(sys.argv[1],row["tri"],row["face"],len(g),end=" ")
        plan = None if is_m6 else plans[row["tri"]]
        total += inspect(g, plan, ratio, stars, physical, cells, nodes)
    assert total == (9 if is_m6 else 8)
