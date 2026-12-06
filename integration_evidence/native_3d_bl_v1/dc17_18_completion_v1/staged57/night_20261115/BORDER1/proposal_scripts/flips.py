# Design 2 predictor: surface 2-2 flip / tet peel on the edges of the off faces held by bad cells (offline, read-only).
import sys, gzip, glob, re, collections, pickle
import numpy as np
N, target, pk = sys.argv[1], sys.argv[2], sys.argv[3]
run = f'{N}/BORDER1/run_P0_{target}_1'
coords = dict(pickle.load(open(pk, 'rb'))['coords'])
# input wing surface (the geometry model is the input surface mesh)
pts, tris, mode, n, tag = [], [], None, 0, None
with open(f'{run}/m6.su2') as fh:
    for line in fh:
        if line.startswith('NPOIN='): mode = 'p'; n = int(line.split('=')[1].split()[0]); continue
        if line.startswith('MARKER_TAG='): tag = line.split('=')[1].strip(); continue
        if line.startswith('MARKER_ELEMS='): mode = 'm'; n = int(line.split('=')[1]); continue
        if line.startswith('NELEM='): mode = 'e'; n = int(line.split('=')[1]); continue
        if n <= 0: continue
        a = line.split()
        if mode == 'p': pts.append([float(a[0]), float(a[1]), float(a[2])]); n -= 1
        elif mode == 'm':
            if tag == 'WING3D': tris.append([int(a[1]), int(a[2]), int(a[3])])
            n -= 1
        elif mode == 'e': n -= 1
P = np.array(pts); T = np.array(tris)
A, B, Cc = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]
lo = np.minimum(np.minimum(A, B), Cc); hi = np.maximum(np.maximum(A, B), Cc)
def dist(p):
    p = np.asarray(p)
    m = np.all((lo - 0.02 <= p) & (p <= hi + 0.02), axis=1)
    a, b, c = A[m], B[m], Cc[m]
    if len(a) == 0: return np.inf
    # closest point on triangle (Ericson), vectorized
    ab, ac, ap = b - a, c - a, p - a
    d1, d2 = (ab * ap).sum(1), (ac * ap).sum(1)
    bp = p - b; d3, d4 = (ab * bp).sum(1), (ac * bp).sum(1)
    cp = p - c; d5, d6 = (ab * cp).sum(1), (ac * cp).sum(1)
    va = d3 * d6 - d5 * d4; vb = d5 * d2 - d1 * d6; vc = d1 * d4 - d3 * d2
    den = va + vb + vc; den[den == 0] = 1e-300
    v = vb / den; w = vc / den
    q = a + ab * v[:, None] + ac * w[:, None]
    # regions (vertex/edge) handled by clamping to the three edges as a fallback
    def seg(x, y):
        d = y - x; t = np.clip(((p - x) * d).sum(1) / np.maximum((d * d).sum(1), 1e-300), 0, 1)
        return x + d * t[:, None]
    inside = (va >= 0) & (vb >= 0) & (vc >= 0)
    cand = [np.where(inside[:, None], q, seg(a, b)), seg(a, b), seg(b, c), seg(c, a)]
    ds = np.min([np.linalg.norm(x - p, axis=1) for x in cand], axis=0)
    return float(ds.min())
def face_error(f):
    X = [np.array(coords[v]) for v in f]
    samples = [(X[0] + X[1] + X[2]) / 3, (X[0] + X[1]) / 2, (X[1] + X[2]) / 2, (X[2] + X[0]) / 2,
               (4 * X[0] + X[1] + X[2]) / 6, (X[0] + 4 * X[1] + X[2]) / 6, (X[0] + X[1] + 4 * X[2]) / 6]
    return max(dist(s) for s in samples)
cells, rank_of = [], []
for r in range(6):
    for line in gzip.open(f'{run}/b1p0_cells_r{r}.txt.gz', 'rt'):
        a = line.split(); cells.append(tuple(int(x) for x in a[:4])); rank_of.append(r)
inc = collections.defaultdict(list); ranks = collections.defaultdict(set); faceuse = collections.Counter()
for i, c in enumerate(cells):
    for v in c: inc[v].append(i); ranks[v].add(rank_of[i])
    for k in range(4): faceuse[tuple(sorted(c[:k] + c[k + 1:]))] += 1
phys = {f for f, k in faceuse.items() if k == 1}
border = {v for v, s in ranks.items() if len(s) > 1}
off = {}
for f in glob.glob(f'{N}/GQC/run_{target}/rank_output/1/rank.*/stdout'):
    for line in open(f, errors='replace'):
        if 'GQC_P1 ' not in line or 'stage=0' not in line or 'seed=1' not in line: continue
        d = dict(re.findall(r'(\w+)=(\S+)', line.split('GQC_P1 ', 1)[1]))
        try: off[tuple(sorted((int(d['a']), int(d['b']), int(d['c']))))] = (float(d['error']), float(d['allowed']))
        except (KeyError, ValueError): pass
