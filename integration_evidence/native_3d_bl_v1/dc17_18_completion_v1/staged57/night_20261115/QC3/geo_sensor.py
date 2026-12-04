"""QC3 metric prototype (offline, no production code): add a geometric (curvature) size to the frozen G5 event-1 target
of FP0 case B and grade it into the volume, then write a new sensor.bin for the frozen replay (run_replay.py --sensor).

Steps:
 1. Principal curvatures at every smooth WING3D point of the input mesh: weighted quadric fit on the nearest wing samples
    (input wing points + the dense wing of the probe output run_P1, both on the surface), samples restricted to the
    same side (vertex normals within 45 degrees). Crease points (incident face normals more than 30 degrees apart: trailing
    edge, tip edges) get no geometric size.
 2. Geometric tensor, the production BL wall cap rule (CBoundaryLayerMetric, BLM:2394-2404): along each principal direction
    eigenvalue (1.8 / chord)^2, chord = 2 sqrt(e (2R - e)), e = min(ADAP_HAUSD, R); so an edge of metric length 1.8 has
    chord height ADAP_HAUSD. Normal direction: variant 'aniso' keeps 1/hmax^2 (no normal demand); variant 'iso' uses the
    largest tangential eigenvalue (isotropic size); variant 'cyl' (user proposal) keeps
    the two tangential sizes and uses the smaller one also away from the wall.
 3. M' = M intersected with G (simultaneous reduction, as CSolver::IntersectMetrics) where G is finer in some direction.
 4. Alauzet metric-space gradation (as gradeNativeMetric: transport M_j / (1 + log(hgrad) |dx|_Mj)^2, intersect, synchronous
    sweeps) with ADAP_HGRAD of the case (1.3), until no tensor changes.
Prints the complexity before and after (sum over points of sqrt(det M) times the dual volume).
Usage: geo_sensor.py {aniso|iso} <output sensor.bin>."""
import struct
import sys
from pathlib import Path

import numpy as np

from size_check import read_su2, nearest, HERE, NIGHT

TOL, HGRAD, HMIN, HMAX, EDGE = 1e-4, 1.3, 1e-6, 100.0, 1.8
CASE = NIGHT / 'FP0/cases/B'


def knn(src, query, k, chunk=512):
    out = np.empty((len(query), k), dtype=np.int64)
    s2 = (src ** 2).sum(1)
    for a in range(0, len(query), chunk):
        q = query[a:a + chunk]
        d = s2[None, :] - 2 * q @ src.T
        out[a:a + chunk] = np.argpartition(d, k, axis=1)[:, :k]
    return out


def vertex_normals(pts, tri):
    fn = np.cross(pts[tri[:, 1]] - pts[tri[:, 0]], pts[tri[:, 2]] - pts[tri[:, 0]])
    vn = np.zeros_like(pts)
    for c in range(3):
        np.add.at(vn, tri[:, c], fn)
    nrm = np.linalg.norm(vn, axis=1)
    vn[nrm > 0] /= nrm[nrm > 0, None]
    return vn, fn / np.linalg.norm(fn, axis=1)[:, None]


def crease_points(npts, tri, unit_fn, cos_limit=np.cos(np.radians(30))):
    """Points whose incident face normals differ by more than 30 degrees from their mean normal."""
    vn = np.zeros((npts, 3))
    for c in range(3):
        np.add.at(vn, tri[:, c], unit_fn)
    vn /= np.maximum(np.linalg.norm(vn, axis=1), 1e-300)[:, None]
    worst = np.ones(npts)
    for c in range(3):
        np.minimum.at(worst, tri[:, c], (unit_fn * vn[tri[:, c]]).sum(1))
    return worst < cos_limit


def curvature(p, n_p, samples, s_normals, k=24):
    """Principal curvatures |k1| >= |k2| and directions at points p (normals n_p) by a weighted quadric fit."""
    idx = knn(samples, p, k)
    out_k = np.zeros((len(p), 2))
    out_d = np.zeros((len(p), 2, 3))
    ok = np.zeros(len(p), bool)
    for i in range(len(p)):
        q = samples[idx[i]]
        keep = (s_normals[idx[i]] @ n_p[i]) > np.cos(np.radians(45))
        q = q[keep]
        if len(q) < 10:
            continue
        n = n_p[i]
        t1 = np.cross(n, [1, 0, 0] if abs(n[0]) < .9 else [0, 1, 0]); t1 /= np.linalg.norm(t1)
        t2 = np.cross(n, t1)
        r = q - p[i]
        u, v, w = r @ t1, r @ t2, r @ n
        dist2 = u * u + v * v
        h2 = np.sort(dist2)[min(len(dist2) - 1, 12)] + 1e-300
        wt = np.exp(-dist2 / h2)
        A = np.stack([u * u, u * v, v * v, u, v, np.ones_like(u)], 1) * wt[:, None]
        coef, *_ = np.linalg.lstsq(A, w * wt, rcond=None)
        a, b, c, d, e, _ = coef
        first = np.array([[1 + d * d, d * e], [d * e, 1 + e * e]])
        second = np.array([[2 * a, b], [b, 2 * c]]) / np.sqrt(1 + d * d + e * e)
        S = np.linalg.solve(first, second)
        val, vec = np.linalg.eig(S)
        val, vec = val.real, vec.real
        order = np.argsort(-np.abs(val))
        for j, o in enumerate(order):
            t = vec[0, o] * (t1 + d * n) + vec[1, o] * (t2 + e * n)
            out_d[i, j] = t / np.linalg.norm(t)
            out_k[i, j] = abs(val[o])
        ok[i] = True
    return out_k, out_d, ok


