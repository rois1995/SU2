"""QC3 transition prototype (offline, no production code): an ISOTROPIC size from the wing surface that the remesher
really builds (the probe output run_P1: mean length of the wing edges at the nearest output wing vertex), applied at
input wing points only where it is finer than the target, then graded into the volume (hgrad 1.3, geo_sensor.grade).
Models a core that, after the surface is built, makes the volume target meet the realized surface spacing.
Usage: geo_realized.py <factor> <output sensor.bin>   (unit size = factor x mean surface edge length)."""
import struct
import sys
from pathlib import Path

import numpy as np

from geo_sensor import CASE, intersect, bound, grade, complexity
from size_check import read_su2, nearest, HERE

factor, out_path = float(sys.argv[1]), sys.argv[2]
raw = (CASE / 'sensor.bin').read_bytes()
rec = np.frombuffer(raw[8:], dtype=np.dtype([('id', '<u8'), ('x', '<f8', 3), ('m', '<f8', 9)])).copy()
order = np.argsort(rec['id'])
xyz = rec['x'][order]
M = rec['m'][order].reshape(-1, 3, 3).copy()
lines = (CASE / 'm6.su2').read_text().splitlines()
i = next(k for k, s in enumerate(lines) if s.startswith('NELEM='))
tets = np.array([[int(v) for v in lines[i + 1 + k].split()[1:5]] for k in range(int(lines[i].split('=')[1]))])
edges = np.unique(np.sort(np.vstack([tets[:, [a, b]] for a in range(4) for b in range(a + 1, 4)]), axis=1), axis=0)

in_pts, in_tri = read_su2(CASE / 'm6.su2', 'WING3D')
out_pts, out_tri = read_su2(HERE / 'run_P1/frozen_geometry_accepted.su2', 'WING3D')
e = np.unique(np.sort(np.vstack([out_tri[:, [0, 1]], out_tri[:, [1, 2]], out_tri[:, [2, 0]]]), axis=1), axis=0)
length = np.linalg.norm(out_pts[e[:, 1]] - out_pts[e[:, 0]], axis=1)
total = np.zeros(len(out_pts)); count = np.zeros(len(out_pts))
for c in range(2):
    np.add.at(total, e[:, c], length); np.add.at(count, e[:, c], 1)
used = np.unique(out_tri)
mean_edge = total[used] / count[used]
wing = np.unique(in_tri)
h = factor * mean_edge[nearest(out_pts[used], in_pts[wing])]
G = (1 / h ** 2)[:, None, None] * np.eye(3)[None]
val, vec = np.linalg.eigh(M[wing])
inv = vec / np.sqrt(val)[:, None, :]
finer = np.linalg.eigvalsh(np.swapaxes(inv, 1, 2) @ G @ inv)[:, -1] > 1 + 1e-7
c0 = complexity(M, xyz, tets)
M[wing[finer]] = bound(intersect(M[wing[finer]], G[finer]))
M, sweeps = grade(M, xyz, edges)
c2 = complexity(M, xyz, tets)
le = (xyz[wing, 0] - np.tan(np.radians(30)) * xyz[wing, 1]) < 0.01
print(f'factor {factor}: wing points {len(wing)}, finer {finer.sum()} ({finer.mean():.2f}; strip {finer[le].mean():.2f}, '
      f'off strip {finer[~le].mean():.2f}); complexity {c0:.0f} -> {c2:.0f} ({c2 / c0:.2f}x), sweeps {sweeps}')
rec['m'][order] = M.reshape(-1, 9)
Path(out_path).write_bytes(raw[:8] + rec.tobytes())
