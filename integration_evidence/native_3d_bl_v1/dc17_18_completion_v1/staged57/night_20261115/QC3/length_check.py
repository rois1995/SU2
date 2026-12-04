"""CS1 offline check (read-only): core edge length (endpoint formula of CNativeLocalCore3DMeasures MetricLength:
l_max (2/3)(1 + r + r^2)/(1 + r) from the two endpoint tensors) versus the engine length (FrozenField::EdgeLength:
integral of |d|_M(t) with the tensor interpolated linearly in its components, P1 on the donor). Edges of the input
mesh (donor edges, so P1 along them is linear) and their halves, near the wing (both ends within 3 cm).
Usage: length_check.py <sensor.bin> [...]."""
import sys
import numpy as np
from geo_sensor import CASE
from size_check import read_su2, nearest

lines = (CASE / 'm6.su2').read_text().splitlines()
i = next(k for k, s in enumerate(lines) if s.startswith('NELEM='))
tets = np.array([[int(v) for v in lines[i + 1 + k].split()[1:5]] for k in range(int(lines[i].split('=')[1]))])
edges = np.unique(np.sort(np.vstack([tets[:, [a, b]] for a in range(4) for b in range(a + 1, 4)]), axis=1), axis=0)
gx, gw = np.polynomial.legendre.leggauss(32); gt = 0.5 * (gx + 1); gw = 0.5 * gw


def core(d, Ma, Mb):
    f = np.sqrt(np.einsum('ni,nij,nj->n', d, Ma, d)); l = np.sqrt(np.einsum('ni,nij,nj->n', d, Mb, d))
    big = np.maximum(f, l); r = np.minimum(f, l) / big
    return big * (2 / 3) * (1 + r + r * r) / (1 + r)


def engine(d, Ma, Mb):
    qa = np.einsum('ni,nij,nj->n', d, Ma, d); qb = np.einsum('ni,nij,nj->n', d, Mb, d)
    return sum(w * np.sqrt((1 - t) * qa + t * qb) for t, w in zip(gt, gw))


for path in sys.argv[1:]:
    raw = open(path, 'rb').read()
    rec = np.frombuffer(raw[8:], dtype=np.dtype([('id', '<u8'), ('x', '<f8', 3), ('m', '<f8', 9)]))
    o = np.argsort(rec['id']); xyz = rec['x'][o]; M = rec['m'][o].reshape(-1, 3, 3)
    wp, wt = read_su2(CASE / 'm6.su2', 'WING3D'); wing = wp[np.unique(wt)]
    dist = np.linalg.norm(wing[nearest(wing, xyz)] - xyz, axis=1)
    sel = edges[(dist[edges[:, 0]] < 0.03) & (dist[edges[:, 1]] < 0.03)]
    a, b = sel[:, 0], sel[:, 1]
    print(f'{path}: near-wing edges {len(sel)}')
    for name, (pa, pb, Ma, Mb) in {'whole edge': (xyz[a], xyz[b], M[a], M[b]),
                                   'half edge': (xyz[a], 0.5 * (xyz[a] + xyz[b]), M[a], 0.5 * (M[a] + M[b]))}.items():
        d = pb - pa; lc, le = core(d, Ma, Mb), engine(d, Ma, Mb); ratio = le / lc
        q = ' '.join(f'{np.quantile(ratio, f):.3f}' for f in (.5, .9, .99, 1))
        print(f'  {name}: engine/core length p50 p90 p99 max = {q}; share > 1.2: {np.mean(ratio > 1.2):.3f};'
              f' core <= 1.8 < engine: {np.mean((lc <= 1.8) & (le > 1.8)):.4f}')
