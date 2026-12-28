"""Private geometry test. Expose both interior faces of a two-wall tet without moving vertices."""
import csv
from itertools import combinations
from pathlib import Path
import math
import sys
import numpy as np
from stars import sidecar, vol6, normals_angle
from link_check import links


def key(a):
    return tuple(sorted(map(int, a)))


def angle(tris):
    # All five edges of the changed pair, including contact with the unmodified wall.
    edges = {}
    for tri in tris:
        for i, j in combinations(tri, 2):
            edges[i, j] = True
    for a, b in edges:
        c, d = [next(x for x in tri if x not in (a, b)) for tri in wall if a in tri and b in tri]
        edges[a, b] = normals_angle(*map(point, (a, b, c, d)))
    assert len(edges) == 5
    return max(edges.values())


def point(i):
    idx = np.searchsorted(nodes["id"], i)
    assert nodes["id"][idx] == i
    return nodes["xyz"][idx]


def inspect(row):
    u, v = int(row["a"]), int(row["b"])
    indexes, = np.where(cells["id"] == int(row["cells"]))
    pos, = indexes
    tet = tuple(map(int, cells["v"][pos]))
    a, b = key(set(tet) - {u, v})
    original = vol6(*map(point, tet))
    assert original != 0 and cells["mask"][pos] == sum(1 << tet.index(i) for i in [a, b])
    old = {key((u, v, t)) for t in (a, b)}
    new = {key((t, a, b)) for t in (u, v)}
    assert old <= wall and not new & wall and not any(a in t and b in t for t in wall)
    star = np.flatnonzero(np.any(cells["v"] == a, axis=1) & np.any(cells["v"] == b, axis=1))
    outside = [i for i in star if i != pos]
    ring = links([key(cells["v"][i]) for i in outside], a, b)
    assert {ring[0], ring[-1]} == {u, v}
    for t in new:
        other, = [i for i in outside if set(t) <= set(cells["v"][i])]
        remain, = set(map(int, cells["v"][other])) - set(t)
        removed, = set(tet) - set(t)
        xyz = tuple(map(point, t))
        assert not int(cells["mask"][other]) & (1 << list(cells["v"][other]).index(remain))
        assert vol6(*xyz, point(remain))*vol6(*xyz, point(removed)) < 0
    before = angle(old)
    wall.difference_update(old)
    wall.update(new)
    after = angle(new)
    wall.difference_update(new)
    wall.update(old)
    print("edge", u, v, "replacement", a, b, "remaining_tets_at_diagonal", len(outside),
          "removed_mm3", abs(float(original))*1e9/6, "worst_normal_turn_deg", before, after)
    return sorted(old) + sorted(new)


if __name__ == "__main__":
    with open(sys.argv[1]) as f:
        guides = [row for row in csv.DictReader(f) if int(row["n_tets"]) == 1]
    assert len(guides) == 3
    if len(sys.argv) == 2:
        with open("witness-0.csv") as f:
            obs = {int(r[0]): (int(r[1]), float(r[3])) for r in csv.reader(f)}
        assert set(obs) == set(range(12))
        for i, row in enumerate(guides):
            faces, values = zip(*(obs[k] for k in range(i*4, i*4+4)))
            assert math.isclose(max(values[:2]), float(row["error"]), rel_tol=1e-10)
            print(row["a"], row["b"], "reported_faces", faces,
                  "old_mm", [d*1000 for d in values[:2]], "candidate_mm", [d*1000 for d in values[2:]])
    else:
        n, nodes, cells = sidecar(Path(sys.argv[2]))
        assert n == 15833
        with open("wall.csv") as f:
            wall = {key((r["v0"], r["v1"], r["v2"])) for r in csv.DictReader(f)}
        assert len(wall) == n
        with open("compare.csv", "x", newline="") as stream:
            out = csv.writer(stream, lineterminator="\n")
            out.writerow("tri,v0,v1,v2,x0,y0,z0,x1,y1,z1,x2,y2,z2,spec,hausd".split(","))
            for i, row in enumerate(guides):
                for j, t in enumerate(inspect(row)):
                    out.writerow([i*4+j, *t, *np.concatenate(list(map(point, t))).tolist(), 0, 1e-4])