def chord(kappa):
    R = 1 / np.maximum(kappa, 1e-300)
    e = np.minimum(TOL, R)
    return 2 * np.sqrt(e * (2 * R - e))


def sym_sqrt_pair(S):
    val, vec = np.linalg.eigh(S)
    assert (val > 0).all(), 'intersection sum not SPD'
    sq = np.sqrt(val)
    return (vec * sq[:, None, :]) @ np.swapaxes(vec, 1, 2), (vec / sq[:, None, :]) @ np.swapaxes(vec, 1, 2)


def intersect(A, B):
    """CSolver::IntersectMetrics, batched: whitening frame S = A + B, eigenvalues max(l, 1 - l)."""
    scale = np.maximum(np.abs(A).max((1, 2)), np.abs(B).max((1, 2)))[:, None, None]
    a, s = A / scale, (A + B) / scale
    sq, isq = sym_sqrt_pair(s)
    T = isq @ a @ isq
    val, vec = np.linalg.eigh(0.5 * (T + np.swapaxes(T, 1, 2)))
    val = np.maximum(val, 1 - val)
    T = (vec * val[:, None, :]) @ np.swapaxes(vec, 1, 2)
    C = sq @ T @ sq
    return scale * 0.5 * (C + np.swapaxes(C, 1, 2))


def bound(M):
    val, vec = np.linalg.eigh(M)
    val = np.clip(val, 1 / HMAX ** 2, 1 / HMIN ** 2)
    return (vec * val[:, None, :]) @ np.swapaxes(vec, 1, 2)


def grade(M, xyz, edges):
    """Synchronous Alauzet sweeps over the directed edges; returns the graded field and the sweep count."""
    growth = np.log(HGRAD)
    src = np.concatenate([edges[:, 0], edges[:, 1]])
    dst = np.concatenate([edges[:, 1], edges[:, 0]])
    changed = np.ones(len(M), bool)
    for sweep in range(256):
        prev = M.copy()
        sel = changed[src]
        s, d = src[sel], dst[sel]
        dx = xyz[d] - xyz[s]
        dist = np.sqrt(np.maximum(0, np.einsum('ni,nij,nj->n', dx, prev[s], dx)))
        T = prev[s] / ((1 + growth * dist) ** 2)[:, None, None]
        val, vec = np.linalg.eigh(prev[d])
        inv = vec / np.sqrt(val)[:, None, :]
        W = np.swapaxes(inv, 1, 2) @ T @ inv
        viol = np.linalg.eigvalsh(0.5 * (W + np.swapaxes(W, 1, 2)))[:, -1] > 1 + 1e-7
        s, d, T = s[viol], d[viol], T[viol]
        changed = np.zeros(len(M), bool)
        if len(d) == 0:
            return M, sweep + 1
        order = np.argsort(d, kind='stable')
        d, T = d[order], T[order]
        first = np.r_[0, np.flatnonzero(np.diff(d)) + 1]
        occ = np.arange(len(d)) - np.repeat(first, np.diff(np.r_[first, len(d)]))
        for o in range(occ.max() + 1):
            pick = occ == o
            M[d[pick]] = intersect(M[d[pick]], T[pick])
        targets = np.unique(d)
        M[targets] = bound(M[targets])
        changed[targets] = True
    raise RuntimeError('gradation did not converge in 256 sweeps')


def complexity(M, xyz, tets):
    vol = np.abs(np.einsum('ni,ni->n', np.cross(xyz[tets[:, 1]] - xyz[tets[:, 0]], xyz[tets[:, 2]] - xyz[tets[:, 0]]),
                           xyz[tets[:, 3]] - xyz[tets[:, 0]])) / 6
    dual = np.zeros(len(xyz))
    for c in range(4):
        np.add.at(dual, tets[:, c], vol / 4)
    return float((np.sqrt(np.linalg.det(M)) * dual).sum())


