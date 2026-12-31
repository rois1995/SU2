"""Separate wall geometry, first height and metric changes on consecutive signed bases."""
from pathlib import Path
import csv
import sys

import numpy as np
from apices import load, norm
from foot import bounds

assert __debug__


def ceilings(x, h, travel, metric, tol):
    """Best upper bounds across all seven admissible apex tensors, without using an apex."""
    i, j = np.tril_indices(3, -1)
    edge = x[:, i] - x[:, j]
    area = norm(np.cross(edge[:, 0], edge[:, 1]))
    mid = x + .5 * h[:, :, None] * travel
    n = np.cross(mid[:, 1] - mid[:, 0], mid[:, 2] - mid[:, 0])
    n /= norm(n)[:, None]
    m = metric[:, :, [0, 1, 2, 1, 3, 4, 2, 4, 5]].reshape(-1, 3, 3, 3)
    gain = np.maximum(0., 1 / h**2 - 1 / np.einsum('bi,bkij,bj->bk', n, np.linalg.inv(m), n))
    normal = np.einsum('bki,bi->bk', edge, n)
    best = np.zeros((len(x), 2))
    for w in np.vstack((np.eye(3), (1 - np.eye(3)) / 2, np.full(3, 1/3))):
        a = np.einsum('k,bkij->bij', (1 + w) / 4, m)
        g = gain @ ((1 + w) / 4)
        det = np.linalg.det(a) * (1 + g * np.einsum('bi,bij,bj->b', n, np.linalg.inv(a), n))
        # Express the base Gram matrix as three spatial products and the rank-one increment.
        gram = edge @ a @ edge.transpose(0, 2, 1) + g[:, None, None] * normal[:, :, None] * normal[:, None]
        lengths2 = gram.diagonal(axis1=1, axis2=2)
        base = np.sqrt(lengths2[:, 0] * lengths2[:, 1] - gram[:, 0, 1]**2)
        height = area * h.mean(axis=1) * np.sqrt(det) / base
        for k, (low, high) in enumerate(((height * (1-tol), height * (1+tol)), (0., np.inf))):
            q, jac = bounds(base, lengths2, low, high)
            best[:, k] = np.maximum(best[:, k], np.minimum(q/.2, jac/.05))
    assert np.isfinite(best).all() and (best[:, 1] >= best[:, 0] - 1.e-10).all()
    return best


def selfcheck():
    base = np.array([[0., 0., 0.], [1., 0., 0.], [0., 1., 0.]])
    x = np.stack((base, base * .01, base * [1., .001, 1.]))
    m = np.broadcast_to([1., 0., 0., 1., 0., 1.], (3, 3, 6))
    b = ceilings(x, np.full((3, 3), .001), np.broadcast_to([0., 0., 1.], x.shape), m, .1)
    assert (b >= 1).tolist() == [[True, True], [False, True], [False, False]]


def dimensions(x, metrics):
    a, b = x[1:] - x[0]
    area = norm(np.cross(a, b))
    span = np.sort(norm(x - np.roll(x, 1, axis=0)))
    angle = np.degrees(np.arcsin(area / (span[-1] * span[-2])))
    m = metrics.mean(axis=0)[[0, 1, 2, 1, 3, 4, 2, 4, 5]].reshape(3, 3)
    gram = (x[1:] - x[0]) @ m @ (x[1:] - x[0]).T
    return angle, area/span[-1], span[-1], np.sqrt(np.linalg.det(gram))


def read(root, event):
    t, c, _, p, traces, nodes, _ = load(root, event)
    ids = p['id']
    at = np.searchsorted(nodes['id'], ids)
    assert np.array_equal(nodes['id'][at], ids)
    tol, = [float(s.split('=')[1]) for s in (root/'run.cfg').read_text().splitlines()
            if s.startswith('ADAP_BL_FIRST_HEIGHT_TOL=')]
    m = nodes['metric'][at]
    travel = c[:, 17:20] * c[:, 20:21]
    x = c[:, 2:5]
    marks = np.loadtxt(root/f'panels-{event}.csv', dtype=int)
    names = [r[0] for r in csv.reader((root/f'markers-{event}.csv').open())]
    def measure(faces, metrics):
        return ceilings(x[faces], c[faces, 10], travel[faces], metrics, tol)
    b = np.concatenate([measure(f, m[f]) for f in np.array_split(t, 16)])
    selected = np.flatnonzero(b[:, 0] < 1 - 2.e-6)
    print(event, 'total', len(t), 'limited', len(selected), 'min', b[:, 0].argmin(), b[:, 0].min())
    limited = {}
    for index in selected:
        u = t[index]
        ordered = tuple(sorted(u))
        protected = sum(tuple(sorted((ids[i], ids[j]))) in traces for i, j in zip(u, np.roll(u, 1)))
        limited[ordered] = (index, names[marks[index]], *b[index], int(sum(p['dim'][u] == 2)), protected,
                            *dimensions(x[u], m[u]))
    assert len(limited) == len(selected)
    return t, x, m, limited, measure


def compare(root, target):
    a, x, _, old, measure = read(root, 1)
    t, y, metric, new, _ = read(root, 2)
    index = {tuple(p): j for j, p in enumerate(y)}
    assert len(index) == len(y) and len(set(map(tuple, x))) == len(x)
    matches = np.array([index.get(tuple(p), -1) for p in x])
    faces = {tuple(sorted(u)) for u in t}
    assert len(faces) == len(t)
    print('identical positions', sum(matches >= 0), 'of', len(x),
          'same panels', sum(tuple(sorted(u)) in faces for u in matches[a]))
    common = [u for u in old if min(matches[list(u)]) >= 0]
    moved = {}
    if common:
        f = a[[old[u][0] for u in common]]
        moved = dict(zip(common, measure(f, metric[matches[f]])[:, 0]))
    with target.open('w') as stream:
        out = csv.writer(stream, lineterminator='\n')
        out.writerow(('event panel marker bound free_height dim2 traces min_angle altitude longest metric_area2 '
                      'remaining same_face metric2 limited2 area2_metric2').split())
        for u, row in old.items():
            v = tuple(sorted(matches[list(u)]))
            area = dimensions(x[list(u)], metric[list(v)])[-1] if min(v) >= 0 else ''
            out.writerow([1, *row, sum(i >= 0 for i in v), int(v in faces), moved.get(u, ''),
                          int(v in new) if v in faces else '', area])
        for row in new.values():
            out.writerow([2, *row, '', '', '', '', ''])


if __name__ == '__main__':
    selfcheck()
    compare(Path(sys.argv[1]), Path(sys.argv[2]))
