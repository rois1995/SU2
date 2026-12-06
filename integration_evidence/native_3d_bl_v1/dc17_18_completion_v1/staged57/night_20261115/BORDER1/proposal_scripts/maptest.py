import sys, gzip, glob
run = sys.argv[1]
cells = set(); ids = set()
for f in glob.glob(run + '/b1p0_cells_r*.txt.gz'):
    for line in gzip.open(f, 'rt'):
        a = line.split(); k = tuple(int(x) for x in a[:4]); cells.add(k); ids.update(k)
P = sorted(ids)
print('probe cells', len(cells), 'probe points', len(P), 'min', P[0], 'max', P[-1])
fin = []; pts = []
with open(run + '/frozen_geometry_accepted.su2') as fh:
    mode = None; n = 0
    for line in fh:
        if line.startswith('NELEM='): mode = 'e'; n = int(line.split('=')[1]); continue
        if line.startswith('NPOIN='): mode = 'p'; n = int(line.split('=')[1].split()[0]); continue
        if line.startswith('NMARK='): break
        if mode == 'e' and n > 0:
            a = line.split(); fin.append(tuple(sorted(int(x) for x in a[1:5]))); n -= 1
        elif mode == 'p' and n > 0:
            a = line.split(); pts.append((float(a[0]), float(a[1]), float(a[2]))); n -= 1
print('final cells', len(fin), 'points', len(pts))
idx = {p: i for i, p in enumerate(P)}
fs = set(fin)
hit = sum(1 for c in cells if tuple(sorted(idx[x] for x in c)) in fs)
print('monotone-map hits', hit)