LIM = 1e-4
print(f'== {target}: wing facets {len(T)}, off faces {len(off)}')
chk = [(f, e, face_error(f)) for f, (e, al) in off.items() if all(v in coords for v in f)]
print('  error check (GQC error, offline 7-sample error): ' + ', '.join(f'{e:.2e}/{m:.2e}' for f, e, m in chk[:12]))
def orient(a, b, c, d):
    a, b, c, d = (np.array(coords[x]) for x in (a, b, c, d))
    return float(np.dot(b - a, np.cross(c - a, d - a)))
def outward(f, opp):
    a, b, c = (np.array(coords[v]) for v in f); n = np.cross(b - a, c - a)
    return -n if np.dot(n, np.array(coords[opp]) - a) > 0 else n
bad = []
for r in range(6):
    for line in open(f'{run}/b1p0_badcells_r{r}.txt'):
        a = line.split(); bad.append((tuple(int(x) for x in a[:4]), a[9] == '1' or a[10] == '1'))
res = collections.Counter(); cellok = 0; cells_off = 0
for key, reached in bad:
    offs = [tuple(sorted(key[:k] + key[k + 1:])) for k in range(4) if tuple(sorted(key[:k] + key[k + 1:])) in off]
    if not offs: continue
    cells_off += 1; ok_cell = False; struct_cell = False
    for f in offs:
        for e in [(f[0], f[1]), (f[0], f[2]), (f[1], f[2])]:
            sh = sorted(set(inc[e[0]]) & set(inc[e[1]]))
            pf = [tuple(sorted((e[0], e[1], x))) for i in sh for x in cells[i] if x not in e and tuple(sorted((e[0], e[1], x))) in phys]
            pf = sorted(set(pf))
            if len(pf) != 2: res['edge not a two-face surface edge'] += 1; continue
            if set(e) & border: res['border end'] += 1; continue
            c = [x for x in pf[0] if x not in e][0]; d = [x for x in pf[1] if x not in e][0]
            if (set(inc[c]) & set(inc[d])) - set(sh): res['new edge c-d exists outside the shell'] += 1; continue
            res[('structural', 'peel' if len(sh) == 1 else 'flip')] += 1; struct_cell = True
            if not all(v in coords for i in sh for v in cells[i]): res['coordinates unknown'] += 1; continue
            # ring polygon from c to d through the shell; fan from c; new cells (a, c, ri, ri+1) and (b, c, ri+1, ri)
            ring = collections.defaultdict(list)
            for i in sh:
                o = [x for x in cells[i] if x not in e]; ring[o[0]].append(o[1]); ring[o[1]].append(o[0])
            order = [c]; prev = None
            while order[-1] != d and len(order) <= len(sh) + 1:
                nxts = [x for x in ring[order[-1]] if x != prev]
                if not nxts: break
                prev = order[-1]; order.append(nxts[0])
            if order[-1] != d: res['ring not a path'] += 1; continue
            # orientation reference: the sign of an old cell (a, b, r_i, r_i+1) in the same ordering
            s0 = np.sign(orient(e[0], e[1], order[0], order[1]))
            fresh_ok = True
            for i in range(1, len(order) - 1):
                if np.sign(orient(e[0], c, order[i], order[i + 1])) != -s0 * 0 + np.sign(orient(e[0], c, order[i], order[i + 1])):
                    pass
            # validity: each fan tet must have the orientation of the old cells it replaces (same side test)
            vols_old = sum(abs(orient(*cells[i])) for i in sh)
            vols_new = 0.0
            for i in range(1, len(order) - 1):
                for apex in e:
                    vols_new += abs(orient(apex, c, order[i], order[i + 1]))
            if len(order) > 2 and abs(vols_new - vols_old) > 1e-9 * vols_old: fresh_ok = False
            if not fresh_ok: res['fan not valid (volume test)'] += 1; continue
            new_faces = [tuple(sorted((e[0], c, d))), tuple(sorted((e[1], c, d)))]
            # surface fold test: new outward normals agree with the old ones
            n_old = outward(pf[0], [x for x in cells[sh[0]] if x not in pf[0]][0]) if len(sh) == 1 else None
            errs = [face_error(g) for g in new_faces]
            off_before = sum(1 for g in pf if g in off)
            off_after = sum(1 for x in errs if x > LIM)
            kind = 'peel' if len(sh) == 1 else f'flip shell {len(sh)}'
            res[(kind, f'off {off_before}->{off_after}')] += 1
            if off_after < off_before: ok_cell = True
    cellok += ok_cell; structok = globals().get('structok', 0) + struct_cell; globals()['structok'] = structok
print('  candidate edges of off faces:', dict(res))
print(f'  bad cells holding an off face {cells_off}; structurally flippable or peelable {globals().get("structok", 0)}; with a flip or peel that lowers the off count (coordinates known) {cellok}')
