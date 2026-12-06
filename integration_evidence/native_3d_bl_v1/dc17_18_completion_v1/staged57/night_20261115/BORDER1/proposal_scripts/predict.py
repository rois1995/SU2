# PROPOSAL_STUDY predictors (offline, structural) on the saved BORDER1 P0 data. Read-only.
# Design 1: closure-pass LEPP volume refinement; the surface-first block keeps only its geometric content.
# Design 2: boundary flip family (surface 2-2 flip on every surface edge of a bad cell, tet peel for two physical faces).
import sys, gzip, glob, collections, pickle, math
N, target, pk = sys.argv[1], sys.argv[2], sys.argv[3]
run = f'{N}/BORDER1/run_P0_{target}_1'
C = collections.Counter
coords = pickle.load(open(pk, 'rb'))['coords']
cells, rank_of = [], []
for r in range(6):
    for line in gzip.open(f'{run}/b1p0_cells_r{r}.txt.gz', 'rt'):
        a = line.split(); cells.append(tuple(int(x) for x in a[:4])); rank_of.append(r)
inc = collections.defaultdict(list); ranks = collections.defaultdict(set); faceuse = C()
for i, c in enumerate(cells):
    for v in c: inc[v].append(i); ranks[v].add(rank_of[i])
    for k in range(4): faceuse[tuple(sorted(c[:k] + c[k + 1:]))] += 1
phys = {f for f, n in faceuse.items() if n == 1}; surf = {v for f in phys for v in f}
border = {v for v, s in ranks.items() if len(s) > 1}
def shell(e): return sorted(set(inc[e[0]]) & set(inc[e[1]]))
def on_surface(e):
    return any(tuple(sorted((e[0], e[1], x))) in phys for i in shell(e) for x in cells[i] if x not in e)
longe = {}
for f in glob.glob(f'{run}/b1p0_edges_r*.txt.gz'):
    for line in gzip.open(f, 'rt'):
        a = line.split(); longe.setdefault(tuple(sorted((int(a[0]), int(a[1])))), (float(a[2]), a[3]))
U = {v for e, (L, why) in longe.items() if why == 'physical' for v in e} - border  # unresolved: ends of long surface edges
protected = {i for e, (L, why) in longe.items() if why == 'physical' for i in shell(e)}  # rings of unresolved surface edges
def edges_of(c): return [tuple(sorted((c[i], c[j]))) for i in range(4) for j in range(i + 1, 4)]
# validation of the reconstruction: the current block = a ring cell holds an unresolved point
cur = C()
for e, (L, why) in longe.items():
    sh = shell(e)
    blk = any(v in U for i in sh for v in cells[i])
    cur[(why, blk)] += 1
print(f'== {target}: long edges {len(longe)}, unresolved points {len(U)}, protected ring cells {len(protected)}')
print('  check (P0c reason, ring holds an unresolved point by the offline rule):', dict(cur))
def nxt(e):
    # LEPP: the longest edge of the ring cells that is longer than e (only listed long edges can be longer than e)
    L = longe[e][0]; best = None
    for i in shell(e):
        for f in edges_of(cells[i]):
            if f != e and f in longe and longe[f][0] > L and (best is None or longe[f][0] > longe[best][0]): best = f
    return best
def admissible(e, rule):
    sh = shell(e)
    if on_surface(e): return 'surface edge'
    if len({rank_of[i] for i in sh}) > 1: return 'border ring'
    if rule == 'current' and any(v in U for i in sh for v in cells[i]): return 'blocked'
    if rule == 'design1' and any(i in protected for i in sh): return 'protected ring'
    return 'ok'
def path(e, rule):
    seen = set()
    while True:
        a = admissible(e, rule)
        if a != 'ok': return a
        n = nxt(e)
        if n is None: return 'ok'
        if n in seen: return 'cycle'
        seen.add(e); e = n
bad = []
for r in range(6):
    for line in open(f'{run}/b1p0_badcells_r{r}.txt'):
        a = line.split(); bad.append((tuple(int(x) for x in a[:4]), a[9] == '1' or a[10] == '1', r))
for rule in ('current', 'design1', 'none'):
    pt = C(path(e, rule) for e in longe)
    reach = 0; newly = 0; t = C()
    for key, reached, r in bad:
        own = [e for e in edges_of(key) if e in longe]
        ok = bool(own) and any(path(e, rule) == 'ok' for e in own)
        t[('own long' if own else 'no own long', ok)] += 1
        reach += reached or ok; newly += ok and not reached
    print(f'  rule {rule}: LEPP path outcome of the long edges {dict(pt)}; bad cells with an own long edge on an admissible '
          f'path {dict(t)}; reached (P0b or path) {reach} of {len(bad)} (new {newly})')
# Design 2: boundary flip family on bad cells not reached by P0b
def crease(e, fs):
    return False  # crease edges are left to the geometry checks of the rung; report-only below
d2 = C(); d2n = 0
for key, reached, r in bad:
    pf = [tuple(sorted(key[:k] + key[k + 1:])) for k in range(4) if tuple(sorted(key[:k] + key[k + 1:])) in phys]
    sedges = [e for e in edges_of(key) if e[0] in surf and e[1] in surf and on_surface(e)]
    free = [e for e in sedges if not (set(e) & border) and not (set(e) & U)]
    peel = len(pf) == 2
    k = ('reached' if reached else 'unreached', len(pf), 'peel' if peel else ('free surface edge' if free else 'no free surface edge'))
    d2[k] += 1
    d2n += (not reached) and (peel or bool(free))
print('  design 2 structure (P0b reach, physical faces, flip room):', dict(sorted(d2.items())))
print(f'  design 2 structural new reach (unreached cells with a peel or a free surface edge): {d2n}')
# residue after design 1 (cyl): why the cells stay unreached
import re as _re
offf = set()
for f in glob.glob(f'{N}/GQC/run_{target}/rank_output/1/rank.*/stdout'):
    for line in open(f, errors='replace'):
        if 'GQC_P1 ' not in line or 'stage=0' not in line or 'seed=1' not in line: continue
        d = dict(_re.findall(r'(\w+)=(\S+)', line.split('GQC_P1 ', 1)[1]))
        try: offf.add(tuple(sorted((int(d['a']), int(d['b']), int(d['c'])))))
        except (KeyError, ValueError): pass
res = C(); conservative = 0
for key, reached, r in bad:
    hold_off = any(tuple(sorted(key[:k] + key[k + 1:])) in offf for k in range(4))
    own = [e for e in edges_of(key) if e in longe]
    outs = sorted({path(e, 'design1') for e in own})
    ok = reached or 'ok' in outs
    conservative += ok and not hold_off
    if not ok: res[('off face' if hold_off else 'no off face', '+'.join(outs) or 'no own long edge')] += 1
print(f'  design 1 reach without the cells that hold an off face: {conservative}; residue: {dict(res)}')
