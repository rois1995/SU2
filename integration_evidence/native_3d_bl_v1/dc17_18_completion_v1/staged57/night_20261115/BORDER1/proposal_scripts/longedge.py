# PROPOSAL_STUDY: long edges, evaluation coverage and implied-metric shape of the bad cells (read-only).
# argv: N folder, target, coords pickle
import sys, gzip, glob, re, math, pickle, collections
import numpy as np
N, target, pk = sys.argv[1], sys.argv[2], sys.argv[3]
run = f'{N}/BORDER1/run_P0_{target}_1'
C = collections.Counter
coords = dict(pickle.load(open(pk, 'rb'))['coords'])
cells, rank_of = [], []
for r in range(6):
    for line in gzip.open(f'{run}/b1p0_cells_r{r}.txt.gz', 'rt'):
        a = line.split(); cells.append(tuple(int(x) for x in a[:4])); rank_of.append(r)
inc = collections.defaultdict(list)
ranks_of = collections.defaultdict(set)
for i, c in enumerate(cells):
    for v in c: inc[v].append(i); ranks_of[v].add(rank_of[i])
border = {v for v, s in ranks_of.items() if len(s) > 1}
faceuse = C()
for c in cells:
    for k in range(4): faceuse[tuple(sorted(c[:k] + c[k + 1:]))] += 1
surf = {v for f, n in faceuse.items() if n == 1 for v in f}
longe = {}
for f in glob.glob(f'{run}/b1p0_edges_r*.txt.gz'):
    for line in gzip.open(f, 'rt'):
        a = line.split(); longe[tuple(sorted((int(a[0]), int(a[1]))))] = (float(a[2]), a[3])
long_at = collections.defaultdict(list)
for e in longe: long_at[e[0]].append(e); long_at[e[1]].append(e)
bad = []
for r in range(6):
    for line in open(f'{run}/b1p0_badcells_r{r}.txt'):
        a = line.split()
        bad.append(dict(rank=r, key=tuple(int(x) for x in a[:4]), reached=a[9] == '1' or a[10] == '1',
                        full=a[11] == '1' and a[12] == '1', cls=[int(x) for x in a[5:9]]))
# coordinates closed by the GQC centroid (as classify.py)
gqc = {}
for f in glob.glob(f'{N}/GQC/run_{target}/rank_output/1/rank.*/stdout'):
    for line in open(f, errors='replace'):
        if 'GQC_P2 ' not in line: continue
        d = dict(re.findall(r'(\w+)=(\S+)', line.split('GQC_P2 ', 1)[1]))
        if d.get('stage') != '0' or not all(k in d for k in ('debt', 'q', 'j', 'x', 'y', 'z', 'rank')): continue
        gqc[(int(d['rank']), float('%.9g' % float(d['debt'])))] = d
debts = {}
for r in range(6):
    for line in open(f'{run}/b1p0_badcells_r{r}.txt'):
        a = line.split(); debts[(r, tuple(int(x) for x in a[:4]))] = float(a[4])
for b in bad:
    b['g'] = gqc.get((b['rank'], float('%.9g' % debts[(b['rank'], b['key'])])))
added = 1
while added:
    added = 0
    for b in bad:
        g = b['g']; unk = [v for v in b['key'] if v not in coords]
        if not g or len(unk) != 1: continue
        kn = [coords[v] for v in b['key'] if v in coords]
        coords[unk[0]] = tuple(4 * float(g[k]) - sum(p[i] for p in kn) for i, k in enumerate('xyz'))
        added += 1

def edges_of(c): return [tuple(sorted((c[i], c[j]))) for i in range(4) for j in range(i + 1, 4)]
print(f'== {target}: long edges {len(longe)} {dict(C(v[1] for v in longe.values()))}; bad cells {len(bad)}')
full = [b for b in bad if b['full']]
print(f'  fully evaluated bad cells {len(full)}, reached {sum(b["reached"] for b in full)}; '
      f'not fully evaluated {len(bad) - len(full)}, reached {sum(b["reached"] for b in bad if not b["full"])}')
t = collections.defaultdict(lambda: [0, 0, 0, 0])
for b in bad:
    c = b['key']
    own = any(e in longe for e in edges_of(c))
    near = any(long_at[v] for v in c)
    free_near = any(long_at[v] for v in c if v not in surf and v not in border)
    k = ('own long edge' if own else 'vertex on a long edge' if near else 'no long edge')
    t[k][0] += 1; t[k][1] += b['reached']; t[k][2] += b['full']; t[k][3] += b['reached'] and b['full']
    b['long'] = k
for k, (n, m, f, fm) in t.items():
    print(f'  {k}: {n} (reached {m}; fully evaluated {f}, of these reached {fm})')

