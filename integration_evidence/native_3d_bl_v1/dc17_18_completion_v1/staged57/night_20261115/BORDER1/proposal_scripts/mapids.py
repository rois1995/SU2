# Reconstruct probe-time point coordinates: original ids from the input mesh, new ids by exact matching to the final mesh.
import sys, gzip, glob, collections, pickle
run = sys.argv[1]; out = sys.argv[2]
def read_su2(path):
    cells = []; pts = []
    with open(path) as fh:
        mode = None; n = 0
        for line in fh:
            if line.startswith('NELEM='): mode = 'e'; n = int(line.split('=')[1]); continue
            if line.startswith('NPOIN='): mode = 'p'; n = int(line.split('=')[1].split()[0]); continue
            if line.startswith('NMARK='): break
            if mode == 'e' and n > 0:
                a = line.split(); cells.append(tuple(int(x) for x in a[1:5])); n -= 1
            elif mode == 'p' and n > 0:
                a = line.split(); pts.append((float(a[0]), float(a[1]), float(a[2]))); n -= 1
    return cells, pts
_, inp = read_su2(run + '/m6.su2')
fcells, fpts = read_su2(run + '/frozen_geometry_accepted.su2')
pcells = []; bad = set()
for f in sorted(glob.glob(run + '/b1p0_cells_r*.txt.gz')):
    for line in gzip.open(f, 'rt'):
        a = line.split(); k = tuple(int(x) for x in a[:4]); pcells.append(k)
        if a[4] == '1': bad.add(k)
ids = sorted({x for c in pcells for x in c})
fidx = {p: i for i, p in enumerate(fpts)}
m = {}
for i in ids:
    if i < len(inp) and inp[i] in fidx: m[i] = fidx[inp[i]]
print('original ids mapped by coordinate', len(m), 'of', sum(1 for i in ids if i < len(inp)), '; ids total', len(ids))
# final cells by vertex for propagation
fstar = collections.defaultdict(list)
for c in fcells:
    for v in c: fstar[v].append(c)
fset = set(tuple(sorted(c)) for c in fcells)
fadj = collections.defaultdict(set)
for c in fcells:
    for a in c:
        fadj[a].update(c)
padj = collections.defaultdict(set)
for c in pcells:
    for a in c:
        padj[a].update(c)
changed = True; rounds = 0
while changed and rounds < 50:
    changed = False; rounds += 1
    used = set(m.values())
    for u in ids:
        if u in m: continue
        known = [m[x] for x in padj[u] if x != u and x in m]
        if len(known) < 3: continue
        cand = None
        for k in known:
            cand = set(fadj[k]) if cand is None else cand & fadj[k]
            if not cand: break
        cand = (cand or set()) - used - set(known)
        if len(cand) == 1:
            v = cand.pop(); m[u] = v; used.add(v); changed = True
print('after propagation', len(m), 'of', len(ids), 'rounds', rounds)
hit = sum(1 for c in pcells if all(x in m for x in c) and tuple(sorted(m[x] for x in c)) in fset)
print('probe cells that exist in the final mesh', hit, 'of', len(pcells))
coords = {i: fpts[m[i]] for i in m}
for i in ids:
    if i not in coords and i < len(inp): coords[i] = inp[i]
print('coords known', len(coords), 'bad cells with all coords', sum(1 for c in bad if all(x in coords for x in c)), 'of', len(bad))
pickle.dump({'coords': coords, 'pcells': pcells, 'bad': bad}, open(out, 'wb'))
