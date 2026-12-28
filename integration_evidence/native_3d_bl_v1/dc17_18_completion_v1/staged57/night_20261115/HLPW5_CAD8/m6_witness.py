"""Compare the three possible diagonal flips touching the worst inverse sample on M6."""
from collections import defaultdict
from pathlib import Path
import numpy as np
from m6_inverse import raw, new, distances, failures
import m6_region as mesh
from m6_region import key
import rim_volume as volume
from supports import atlas

path = Path("prebl.bin")
_, nodes, cells = mesh.sidecar(path)
volume.nodes = nodes
skin, traces = atlas(path, nodes, cells)
support = {int(p["id"]):int(p["feature"]) for p in skin if p["version"] == 100 and p["dim"] == 2}
mesh.point = {int(n["id"]):n["xyz"] for n in nodes}
table = {key(r[1:4]):i for i, r in enumerate(raw)}
_, _, coords = max(failures, key=lambda x:x[1])
p = np.fromstring(coords, sep=",")
idx = np.argmin(distances(new, p))
assert idx == 7380
w = key(raw[idx, 1:4])
mesh.adjacent = defaultdict(list)
stars, physical = volume.index(cells, np.asarray(w))
calibration = Path("../m6-interface.in").read_text().splitlines()
with open("local.in", "x") as stream:
    for line in calibration:
        if len(line.split()) <= 2 or line.startswith("0 "):
            print(line, file=stream)
    for i, e in enumerate(sorted(map(key, mesh.edges(w))), start=1):
        group = {key((*e, v)) for v in mesh.adjacent[e]}
        assert w in group and len(group) == 2 and group <= physical
        assert all(np.array_equal(new[table[t]].reshape(-1),raw[table[t],4:13]) for t in group)
        selected = stars[e]
        old = [tuple(map(int,cells["v"][j])) for j in sorted(selected)]
        shell = mesh.boundary(old)
        tris = sorted(t for t in shell if key(t) in group)
        fixed = {key(t):t for t in shell if key(t) not in group}
        loop = mesh.ring(tris)
        alt, = [plan for plan in mesh.triangulations(loop) if not group.intersection(map(key,plan))]
        assert mesh.rim(tris) == mesh.rim(alt)
        result = volume.check(alt, fixed, selected, old, stars, physical, cells)
        print(i, "edge", e, "protected", e in traces, "support", [support.get(v) for v in loop],
              "star", len(old), result)
        for k, plan in enumerate((tris, alt)):
            xyz = np.asarray([[mesh.point[v] for v in t] for t in plan])
            print(i, k, "disk_distance_mm", 1000*distances(xyz, p).min(), "turn", mesh.turn(plan, group))
            for t in xyz:
                print(i,k,1,*t[::-1].ravel(),file=stream)
