"""QC3 offline size check (read-only). On the wing surface of the probe output mesh (run_P1, mesh 9288a312) compare
for each surface edge:
  h     : the physical edge length,
  h_m   : the size that the target metric asks for along the edge (M of the nearest input point, FP0 case B restart),
  L_geo : the chordal size that the surface curvature needs, L = sqrt(8 c tol / k), c = 0.8, tol = ADAP_HAUSD = 1e-4,
          k = normal curvature along the edge from the vertex normals, |(n_b - n_a) . e| / h.
Groups: all wing edges, and the edges at the bad cells that the engine received (QC3_ENGINE rows of run_P1).
Usage: size_check.py (from the QC3 folder)."""
import re
import struct
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
TOL, C = 1e-4, 0.8


def read_restart(path):
    with open(path, 'rb') as f:
        magic, nfield, npoint, _, _ = struct.unpack('5i', f.read(20))
        assert magic == 535532
        names = [f.read(33).split(b'\0')[0].decode() for _ in range(nfield)]
        data = np.frombuffer(f.read(8 * nfield * npoint), dtype=np.float64).reshape(npoint, nfield)
    col = {n: i for i, n in enumerate(names)}
    xyz = data[:, [col['x'], col['y'], col['z']]]
    m = data[:, [col[f'Metric_{k}'] for k in ('XX', 'XY', 'XZ', 'YY', 'YZ', 'ZZ')]]
    M = np.empty((npoint, 3, 3))
    for q, (i, j) in enumerate(((0, 0), (0, 1), (0, 2), (1, 1), (1, 2), (2, 2))):
        M[:, i, j] = M[:, j, i] = m[:, q]
    return xyz, M


def read_su2(path, marker):
    lines = Path(path).read_text().splitlines()
    i = next(k for k, s in enumerate(lines) if s.startswith('NPOIN='))
    n = int(lines[i].split('=')[1].split()[0])
    pts = np.array([[float(v) for v in lines[i + 1 + k].split()[:3]] for k in range(n)])
    j = next(k for k, s in enumerate(lines) if s.strip() == f'MARKER_TAG= {marker}')
    ne = int(lines[j + 1].split('=')[1])
    tri = np.array([[int(v) for v in lines[j + 2 + k].split()[1:4]] for k in range(ne)])
    return pts, tri


def nearest(src, query, chunk=256):
    out = np.empty(len(query), dtype=np.int64)
    s2 = (src ** 2).sum(1)
    for a in range(0, len(query), chunk):
        q = query[a:a + chunk]
        d = s2[None, :] - 2 * q @ src.T
        out[a:a + chunk] = d.argmin(1)
    return out


def bad_centroids(case):
    rows = []
    for r in range(6):
        text = (case / f'rank_output/1/rank.{r}/stderr').read_text(errors='replace')
        text = re.sub(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<std(?:err|out)>:', '', text)
        for line in text.splitlines():
            line = re.sub(r'^.*?(QC3_)', r'\1', line)
            if line.startswith('QC3_ENGINE '):
                d = dict(re.findall(r'(\w+)=(\S+)', line))
                rows.append([float(x) for x in d['c'].split(',')])
    return np.array(rows)


def quart(v):
    v = np.sort(v)
    return ' '.join(f'{v[int(f * (len(v) - 1))]:.3g}' for f in (0, .1, .25, .5, .75, .9, 1))


if __name__ == '__main__':
    src_xyz, src_M = read_restart(NIGHT / 'FP0/cases/B/restart_flow_adap_00000.dat')
    pts, tri = read_su2(HERE / 'run_P1/frozen_geometry_accepted.su2', 'WING3D')

    # Vertex normals (area weighted) of the wing surface.
    fn = np.cross(pts[tri[:, 1]] - pts[tri[:, 0]], pts[tri[:, 2]] - pts[tri[:, 0]])
    vn = np.zeros_like(pts)
    for k in range(3):
        np.add.at(vn, tri[:, k], fn)
    used = np.unique(tri)
    vn[used] /= np.linalg.norm(vn[used], axis=1)[:, None]

    edges = np.unique(np.sort(np.vstack([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]]), axis=1), axis=0)
    a, b = edges[:, 0], edges[:, 1]
    vec = pts[b] - pts[a]
    h = np.linalg.norm(vec, axis=1)
    e = vec / h[:, None]
    k = np.abs(((vn[b] - vn[a]) * e).sum(1)) / h
    with np.errstate(divide='ignore'):
        L_geo = np.where(k > 0, np.sqrt(8 * C * TOL / k), np.inf)
    mid = 0.5 * (pts[a] + pts[b])
    near = nearest(src_xyz, mid)
    h_m = 1 / np.sqrt(np.einsum('ni,nij,nj->n', e, src_M[near], e))

    bad = bad_centroids(HERE / 'run_P1')
    # Edges at the bad cells: all wing edges with an endpoint among the 3 wing vertices nearest each bad centroid.
    vid = used[nearest(pts[used], bad)] if len(bad) else np.array([], int)
    ring = set()
    for c in bad:
        d = np.linalg.norm(pts[used] - c, axis=1)
        ring.update(used[np.argsort(d)[:3]].tolist())
    at_bad = np.isin(a, list(ring)) | np.isin(b, list(ring))

    print(f'wing triangles {len(tri)}, wing edges {len(edges)}, bad centroids {len(bad)}, edges at bad cells {at_bad.sum()}')
    print('quantiles printed: min p10 p25 p50 p75 p90 max')
    for name, sel in (('all wing edges', np.ones(len(h), bool)), ('edges at bad cells', at_bad)):
        print(f'--- {name} ({sel.sum()})')
        print('  h (m)            ', quart(h[sel]))
        print('  h_m target (m)   ', quart(h_m[sel]))
        print('  L_geo curve (m)  ', quart(L_geo[sel]))
        print('  h / h_m          ', quart(h[sel] / h_m[sel]))
        print('  L_geo / h_m      ', quart(L_geo[sel] / h_m[sel]))
        print('  h / L_geo        ', quart(h[sel] / L_geo[sel]))
        print(f'  share L_geo < h_m: {np.mean(L_geo[sel] < h_m[sel]):.2f};  share L_geo < h_m / 5: {np.mean(L_geo[sel] < h_m[sel] / 5):.2f}')
    xle = mid[:, 0] - np.tan(np.radians(30)) * mid[:, 1]
    le = xle < 0.01
    print(f'--- leading-edge strip x - tan30 y < 0.01 ({le.sum()} edges): share L_geo < h_m {np.mean(L_geo[le] < h_m[le]):.2f}, '
          f'median L_geo / h_m {np.median(L_geo[le] / h_m[le]):.3g}, median h / h_m {np.median(h[le] / h_m[le]):.3g}')