def main(variant, out_path):
    raw = (CASE / 'sensor.bin').read_bytes()
    count = struct.unpack('<Q', raw[:8])[0]
    rec = np.frombuffer(raw[8:], dtype=np.dtype([('id', '<u8'), ('x', '<f8', 3), ('m', '<f8', 9)])).copy()
    assert len(rec) == count
    order = np.argsort(rec['id'])
    assert (rec['id'][order] == np.arange(count)).all()
    xyz = rec['x'][order]
    M = rec['m'][order].reshape(-1, 3, 3).copy()

    lines = (CASE / 'm6.su2').read_text().splitlines()
    i = next(k for k, s in enumerate(lines) if s.startswith('NELEM='))
    ne = int(lines[i].split('=')[1])
    tets = np.array([[int(v) for v in lines[i + 1 + k].split()[1:5]] for k in range(ne)])
    edges = np.unique(np.sort(np.vstack([tets[:, [a, b]] for a in range(4) for b in range(a + 1, 4)]), axis=1), axis=0)

    in_pts, in_tri = read_su2(CASE / 'm6.su2', 'WING3D')
    assert np.array_equal(in_pts, xyz)
    out_pts, out_tri = read_su2(HERE / 'run_P1/frozen_geometry_accepted.su2', 'WING3D')
    in_vn, in_fn = vertex_normals(in_pts, in_tri)
    out_vn, out_fn = vertex_normals(out_pts, out_tri)
    wing = np.unique(in_tri)
    crease = crease_points(len(in_pts), in_tri, in_fn)
    out_used = np.unique(out_tri)
    out_crease = crease_points(len(out_pts), out_tri, out_fn)
    out_smooth = out_used[~out_crease[out_used]]
    samples = np.vstack([in_pts[wing[~crease[wing]]], out_pts[out_smooth]])
    s_normals = np.vstack([in_vn[wing[~crease[wing]]], out_vn[out_smooth]])
    smooth = wing[~crease[wing]]
    kap, dirs, ok = curvature(in_pts[smooth], in_vn[smooth], samples, s_normals)
    pts_g, kap, dirs = smooth[ok], kap[ok], dirs[ok]
    lam = (EDGE / chord(kap)) ** 2                      # (n, 2) tangential eigenvalues
    n = in_vn[pts_g]
    if variant == 'iso':
        G = lam.max(1)[:, None, None] * np.eye(3)[None]
    elif variant == 'cyl':
        # User proposal 2026-12-04: the size away from the wall is the smaller of the two tangential sizes.
        G = (lam[:, 0, None, None] * dirs[:, 0, :, None] * dirs[:, 0, None, :]
             + lam[:, 1, None, None] * dirs[:, 1, :, None] * dirs[:, 1, None, :]
             + lam.max(1)[:, None, None] * n[:, :, None] * n[:, None, :])
    else:
        G = (lam[:, 0, None, None] * dirs[:, 0, :, None] * dirs[:, 0, None, :]
             + lam[:, 1, None, None] * dirs[:, 1, :, None] * dirs[:, 1, None, :]
             + (1 / HMAX ** 2) * n[:, :, None] * n[:, None, :])
    val, vec = np.linalg.eigh(M[pts_g])
    inv = vec / np.sqrt(val)[:, None, :]
    ratio = np.linalg.eigvalsh(np.swapaxes(inv, 1, 2) @ G @ inv)[:, -1]
    finer = ratio > 1 + 1e-7
    c0 = complexity(M, xyz, tets)
    M[pts_g[finer]] = bound(intersect(M[pts_g[finer]], G[finer]))
    c1 = complexity(M, xyz, tets)
    M, sweeps = grade(M, xyz, edges)
    c2 = complexity(M, xyz, tets)
    R = 1 / np.maximum(kap[:, 0], 1e-300)
    le = (xyz[pts_g, 0] - np.tan(np.radians(30)) * xyz[pts_g, 1]) < 0.01
    print(f'variant {variant}: wing points {len(wing)}, crease {crease[wing].sum()}, fitted {len(pts_g)}, '
          f'geometry finer {finer.sum()} ({finer.mean():.2f})')
    print(f'  leading-edge strip points {le.sum()}: R = 1/|k1| quantiles (m) '
          + ' '.join(f'{np.quantile(R[le], f):.4g}' for f in (0, .1, .5, .9, 1)))
    print(f'  geometric unit size along k1 (m) on the strip: median {np.median(chord(kap[le, 0]) / EDGE):.4g}')
    print(f'  complexity: frozen {c0:.0f}, after intersection {c1:.0f}, after gradation {c2:.0f} ({c2 / c0:.2f}x); sweeps {sweeps}')
    rec['m'][order] = M.reshape(-1, 9)
    Path(out_path).write_bytes(raw[:8] + rec.tobytes())


if __name__ == '__main__':
    assert sys.argv[1] in ('aniso', 'iso', 'cyl')
    main(sys.argv[1], sys.argv[2])
