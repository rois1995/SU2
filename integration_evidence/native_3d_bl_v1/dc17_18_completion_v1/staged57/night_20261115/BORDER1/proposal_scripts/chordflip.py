# Structural flip room of the unresolved surface edges (long physical edges of P0c). Read-only.
import sys, gzip, glob, collections, pickle
import numpy as np
N, target, pk = sys.argv[1], sys.argv[2], sys.argv[3]
run = f'{N}/BORDER1/run_P0_{target}_1'
coords = dict(pickle.load(open(pk, 'rb'))['coords'])
cells, rank_of = [], []
for r in range(6):
    for line in gzip.open(f'{run}/b1p0_cells_r{r}.txt.gz', 'rt'):
        a = line.split(); cells.append(tuple(int(x) for x in a[:4])); rank_of.append(r)
inc = collections.defaultdict(list); ranks = collections.defaultdict(set); fu = collections.Counter()
for i, c in enumerate(cells):
    for v in c: inc[v].append(i); ranks[v].add(rank_of[i])
    for k in range(4): fu[tuple(sorted(c[:k] + c[k + 1:]))] += 1
phys = {f for f, k in fu.items() if k == 1}; border = {v for v, s in ranks.items() if len(s) > 1}
longe = {}
for f in glob.glob(f'{run}/b1p0_edges_r*.txt.gz'):
    for line in gzip.open(f, 'rt'):
        a = line.split(); longe.setdefault(tuple(sorted((int(a[0]), int(a[1])))), (float(a[2]), a[3]))
def vol(a, b, c, d):
    a, b, c, d = (np.array(coords[x]) for x in (a, b, c, d)); return float(np.dot(b - a, np.cross(c - a, d - a)))
res = collections.Counter(); ratio = []
for e, (L, why) in longe.items():
    if why != 'physical': continue
    sh = sorted(set(inc[e[0]]) & set(inc[e[1]]))
    pf = sorted({tuple(sorted((e[0], e[1], x))) for i in sh for x in cells[i] if x not in e and tuple(sorted((e[0], e[1], x))) in phys})
    if len(pf) != 2: res['not two faces'] += 1; continue
    if set(e) & border or len({rank_of[i] for i in sh}) > 1: res['border'] += 1; continue
    c = [x for x in pf[0] if x not in e][0]; d = [x for x in pf[1] if x not in e][0]
    if (set(inc[c]) & set(inc[d])) - set(sh): res['c-d exists outside the shell'] += 1; continue
    if not all(v in coords for i in sh for v in cells[i]): res['structural ok, coordinates unknown'] += 1; continue
    ring = collections.defaultdict(list)
    for i in sh:
        o = [x for x in cells[i] if x not in e]; ring[o[0]].append(o[1]); ring[o[1]].append(o[0])
    order = [c]; prev = None
    while order[-1] != d and len(order) <= len(sh) + 1:
        nx = [x for x in ring[order[-1]] if x != prev]
        if not nx: break
        prev = order[-1]; order.append(nx[0])
    old = sum(abs(vol(*cells[i])) for i in sh)
    new = sum(abs(vol(apex, c, order[i], order[i + 1])) for i in range(1, len(order) - 1) for apex in e)
    ok = len(order) == 2 or abs(new - old) <= 1e-9 * old
    pa, pb, pc, pd = (np.array(coords[x]) for x in (e[0], e[1], c, d))
    ratio.append(np.linalg.norm(pc - pd) / np.linalg.norm(pa - pb))
    res[('fan valid' if ok else 'fan not valid', 'shell %d' % len(sh))] += 1
print(f'== {target}: unresolved surface edges {sum(1 for v in longe.values() if v[1] == "physical")}: {dict(res)}')
if ratio: print('  Euclidean |cd|/|ab| of the flip: ' + ' '.join(f'{r:.2f}' for r in sorted(ratio)))
