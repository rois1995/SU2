"""Replay support and diagonal predicates on SU2BLBAS v1 with entity atlas schema 9."""
from collections import Counter
import csv
from itertools import combinations
from pathlib import Path
import struct
import sys

import numpy as np

from stars import sidecar, vol6


def atlas(path, nodes, cells):
    offset = 48 + 80 * (len(nodes) + len(cells))
    with path.open('rb') as f:
        f.seek(offset)
        magic, schema, version, epoch, nv, nf, policy, size, tol = struct.unpack('<8Qd', f.read(72))
        assert magic == 0x4e41544956454138 and schema == 9 and epoch and policy == 0 and tol > 0
        assert f.tell() + 72 * nv + 32 * nf + size == path.stat().st_size
        points = np.fromfile(f, dtype=[('id', '<u8'), ('xyz', '<f8', 3), ('feature', '<u8'),
                                      ('version', '<u8'), ('dim', '<u8'), ('uv', '<f8', 2)], count=nv)
        assert np.all(points['id'][1:] > points['id'][:-1])
        indices = np.searchsorted(nodes['id'], points['id'])
        assert np.array_equal(nodes['id'][indices], points['id'])
        assert np.array_equal(nodes['xyz'][indices], points['xyz'])
        f.seek(32 * nf, 1)
        tag, _, _, _, roles, features, corners, bodies, sheets, count, partitions = struct.unpack('<3Qd7Q', f.read(88))
        assert tag == 1 and partitions == 0
        f.seek(8 * (2 * roles + 3 * features + corners + 2 * bodies + 2 * sheets), 1)
        traces = set()
        for _ in range(count):
            a, b, pieces = struct.unpack('<3Q', f.read(24))
            assert a < b and pieces and (a, b) not in traces
            traces.add((a, b))
            for _ in range(pieces):
                f.seek(8, 1)
                for _ in range(5):
                    sign, num, den = struct.unpack('<3Q', f.read(24))
                    assert sign <= 1 and den
                    f.seek(8 * (num + den), 1)
        assert f.tell() == path.stat().st_size
    print('boundary', nv, 'faces', nf, 'mapped version', version, 'feature traces', len(traces))
    return points, traces


def main(path):
    _, nodes, cells = sidecar(path)
    points, traces = atlas(path, nodes, cells)
    rows = list(csv.DictReader(open('stars.csv')))
    diagonals = {tuple(sorted(map(int, row['opposite'].split()))) for row in rows}
    ids = {x for e in diagonals for x in e}
    mask = np.isin(cells['v'], np.array(sorted(ids), dtype='u8')).sum(axis=1) >= 2
    existing = {e for tet in cells['v'][mask] for e in combinations(sorted(ids.intersection(map(int, tet))), 2)
                if e in diagonals}

    def coord(v):
        i = np.searchsorted(nodes['id'], np.uint64(v))
        assert nodes['id'][i] == v
        return nodes['xyz'][i]

    def binding(v):
        i = np.searchsorted(points['id'], np.uint64(v))
        if i == len(points) or points['id'][i] != v:
            return 'inside'
        p = points[i]
        return '%d/%d/%d' % (p['version'], p['dim'], p['feature'])

    groups = Counter()
    with open('supports.csv', 'w', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow('a b face ratio binding_a binding_b traced surface_apex diagonal_exists flip_min6'.split())
        for row in rows:
            a, b = int(row['a']), int(row['b'])
            c, d = map(int, row['opposite'].split())
            x, y = map(int, row['apex'].split())
            ratio = float(row['max_over_tol'])
            surface = any(binding(v) != 'inside' for v in (x, y))
            diagonal = tuple(sorted((c, d))) in existing
            traced = (a, b) in traces
            flip = None
            if x == y:
                # The two original half-faces must induce opposite directions on their shared edge.
                u, v, w, z, apex = map(coord, (a, b, c, d, x))
                if vol6(u, v, w, apex) < 0:
                    u, v = v, u
                assert vol6(u, v, w, apex) > 0 and vol6(v, u, z, apex) > 0
                flip = float(min(vol6(w, u, z, apex), vol6(z, v, w, apex)))
            groups[ratio > 10, traced, surface, diagonal, 'multi' if flip is None else 'positive' if flip > 0 else 'bad'] += 1
            writer.writerow([a, b, row['face'], ratio, binding(a), binding(b), int(traced), int(surface),
                             int(diagonal), flip])
    print('groups (above 10x, traced, boundary apex, existing alternate diagonal, bare flip signs)')
    for group, n in sorted(groups.items(), reverse=True):
        print(group, n)
    vertices = [int(r['abc'[int(r['sample']) - 1]]) for r in csv.DictReader(open('witness.csv'))
                if 1 <= int(r['sample']) <= 3]
    print('vertex winners', len(vertices), 'distinct', len(set(vertices)),
          'version/dim/feature', Counter(map(binding, set(vertices))))
    for key in sorted(set(map(binding, vertices))):
        version, dim, feature = map(int, key.split('/'))
        mask = (points['version'] == version) & (points['dim'] == dim) & (points['feature'] == feature)
        ids = set(map(int, points['id'][mask]))
        ends = {v for pair in traces if ids.intersection(pair) for v in pair if v not in ids}
        print('support', key, 'points', len(ids), 'witness x-range',
              min(coord(i)[0] for i in ids.intersection(vertices)), max(coord(i)[0] for i in ids.intersection(vertices)))
        for i in sorted(ends):
            print('trace endpoint', i, binding(i), *coord(i))


if __name__ == '__main__':
    main(Path(sys.argv[1]))
