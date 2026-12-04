"""CS1 offline check, part 2 (read-only). On donor edges the core endpoint formula equals the engine integral exactly
(part 1). Here: arbitrary segments near the wing (as the core builds them), each scaled so that its CORE length
(endpoint formula, endpoint tensors sampled P1 from the donor) is 1.5, i.e. accepted by the core (limit 1.8). Engine length =
integral of |d|_M over 64 Gauss points, M sampled P1 in the donor tet that holds each point (FrozenField::EdgeLength).
Usage: length_check2.py <sensor.bin> [...]."""
import sys
import numpy as np
from geo_sensor import CASE
from size_check import read_su2, nearest

rng = np.random.default_rng(1)
lines = (CASE / 'm6.su2').read_text().splitlines()
i = next(k for k, s in enumerate(lines) if s.startswith('NELEM='))
tets = np.array([[int(v) for v in lines[i + 1 + k].split()[1:5]] for k in range(int(lines[i].split('=')[1]))])
gx, gw = np.polynomial.legendre.leggauss(64); gt = 0.5 * (gx + 1); gw = 0.5 * gw


class Locator:
    def __init__(self, xyz, tets, h=0.006):
        self.xyz, self.tets, self.h = xyz, tets, h
        P = xyz[tets]; self.lo = P.min(1); hi = P.max(1)
        self.T = np.linalg.inv(np.stack([P[:, 1] - P[:, 0], P[:, 2] - P[:, 0], P[:, 3] - P[:, 0]], 2))
        self.grid = {}
        a = np.floor(self.lo / h).astype(int); b = np.floor(hi / h).astype(int)
        for t in range(len(tets)):
            for x in range(a[t, 0], b[t, 0] + 1):
                for y in range(a[t, 1], b[t, 1] + 1):
                    for z in range(a[t, 2], b[t, 2] + 1):
                        self.grid.setdefault((x, y, z), []).append(t)

    def weights(self, p):
        cand = np.array(self.grid.get(tuple(np.floor(p / self.h).astype(int)), []))
        if len(cand) == 0:
            return None
        lam = np.einsum('nij,nj->ni', self.T[cand], p - self.xyz[self.tets[cand, 0]])
        w = np.c_[1 - lam.sum(1), lam]
        k = np.argmax(w.min(1))
        return (self.tets[cand[k]], w[k]) if w[k].min() > -1e-9 else None


def sample(loc, M, p):
    r = loc.weights(p)
    return None if r is None else np.einsum('k,kij->ij', r[1], M[r[0]])


def endpoint_len(d, Ma, Mb):
    f, l = np.sqrt(d @ Ma @ d), np.sqrt(d @ Mb @ d); big = max(f, l); r = min(f, l) / big
    return big * (2 / 3) * (1 + r + r * r) / (1 + r)


wp, wt = read_su2(CASE / 'm6.su2', 'WING3D'); wing = wp[np.unique(wt)]
for path in sys.argv[1:]:
    raw = open(path, 'rb').read()
    rec = np.frombuffer(raw[8:], dtype=np.dtype([('id', '<u8'), ('x', '<f8', 3), ('m', '<f8', 9)]))
    o = np.argsort(rec['id']); xyz = rec['x'][o]; M = rec['m'][o].reshape(-1, 3, 3)
    dist = np.linalg.norm(wing[nearest(wing, xyz)] - xyz, axis=1)
    keep = tets[(dist[tets] < 0.04).all(1)]
    loc = Locator(xyz, keep)
    near_le = np.flatnonzero((dist < 0.02) & (dist > 0.0005) & ((xyz[:, 0] - np.tan(np.radians(30)) * xyz[:, 1]) < 0.03))
    ratios = []
    for _ in range(3000):
        p0 = xyz[rng.choice(near_le)] + rng.normal(0, 0.002, 3)
        u = rng.normal(size=3); u /= np.linalg.norm(u)
        Mp = sample(loc, M, p0)
        if Mp is None:
            continue
        L = 1.5 / np.sqrt(u @ Mp @ u)
        ok = True
        for _ in range(4):
            q = p0 + L * u; Mq = sample(loc, M, q)
            if Mq is None:
                ok = False; break
            L *= 1.5 / endpoint_len(L * u, Mp, Mq)
        q = p0 + L * u; Mq = sample(loc, M, q)
        if not ok or Mq is None:
            continue
        d = q - p0; lc = endpoint_len(d, Mp, Mq)
        Ms = [sample(loc, M, p0 + t * d) for t in gt]
        if any(m is None for m in Ms):
            continue
        le = sum(w * np.sqrt(max(d @ m @ d, 0)) for w, m in zip(gw, Ms))
        ratios.append(le / lc)
    r = np.array(ratios)
    print(f'{path}: segments {len(r)}; engine/core p50 p90 p99 max = '
          + ' '.join(f'{np.quantile(r, f):.3f}' for f in (.5, .9, .99, 1))
          + f'; engine > 1.8 (core 1.5): {np.mean(r * 1.5 > 1.8):.3f}')
