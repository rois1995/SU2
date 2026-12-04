"""QC3: where are the bad cells that the engine receives (QC3_ENGINE rows of a probe run), and what target do they see?
Per bad cell: location (leading-edge strip x - tan30 y < 0.01, wing distance), surface vertex count, shortest metric edge,
and at the nearest input point: the target anisotropy sqrt(lmax/lmin) of the given sensor, and whether the geometric size
changed the target there (sensor differs from FP0 case B by more than 1e-12 relative).
Usage: where_bad.py <run dir> <sensor.bin used by the run>."""
import collections
import re
import sys
from pathlib import Path

import numpy as np

from size_check import read_su2, nearest, quart, NIGHT


def read_sensor(path):
    raw = Path(path).read_bytes()
    rec = np.frombuffer(raw[8:], dtype=np.dtype([('id', '<u8'), ('x', '<f8', 3), ('m', '<f8', 9)]))
    order = np.argsort(rec['id'])
    return rec['x'][order], rec['m'][order].reshape(-1, 3, 3)


case, sensor = Path(sys.argv[1]), sys.argv[2]
rows = []
for r in range(6):
    text = (case / f'rank_output/1/rank.{r}/stderr').read_text(errors='replace')
    text = re.sub(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<std(?:err|out)>:', '', text)
    for line in text.splitlines():
        line = re.sub(r'^.*?(QC3_)', r'\1', line)
        if line.startswith('QC3_ENGINE '):
            d = dict(re.findall(r'(\w+)=(\S+)', line))
            rows.append((r, *[float(x) for x in d['c'].split(',')], int(d['surface']), float(d['lmin']),
                         float(d['q']), float(d['j'])))
a = np.array(rows)
c = a[:, 1:4]
xyz, M = read_sensor(sensor)
_, M0 = read_sensor(NIGHT / 'FP0/cases/B/sensor.bin')
near = nearest(xyz, c)
val = np.linalg.eigvalsh(M[near])
aniso = np.sqrt(val[:, 2] / val[:, 0])
changed = np.abs(M[near] - M0[near]).max((1, 2)) > 1e-12 * np.abs(M0[near]).max((1, 2))
wing_pts, wing_tri = read_su2(NIGHT / 'FP0/cases/B/m6.su2', 'WING3D')
wing = wing_pts[np.unique(wing_tri)]
dwing = np.linalg.norm(wing[nearest(wing, c)] - c, axis=1)
xle = c[:, 0] - np.tan(np.radians(30)) * c[:, 1]
print(f'{case.name}: engine-bad cells {len(a)} (by rank {dict(collections.Counter(a[:, 0].astype(int)))})')
print(f'  leading-edge strip (x - tan30 y < 0.01): {np.mean(xle < 0.01):.2f}; surface vertices >0: {np.mean(a[:, 4] > 0):.2f};'
      f' target changed by the geometric size at the nearest point: {np.mean(changed):.2f}')
print('  surface vertex count:', dict(sorted(collections.Counter(a[:, 4].astype(int)).items())))
print('  distance to the wing (m)   ', quart(dwing))
print('  span y (m)                 ', quart(c[:, 1]))
print('  x - tan30 y (m)            ', quart(xle))
print('  target anisotropy          ', quart(aniso))
print('  shortest metric edge       ', quart(a[:, 5]))
print('  q / J                      ', quart(a[:, 6]), '|', quart(a[:, 7]))
for name, sel in (('changed target', changed), ('unchanged target', ~changed)):
    if sel.any():
        print(f'  {name} ({sel.sum()}): anisotropy p50 {np.median(aniso[sel]):.3g}, wing distance p50 {np.median(dwing[sel]):.3g},'
              f' strip {np.mean(xle[sel] < 0.01):.2f}, surface {np.mean(a[sel, 4] > 0):.2f}')
