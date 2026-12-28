"""Diagnose exact restart failures without overriding any of the solver or identity checks."""
from pathlib import Path
from collections import Counter
import numpy as np
import capcheck


def keys(points):
    lookup = {tuple(p): i for i, p in enumerate(points)}
    assert len(lookup) == len(points)
    return lookup


def oriented_tri(row):
    t = tuple(row)
    i = t.index(min(t))
    return t[i:] + t[:i]


def compare(path):
    continuous = path / "continuous"
    isolated = path / "isolated"
    a = capcheck.read_su2(continuous / "mesh_out_adap_00002.su2")
    b = capcheck.read_su2(isolated / "mesh_out_adap_00001.su2")
    assert set(a.M) == set(b.M) and a.dim == b.dim == 3
    k, j = keys(a.P), keys(b.P)
    common = k.keys() & j.keys()
    print(path, "common_exact_points", len(common), "of", len(k), len(j))
    if len(common) != len(k) or len(common) != len(j):
        return
    q = np.array([j[tuple(p)] for p in a.P])
    assert np.array_equal(a.P, b.P[q])
    inv = np.argsort(q)
    def tets(mesh, cells):
        volumes = capcheck.volumes(mesh.P, mesh.E, 3)
        assert np.isfinite(volumes).all() and volumes.min() > 0
        return Counter(tuple(sorted(row)) for row in cells)
    x, y = tets(a, a.E), tets(b, inv[b.E])
    changed = {}
    for tag in sorted(a.M):
        m, n = Counter(map(oriented_tri, a.M[tag])), Counter(map(oriented_tri, inv[b.M[tag]]))
        if m != n:
            changed[tag] = (sum((m - n).values()), sum((n - m).values()))
    print("renumbered", int(np.count_nonzero(q != np.arange(len(q)))),
          "tets_lost_gained", sum((x-y).values()), sum((y-x).values()), "oriented_marker_diffs", changed)
    p, u, _ = capcheck.read_restart(continuous / "restart_flow_adap_00002.dat")
    r, v, _ = capcheck.read_restart(isolated / "restart_flow_adap_00001.dat")
    assert u.keys() == v.keys() and p.shape == r.shape == a.P.shape
    print("binary_coord_diffs", np.count_nonzero(p != r[q]))
    for key in ["Density", "Momentum_x", "Momentum_y", "Momentum_z", "Energy"]:
        d = np.abs(u[key] - v[key][q])
        assert np.isfinite(d).all()
        print(key, "unequal", np.count_nonzero(d), "maxdiff", d.max())


assert __debug__ and oriented_tri([4,8,2]) == (2,4,8) and oriented_tri([4,2,8]) != (2,4,8)
for item in ("payone", "paytwo"):
    compare(Path("channel") / item)
