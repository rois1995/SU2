# Follow the spoke blocker chain of each refused long edge (LEPP path) to its terminal; classify bad cells.
import sys, gzip, glob, collections, pickle
N, target, pk = sys.argv[1], sys.argv[2], sys.argv[3]
run = f'{N}/BORDER1/run_P0_{target}_1'
C = collections.Counter
longe = {}
for f in sorted(glob.glob(f'{run}/b1p0_edges_r*.txt.gz')):
    r = int(f.split('_r')[-1].split('.')[0])
    for line in gzip.open(f, 'rt'):
        a = line.split(); e = tuple(sorted((int(a[0]), int(a[1]))))
        row = dict(L=float(a[2]), why=a[3], rank=r)
        if a[3] == 'refused':
            row.update(spoke=a[4] == '1', blocker=tuple(sorted((int(a[5]), int(a[6])))), bl=float(a[7]), bring=a[8], rim=a[9] == '1')
        longe.setdefault(e, row)
print(f'== {target}: long edges {len(longe)}')
if not longe: sys.exit()
ref = [r for r in longe.values() if r['why'] == 'refused']
print('  refused: blocker ring', dict(C(r['bring'] for r in ref)), 'blocker in long list', sum(r['blocker'] in longe for r in ref),
      'blocker reason', dict(C(longe[r['blocker']]['why'] if r['blocker'] in longe else 'not long' for r in ref)))
def terminal(e):
    seen = []
    while True:
        r = longe.get(e)
        if r is None: return 'blocker not long (<=1.8)', len(seen)
        if r['why'] != 'refused': return r['why'], len(seen)
        if not r['spoke']: return 'refused, no spoke', len(seen)
        if e in seen: return 'cycle', len(seen)
        seen.append(e); e = r['blocker']
term = {e: terminal(e) for e, r in longe.items()}
print('  LEPP terminal of each long edge:', dict(C(t for t, _ in term.values())))
print('  path length:', dict(C(min(n, 5) for _, n in term.values())))
shp = pickle.load(open(pk.replace('coords_', 'shape_'), 'rb'))
t = collections.defaultdict(lambda: [0, 0])
for key, (ms, lg, reached, full) in shp.items():
    es = [tuple(sorted((key[i], key[j]))) for i in range(4) for j in range(i + 1, 4)]
    ts = sorted({term[e][0] for e in es if e in longe})
    k = '+'.join(ts) if ts else 'no own long edge'
    t[k][0] += 1; t[k][1] += reached
print('  bad cells by the LEPP terminals of their own long edges: ' + '; '.join(f'{k}: {n} (reached {m})' for k, (n, m) in sorted(t.items(), key=lambda kv: -kv[1][0])))