# implied metric of the neighbourhood: for each cell of the vertex stars (not the bad cell, not another bad cell),
# the unique M with unit edges (6 linear equations); log-Euclidean mean of the positive definite ones.
badkeys = {b['key'] for b in bad}
def implied(c):
    P = [np.array(coords[v]) for v in c]
    A = [];
    for i in range(4):
        for j in range(i + 1, 4):
            e = P[j] - P[i]
            A.append([e[0]**2, e[1]**2, e[2]**2, 2*e[0]*e[1], 2*e[0]*e[2], 2*e[1]*e[2]])
    try: m = np.linalg.solve(np.array(A), np.ones(6))
    except np.linalg.LinAlgError: return None
    M = np.array([[m[0], m[3], m[4]], [m[3], m[1], m[5]], [m[4], m[5], m[2]]])
    w, V = np.linalg.eigh(M)
    if w.min() <= 0: return None
    return V @ np.diag(np.log(w)) @ V.T
def neighbourhood_metric(c):
    logs = []
    seen = set()
    for v in c:
        for i in inc[v]:
            if i in seen: continue
            seen.add(i)
            cc = cells[i]
            if tuple(sorted(cc)) in badkeys or not all(x in coords for x in cc): continue
            L = implied(cc)
            if L is not None: logs.append(L)
    if len(logs) < 6: return None, len(logs)
    L = sum(logs) / len(logs)
    w, V = np.linalg.eigh(L)
    return V @ np.diag(np.exp(w)) @ V.T, len(logs)
def classify(P):
    E = {(i, j): np.linalg.norm(P[i] - P[j]) for i in range(4) for j in range(i + 1, 4)}
    lmax = max(E.values())
    vol = abs(np.dot(P[1] - P[0], np.cross(P[2] - P[0], P[3] - P[0]))) / 6
    s2 = sum(l * l for l in E.values())
    q = 12 * (3 * vol) ** (2 / 3) / s2
    dih = {}
    for (i, j) in E:
        k, l = [m for m in range(4) if m not in (i, j)]
        e = P[j] - P[i]; n1 = np.cross(e, P[k] - P[i]); n2 = np.cross(e, P[l] - P[i])
        dih[(i, j)] = math.degrees(math.acos(max(-1, min(1, np.dot(n1, n2) / (np.linalg.norm(n1) * np.linalg.norm(n2))))))
    short = [e for e, l in E.items() if l < 0.3 * lmax]
    large = [e for e, a in dih.items() if a > 150]
    if len(short) == 1: return 'needle', q
    if len(short) >= 2: return 'wedge', q
    if any(set(a).isdisjoint(b) for a in large for b in large): return 'sliver', q
    if len(large) >= 2: return 'cap', q
    if len(large) == 1: return 'spade', q
    return ('round' if q > 0.3 else 'flat'), q
agree = []; tab = collections.defaultdict(lambda: [0, 0]); tab2 = collections.defaultdict(lambda: [0, 0])
for b in bad:
    c = b['key']
    if not all(v in coords for v in c): b['mshape'] = 'unknown'; continue
    M, n = neighbourhood_metric(c)
    if M is None: b['mshape'] = 'no metric'; continue
    w, V = np.linalg.eigh(M); R = V @ np.diag(np.sqrt(w)) @ V.T
    P = [R @ np.array(coords[v]) for v in c]
    cls, q = classify(P)
    b['mshape'] = cls
    if b['g']: agree.append((q, float(b['g']['q'])))
    b['aniso'] = math.sqrt(w.max() / w.min())
for b in bad:
    tab[b['mshape']][0] += 1; tab[b['mshape']][1] += b['reached']
    tab2[(b['mshape'], b['long'])][0] += 1; tab2[(b['mshape'], b['long'])][1] += b['reached']
print('  shape in the implied metric of the neighbourhood: ' + '; '.join(f'{k}: {n} (reached {m})' for k, (n, m) in sorted(tab.items(), key=lambda kv: -kv[1][0])))
print('  shape x long edge: ' + '; '.join(f'{k}: {n} (reached {m})' for k, (n, m) in sorted(tab2.items(), key=lambda kv: -kv[1][0])))
if agree:
    a = np.array(agree)
    print(f'  implied-metric q vs core q: corr {np.corrcoef(a[:,0], a[:,1])[0,1]:.2f}, median ratio {np.median(a[:,0]/a[:,1]):.2f}, '
          f'same side of 0.3: {int(sum((a[:,0] < .3) == (a[:,1] < .3)))} of {len(a)}')
an = [b['aniso'] for b in bad if 'aniso' in b]
print(f'  anisotropy sqrt(lmax/lmin) of the implied metric: median {np.median(an):.1f}, 90% {np.percentile(an, 90):.1f}')
if target == 'today' or True:
    print('  unreached bad cells (first 12):')
    for b in [b for b in bad if not b['reached']][:12]:
        c = b['key']; g = b['g'] or {}
        print(f'    r{b["rank"]} {c} q={float(g.get("q", "nan")):.3f} j={float(g.get("j", "nan")):.4f} '
              f'surf={sum(v in surf for v in c)} border={sum(v in border for v in c)} {b["long"]} shape={b["mshape"]} cls={b["cls"]}')
pickle.dump({b['key']: (b['mshape'], b['long'], b['reached'], b['full']) for b in bad}, open(pk.replace('coords_', 'shape_'), 'wb'))
