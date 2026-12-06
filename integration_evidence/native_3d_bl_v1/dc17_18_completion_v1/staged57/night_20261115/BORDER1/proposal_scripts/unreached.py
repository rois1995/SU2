import sys, gzip, collections, pickle, math
N, target, pk = sys.argv[1], sys.argv[2], sys.argv[3]
run = f'{N}/BORDER1/run_P0_{target}_1'
coords = pickle.load(open(pk, 'rb'))['coords']
cells, rank_of = [], []
for r in range(6):
    for line in gzip.open(f'{run}/b1p0_cells_r{r}.txt.gz', 'rt'):
        a = line.split(); cells.append(tuple(int(x) for x in a[:4])); rank_of.append(r)
faceuse = collections.Counter(); inc = collections.defaultdict(list); ranks = collections.defaultdict(set)
for i, c in enumerate(cells):
    for v in c: inc[v].append(i); ranks[v].add(rank_of[i])
    for k in range(4): faceuse[tuple(sorted(c[:k] + c[k + 1:]))] += 1
phys = {f for f, n in faceuse.items() if n == 1}; surf = {v for f in phys for v in f}
feats = {}
for r in range(6):
    for line in open(f'{run}/b1p0_features_r{r}.txt'):
        a = line.split(); k = int(a[0]); feats[(r, tuple(int(x) for x in a[1:1 + k]))] = (a[4], int(a[5]), int(a[7]))
for r in range(6):
    for line in open(f'{run}/b1p0_badcells_r{r}.txt'):
        a = line.split()
        if a[9] == '1' or a[10] == '1': continue
        c = tuple(int(x) for x in a[:4])
        pf = [tuple(sorted(c[:k] + c[k + 1:])) for k in range(4) if tuple(sorted(c[:k] + c[k + 1:])) in phys]
        vs = [(v, 'S' if v in surf else 'I', len(inc[v]), 'B' if len(ranks[v]) > 1 else '') for v in c]
        fs = []
        for kind, ids in [(1, (v,)) for v in c] + [(2, tuple(sorted((c[i], c[j])))) for i in range(4) for j in range(i + 1, 4)]:
            fs.append(feats.get((r, ids), ('?', 0, 0))[:2])
        print(f'r{r} {c} debt={a[4]} phys={len(pf)} verts={vs} V/E feats={fs}')
