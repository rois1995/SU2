"""Look for folding of linearly swept BL panels, separately from tet orientation."""
import csv
from pathlib import Path
import sys
import numpy as np
from stars_at_end import dtype, neighbour
assert __debug__


def minimum(p, q):
    # At fixed time the normal velocity is affine on the triangle.
    # At a corner the oriented flux is quadratic in time.
    v = q - p
    a, b = p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]
    x, y = v[:, 1] - v[:, 0], v[:, 2] - v[:, 0]
    def flux(normal):
        return np.einsum('ijk,ik->ij', v, normal)
    c = flux(np.cross(a, b))
    linear = flux(np.cross(x, b) + np.cross(a, y))
    quadratic = flux(np.cross(x, y))
    t = np.where(quadratic + linear < 0., 1., 0.)
    np.divide(-linear, 2 * quadratic, out=t, where=quadratic > 0.)
    np.clip(t, 0., 1., out=t)
    per_corner = c + t * (linear + t * quadratic)
    i = np.arange(len(t))
    j = per_corner.argmin(axis=1)
    scale = np.linalg.norm(np.cross(a, b), axis=1) * np.linalg.norm(v[i, j], axis=1)
    assert np.all(scale > 0.)
    return per_corner[i, j] / scale, t[i, j]


def check():
    p = np.array([[[0., 0., 0.], [1., 0., 0.], [0., 1., 0.]]])
    q = p + [0., 0., 1.]
    assert minimum(p, q)[0][0] == 1.
    q[:, :, :2] *= -1.
    assert minimum(p, q) == (0., .5)
    q[:, 1, 0] = -2.
    value, t = minimum(p, q)
    assert np.allclose([value[0], t[0]], [-1. / 24, 5. / 12])
    assert np.allclose(minimum(p * 7., q * 7.), (value, t))


def study(root, event, out):
    def read(name, kind):
        return np.concatenate([np.fromfile(root / f'{name}-{event}-{i}.bin', kind) for i in range(6)])
    def table(name, **options):
        return np.loadtxt(root / f'{name}-{event}.csv', delimiter=',', **options)
    col = table('columns', skiprows=1)
    face = table('triangles', dtype=int)
    r = read('neighbours', neighbour)
    d = read('failed', dtype)
    full = (r['corner'] < 3).all(axis=1) & (r['k'] > 0)
    full &= (r['station'].min(axis=1) + 1 == r['k']) & (r['station'].max(axis=1) == r['k'])
    row = r[full]
    key = row['panel'].astype(np.int64) * 256 + row['k']
    code, owner = np.unique(key, return_inverse=True)
    owner = owner.ravel()
    node = 2 * row['corner'] + (row['station'] == row['k'][:, None])
    slot = 6 * owner[:, None] + node
    ids = np.full(6 * len(code), -1, np.int64)
    ids[slot] = row['v']
    assert np.array_equal(ids[slot], row['v'])
    pts = np.empty((len(ids), 3))
    pts[slot] = row['p']
    assert np.array_equal(pts[slot], row['p'])
    complete = (ids.reshape(-1, 6) >= 0).all(axis=1)
    print('observed', len(code), 'complete', sum(complete))
    pos = pts.reshape(-1, 3, 2, 3)[complete]
    panel, k = divmod(code[complete], 256)
    c = col[face[panel]]
    assert (c[:, :, 13] >= k[:, None]).all()
    def regular(level):
        first, growth = c[:, :, 10], c[:, :, 21]
        depth = np.minimum(c[:, :, 12], first * np.expm1(level[:, None] * np.log(growth)) / (growth - 1.))
        start = np.minimum(depth, first)
        m = c[:, :, 20]
        length = m * start + np.minimum(m, 2.85) * (depth - start)
        return c[:, :, 2:5] + length[:, :, None] * c[:, :, 17:20]
    old, _ = minimum(regular(k - 1), regular(k))
    new, t = minimum(pos[:, :, 0], pos[:, :, 1])
    severe = (d['q'] < .05) | (d['J'] < .0125)
    touched = np.isin(row['id'], d['id'][severe])
    flagged = np.bincount(owner[touched], minlength=len(code))[complete]
    assert np.isfinite(np.r_[old, new]).all()
    print('negative nominal/final', sum(old < 0.), sum(new < 0.), 'both', sum((old < 0.) & (new < 0.)),
          'interior minimum', sum((new < 0.) & (t > 0.) & (t < 1.)), 'min', new.min())
    print('severe covered', sum(flagged), 'in negative', sum(flagged[new < 0.]))
    with out.open('x') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(['panel', 'level', 'nominal', 'actual', 'at', 'severe'])
        for i in np.flatnonzero((old < 0.) | (new < 0.) | (flagged > 0)):
            writer.writerow([panel[i], k[i], old[i], new[i], t[i], flagged[i]])


if __name__ == '__main__':
    check()
    if sys.argv[1:]:
        study(Path(sys.argv[1]), int(sys.argv[2]), Path(sys.argv[3]))
