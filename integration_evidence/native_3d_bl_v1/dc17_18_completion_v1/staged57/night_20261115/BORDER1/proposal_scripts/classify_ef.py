# PROPOSAL_STUDY offline classification of the BORDER1 P0 probe data (read-only; run with nice -n 19 python3 -I).
# argv: N folder, target (today|cyl), coords pickle from mapids.py
import sys, gzip, glob, re, math, pickle, collections
N, target, pk = sys.argv[1], sys.argv[2], sys.argv[3]
run = f'{N}/BORDER1/run_P0_{target}_1'
C = collections.Counter
data = pickle.load(open(pk, 'rb'))
coords = dict(data['coords'])

# ---- mesh at the probe point (union of the owned cells of all ranks) ----
cells, rank_of, badflag = [], [], []
for r in range(6):
    for line in gzip.open(f'{run}/b1p0_cells_r{r}.txt.gz', 'rt'):
        a = line.split()
        cells.append(tuple(int(x) for x in a[:4])); rank_of.append(r); badflag.append(a[4] == '1')
inc = collections.defaultdict(list)
ranks_of = collections.defaultdict(set)
for i, c in enumerate(cells):
    for v in c:
        inc[v].append(i); ranks_of[v].add(rank_of[i])
border = {v for v, s in ranks_of.items() if len(s) > 1}
faceuse = C()
for c in cells:
    for k in range(4):
        faceuse[tuple(sorted(c[:k] + c[k + 1:]))] += 1
phys = {f for f, n in faceuse.items() if n == 1}
surf = {v for f in phys for v in f}
# physical face -> marker by coordinates (far: |p|>10; sym: |y|<1e-9 for all three points; else wing)
def marker(f):
    P = [coords[v] for v in f if v in coords]
    if not P: return 'unknown'
    if max(math.sqrt(p[0]**2 + p[1]**2 + p[2]**2) for p in P) > 10: return 'far'
    if len(P) == 3 and all(abs(p[1]) < 1e-9 for p in P): return 'sym'
    if len(P) < 3 and all(abs(p[1]) < 1e-9 for p in P): return 'unknown'
    return 'wing'
fmark = {f: marker(f) for f in phys}
# crease edges between two wing faces: angle of the outward normals > 60 deg (report-only bin); wing/sym edges are curves
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def norm(a): return math.sqrt(dot(a, a))
cell_of_face = {}
for i, c in enumerate(cells):
    for k in range(4):
        f = tuple(sorted(c[:k] + c[k + 1:]))
        if f in phys: cell_of_face[f] = (i, c[k])
def outward(f):
    if not all(v in coords for v in f): return None
    i, opp = cell_of_face[f]
    if opp not in coords: return None
    a, b, c = (coords[v] for v in f)
    n = cross(sub(b, a), sub(c, a))
    if dot(n, sub(coords[opp], a)) > 0: n = (-n[0], -n[1], -n[2])
    L = norm(n)
    return None if L == 0 else (n[0] / L, n[1] / L, n[2] / L)
edge_faces = collections.defaultdict(list)
for f in phys:
    for e in ((f[0], f[1]), (f[0], f[2]), (f[1], f[2])): edge_faces[e].append(f)
curve_edges = set()
for e, fs in edge_faces.items():
    ms = {fmark[f] for f in fs}
    if len(ms) > 1 and 'unknown' not in ms: curve_edges.add(e); continue
    if len(fs) == 2 and ms == {'wing'}:
        n1, n2 = outward(fs[0]), outward(fs[1])
        if n1 and n2 and dot(n1, n2) < 0.5: curve_edges.add(e)
curve_deg = C()
for e in curve_edges:
    curve_deg[e[0]] += 1; curve_deg[e[1]] += 1
def dim(v):
    if v not in surf: return 3
    d = curve_deg[v]
    return 2 if d == 0 else (1 if d == 2 else 0)

# ---- bad cells joined with the GQC_P2 rows (same hand-over mesh, joined by rank and debt) ----
gqc = {}
for f in glob.glob(f'{N}/GQC/run_{target}/rank_output/1/rank.*/stdout'):
    for line in open(f, errors='replace'):
        if 'GQC_P2 ' not in line: continue
        d = dict(re.findall(r'(\w+)=(\S+)', line.split('GQC_P2 ', 1)[1]))
        if d.get('stage') != '0' or not all(k in d for k in ('debt', 'q', 'j', 'x', 'y', 'z', 'rank')): continue
        try: key = (int(d['rank']), float('%.9g' % float(d['debt'])))
        except ValueError: continue
        gqc[key] = d
bad = []
for r in range(6):
    for line in open(f'{run}/b1p0_badcells_r{r}.txt'):
        a = line.split()
        bad.append(dict(rank=r, key=tuple(int(x) for x in a[:4]), debt=float(a[4]), cls=[int(x) for x in a[5:9]],
                        reach_s=a[9] == '1', reach_f=a[10] == '1', all_s=a[11] == '1', all_f=a[12] == '1'))
