"""Compare existing column targets with the slope constraint across each triangular panel."""
import csv
import hashlib
from pathlib import Path
import sys

import numpy as np

assert __debug__


def through_edge(p, a, b, ta, tb, slope):
    ab = b - a
    length = np.linalg.norm(ab, axis=1)
    assert (length > 0).all()
    along = np.sum((p - a)*ab, axis=1) / length
    off = np.linalg.norm(np.cross(ab, p - a), axis=1) / length
    s = (tb - ta) / length
    # Minimize T(a) + s*u + slope*hypot(along-u, off) on the opposite edge.
    inner = np.abs(s) < slope
    u = np.where(s > 0, 0., length)
    u[inner] = along[inner] - off[inner]*s[inner]/np.sqrt(slope**2 - s[inner]**2)
    u = np.clip(u, 0., length)
    return ta + s*u + slope*np.hypot(along-u, off), u/length, off, length


def test():
    a = np.zeros((4, 3))
    b = a + [4., 0., 0.]
    p = a + [2., .25, 0.]
    ta, tb = np.zeros(4), np.array([0., .8, 2., -2.])
    v, u, *_ = through_edge(p, a, b, ta, tb, .4)
    assert np.allclose(v[:2], [.1, .4 + .25*np.sqrt(.12)])
    assert np.allclose(u[[0, 2, 3]], [.5, 0., 1.])
    assert np.allclose(through_edge(p, b, a, tb, ta, .4)[0], v)


def compare(root, event, out):
    signed = {file: sha for sha, file in map(str.split, (root/'results.sha256').read_text().splitlines())}
    def rows(name, **kwargs):
        path = root/f'{name}-{event}.csv'
        assert hashlib.sha256(path.read_bytes()).hexdigest() == signed[path.name]
        return np.loadtxt(path, delimiter=',', **kwargs)
    c, stops = rows('columns', skiprows=1), rows('stopping', skiprows=1)
    t = rows('triangles', dtype=int)
    assert len(c) == len(stops) and t.min() == 0 and t.max() + 1 == len(c)
    ids, x, height, target = c[:, 0].astype(int), c[:, 2:5], c[:, 10], c[:, 12]
    reason, depth, kind = stops.T
    predicted = target.copy()
    worst = np.zeros(len(x), int)
    panels = np.zeros(len(t), bool)
    ends = {}
    for r in range(3):
        i, j, k = np.roll(t, r, axis=1).T
        upper, where, off, length = through_edge(x[i], x[j], x[k], target[j], target[k], .4)
        limit = np.maximum(upper, height[i])
        endpoints = np.minimum(target[j] + .4*np.linalg.norm(x[i] - x[j], axis=1),
                               target[k] + .4*np.linalg.norm(x[i] - x[k], axis=1))
        assert np.all(target[i] <= np.maximum(endpoints, height[i]) + 1.e-10*target.max())
        assert np.all(upper <= endpoints + 1.e-10*target.max())
        hits = limit < target[i]*(1. - 1.e-9)
        panels |= hits
        for f in np.flatnonzero(hits):
            v = i[f]
            if limit[f] < predicted[v]:
                predicted[v] = limit[f]
                worst[v] = f
                ends[v] = (j[f], k[f], where[f], off[f], length[f])
    affected = predicted < target
    crease = np.zeros(len(x), bool)
    for v, (a, b, u, d, length) in ends.items():
        crease[v] = kind[a] == kind[b] == 2
        if reason[v] > 1:
            out.writerow([root.name, event, ids[v], int(reason[v]), depth[v], target[v], predicted[v], worst[v],
                          ids[a], ids[b], int(kind[a]), int(kind[b]), u, d, length])
    print(root.name, event, 'panels', panels.sum(), len(t), 'vertices', affected.sum(), len(c),
          'min ratio', (predicted/target).min())
    for group in [reason == 1, reason == 2, reason == 3, reason == 4, depth < .5*target]:
        print(int(group.sum()), *(int((group & metric).sum()) for metric in
             (affected, predicted < .5*target, crease, crease & (predicted < .5*target))))


if __name__ == '__main__':
    test()
    with Path(sys.argv[1]).open('w') as stream:
        out = csv.writer(stream, lineterminator='\n')
        out.writerow('case event wall reason depth target through_edge panel a b kind_a kind_b u altitude edge'.split())
        for name in sys.argv[2:]:
            for event in (1, 2):
                compare(Path(name), event, out)
