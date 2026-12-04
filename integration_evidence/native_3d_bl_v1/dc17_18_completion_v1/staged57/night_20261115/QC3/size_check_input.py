"""QC3 offline check, part 2 (read-only): are the short wing edges at the bad cells new (made by surface splits for the
distance tolerance) or kept from the input mesh (not coarsened)? Compares the probe output wing with the input wing
(FP0 case B m6.su2). Usage: size_check_input.py (from the QC3 folder)."""
import numpy as np
from size_check import read_su2, nearest, bad_centroids, quart, HERE, NIGHT

out_pts, out_tri = read_su2(HERE / 'run_P1/frozen_geometry_accepted.su2', 'WING3D')
in_pts, in_tri = read_su2(NIGHT / 'FP0/cases/B/m6.su2', 'WING3D')
bad = bad_centroids(HERE / 'run_P1')


def ring_edges(pts, tri, centres, n=3):
    used = np.unique(tri)
    ring = set()
    for c in centres:
        d = np.linalg.norm(pts[used] - c, axis=1)
        ring.update(used[np.argsort(d)[:n]].tolist())
    edges = np.unique(np.sort(np.vstack([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]]), axis=1), axis=0)
    sel = np.isin(edges[:, 0], list(ring)) | np.isin(edges[:, 1], list(ring))
    return edges[sel], ring


for name, pts, tri in (('input wing', in_pts, in_tri), ('output wing', out_pts, out_tri)):
    e, ring = ring_edges(pts, tri, bad)
    h = np.linalg.norm(pts[e[:, 1]] - pts[e[:, 0]], axis=1)
    print(f'{name}: triangles {len(tri)}; edges at bad cells {len(e)}; h quantiles (min p10 p25 p50 p75 p90 max): {quart(h)}')
    if name == 'output wing':
        ring = np.array(sorted(ring))
        used_in = np.unique(in_tri)
        j = used_in[nearest(in_pts[used_in], out_pts[ring])]
        same = np.linalg.norm(in_pts[j] - out_pts[ring], axis=1) < 1e-12
        print(f'output wing vertices at bad cells {len(ring)}: equal to an input wing vertex {same.sum()} ({same.mean():.2f})')