joined = 0
for b in bad:
    g = gqc.get((b['rank'], float('%.9g' % b['debt'])))
    b['g'] = g; joined += g is not None
# fourth vertex from the GQC centroid (4 c - sum of three), repeated while it adds points
added = 1
while added:
    added = 0
    for b in bad:
        g = b['g']
        if not g: continue
        unk = [v for v in b['key'] if v not in coords]
        if len(unk) != 1: continue
        cx, cy, cz = float(g['x']), float(g['y']), float(g['z'])
        kn = [coords[v] for v in b['key'] if v in coords]
        coords[unk[0]] = (4 * cx - sum(p[0] for p in kn), 4 * cy - sum(p[1] for p in kn), 4 * cz - sum(p[2] for p in kn))
        added += 1
print(f'== {target}: cells {len(cells)} points {len(inc)} border points {len(border)} physical faces {len(phys)} '
      f'markers {dict(C(fmark.values()))} curve edges {len(curve_edges)}')
print(f'  bad cells {len(bad)}, joined to GQC_P2 {joined}, with all four coordinates {sum(all(v in coords for v in b["key"]) for b in bad)}')
wing = [coords[v] for f in phys if fmark[f] == 'wing' for v in f if v in coords]
print('  wing bounds x %.4f..%.4f y %.4f..%.4f z %.4f..%.4f' % (min(p[0] for p in wing), max(p[0] for p in wing),
      min(p[1] for p in wing), max(p[1] for p in wing), min(p[2] for p in wing), max(p[2] for p in wing)))

# ---- location bins (ONERA M6: LE x = y tan30, TE from the wing bounds; report-only bins) ----
b_span = max(p[1] for p in wing)
xte_root = max(p[0] for p in wing if p[1] < 0.01)
xte_tip = max(p[0] for p in wing if p[1] > b_span - 0.01)
def location(x, y):
    xle = y * math.tan(math.radians(30.0))
    xte = xte_root + (xte_tip - xte_root) * y / b_span
    s = (x - xle) / (xte - xle)
    if y > 0.95 * b_span: return 'tip'
    if y < 0.02 * b_span: return 'root'
    if s < 0.05: return 'LE'
    if s > 0.95: return 'TE'
    return 'mid'
# ---- Euclidean shape class of a tetrahedron (report-only bins) ----
def shape(c):
    P = [coords[v] for v in c]
    E = {}
    for i in range(4):
        for j in range(i + 1, 4): E[(i, j)] = norm(sub(P[i], P[j]))
    lmax = max(E.values())
    vol = abs(dot(sub(P[1], P[0]), cross(sub(P[2], P[0]), sub(P[3], P[0])))) / 6
    s2 = sum(l * l for l in E.values())
    qE = 12 * (3 * vol) ** (2 / 3) / s2 if s2 > 0 else 0  # mean ratio, 1 for the regular tetrahedron
    # dihedral angle at edge (i,j): angle between the two faces that hold the edge
    dih = {}
    for (i, j) in E:
        k, l = [m for m in range(4) if m not in (i, j)]
        e = sub(P[j], P[i])
        n1 = cross(e, sub(P[k], P[i])); n2 = cross(e, sub(P[l], P[i]))
        c_ = dot(n1, n2) / (norm(n1) * norm(n2) or 1)
        dih[(i, j)] = math.degrees(math.acos(max(-1, min(1, c_))))
    short = [e for e, l in E.items() if l < 0.3 * lmax]
    large = [e for e, a in dih.items() if a > 150]
    if len(short) == 1: cls = 'needle'
    elif len(short) >= 2: cls = 'wedge'
    elif len(large) >= 2 and any(set(a).isdisjoint(b) for a in large for b in large): cls = 'sliver'
    elif len(large) >= 3 or (len(large) >= 2): cls = 'cap'
    elif len(large) == 1: cls = 'spade'
    else: cls = 'round' if qE > 0.3 else 'flat'
    return cls, qE, short, large
rows = []
for b in bad:
    c = b['key']; g = b['g']
    nphys = sum(1 for k in range(4) if tuple(sorted(c[:k] + c[k + 1:])) in phys)
    pm = [fmark[tuple(sorted(c[:k] + c[k + 1:]))] for k in range(4) if tuple(sorted(c[:k] + c[k + 1:])) in phys]
    nsurf = sum(1 for v in c if v in surf)
    dims = sorted(dim(v) for v in c)
    free = sum(1 for v in c if v not in surf and v not in border)
    sheet = sum(1 for v in c if dim(v) == 2 and v not in border)
    loc = location(float(g['x']), float(g['y'])) if g else 'unknown'
    if all(v in coords for v in c): sc, qE, sh, lg = shape(c)
    else: sc, qE = 'unknown', None
    reached = b['reach_s'] or b['reach_f']
    rows.append(dict(b=b, nphys=nphys, pm=tuple(sorted(pm)), nsurf=nsurf, dims=tuple(dims), free=free, sheet=sheet,
                     loc=loc, shape=sc, qE=qE, q=float(g['q']) if g else None, j=float(g['j']) if g else None,
                     reached=reached))
def table(name, keyf):
    t = collections.defaultdict(lambda: [0, 0])
    for r in rows:
        k = keyf(r); t[k][0] += 1; t[k][1] += r['reached']
    print(f'  {name}: ' + '; '.join(f'{k}: {n} (reached {m})' for k, (n, m) in sorted(t.items(), key=lambda kv: -kv[1][0])))
print(f'  reached (dry ladder, S or F would accept) {sum(r["reached"] for r in rows)} of {len(rows)}')
table('shape (Euclidean)', lambda r: r['shape'])
table('physical faces', lambda r: r['nphys'])
table('physical face markers', lambda r: r['pm'])
table('surface vertices', lambda r: r['nsurf'])
table('free interior vertices (not surface, not border)', lambda r: r['free'])
table('movable sheet vertices (dim 2, not border)', lambda r: r['sheet'])
table('location', lambda r: r['loc'])
table('location x physical', lambda r: (r['loc'], 'phys' if r['nphys'] else 'vol'))
table('free x sheet', lambda r: (r['free'], r['sheet']))
table('shape x free', lambda r: (r['shape'], 'free' if r['free'] else 'nofree'))
table('vertex dims', lambda r: r['dims'])
qs = [(r['q'], r['qE']) for r in rows if r['q'] is not None and r['qE'] is not None]
if qs:
    agree = sum(1 for q, qe in qs if (qe < 0.3) == (q < 0.3))
    print(f'  metric q vs Euclidean mean ratio (both < 0.3 or both >= 0.3): {agree} of {len(qs)}; '
          f'median q {sorted(q for q, _ in qs)[len(qs)//2]:.3f}, median qE {sorted(e for _, e in qs)[len(qs)//2]:.3f}')

# ---- features: what the private mesh (= the feature star) allows the optimizer to change ----
feat = []
for r in range(6):
    for line in open(f'{run}/b1p0_features_r{r}.txt'):
        a = line.split(); kind = int(a[0])
        feat.append(dict(rank=r, kind=kind, ids=tuple(int(x) for x in a[1:1 + kind]), cls=a[4], star=int(a[5]),
                         ev=a[6] == '1', first=int(a[7])))
def star_cells(f):
    s = set(inc[f['ids'][0]])
    for v in f['ids'][1:]: s &= set(inc[v])
    return [i for i in s if rank_of[i] == f['rank']]
def freedom(f):
    st = star_cells(f)
    sk = C()
    for i in st:
        c = cells[i]
        for k in range(4): sk[tuple(sorted(c[:k] + c[k + 1:]))] += 1
    skin = {v for fc, n in sk.items() if n == 1 for v in fc}
    pts = {v for i in st for v in cells[i]}
    free = [v for v in pts if v not in skin]
    inner_faces = sum(1 for fc, n in sk.items() if n == 2)
    ph = sum(1 for fc, n in sk.items() if n == 1 and fc in phys)
    return len(st), len(free), inner_faces, ph
out = C(); outk = C(); EFN = C()
for f in feat:
    if not f['ev']: continue
    n, nfree, inner, ph = freedom(f)
    v = f['ids'][0]
    if f['kind'] == 1:
        if nfree: op = 'V free (smooth/collapse/flips)'
        elif dim(v) == 2 and v not in border: op = 'V sheet (surface move only)'
        else: op = 'V fixed (no operator)'
    elif f['kind'] == 2:
        op = 'E closed shell (3-2/4-4/n-2n-4, 2-3)' if ph == 0 else ('E open shell (2-3 inside only)' if inner else 'E open, no inner face')
    else:
        op = 'F inner (2-3 only)' if inner else 'F physical (no operator)'
    out[(f["cls"], op, f["first"] >= 0)] += 1
    if f["kind"] > 1: EFN[nfree > 0] += 1
print('  evaluated features by class, operator room in the feature star, would accept:')
for (cls, op, okk), n in sorted(out.items()):
    print(f'    {cls} {op:40s} {"acc" if okk else "ref"} {n}')
# by rung of the first acceptance
fr = C((f['cls'], f['kind'], f['first']) for f in feat if f['ev'])
print('  first accepted rung by class and kind (-1 none, 0-2 moves, 3 optimizer): ' + str(sorted(fr.items())))
pickle.dump(dict(rows=[{k: v for k, v in r.items() if k != 'b'} | dict(key=r['b']['key'], rank=r['b']['rank']) for r in rows]),
            open(pk.replace('coords_', 'rows_'), 'wb'))
print("  edge/face features with a free point:", dict(EFN))
