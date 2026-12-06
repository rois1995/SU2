import sys, glob, re, collections
N, target = sys.argv[1], sys.argv[2]
run = f'{N}/BORDER1/run_P0_{target}_1'
feats = {}
for r in range(6):
    for line in open(f'{run}/b1p0_features_r{r}.txt'):
        a = line.split(); k = int(a[0]); feats[(r, k, tuple(int(x) for x in a[1:1 + k]))] = (a[4], a[6] == '1', int(a[7]))
off = set()
for f in glob.glob(f'{N}/GQC/run_{target}/rank_output/1/rank.*/stdout'):
    for line in open(f, errors='replace'):
        if 'GQC_P1 ' not in line or 'stage=0' not in line or 'seed=1' not in line: continue
        d = dict(re.findall(r'(\w+)=(\S+)', line.split('GQC_P1 ', 1)[1]))
        try: off.add(tuple(sorted((int(d['a']), int(d['b']), int(d['c'])))))
        except (KeyError, ValueError): pass
t = collections.Counter(); offc = collections.Counter()
for r in range(6):
    for line in open(f'{run}/b1p0_badcells_r{r}.txt'):
        a = line.split(); c = tuple(int(x) for x in a[:4])
        fl = [(1, (v,)) for v in c] + [(2, tuple(sorted((c[i], c[j])))) for i in range(4) for j in range(i + 1, 4)] + \
             [(3, tuple(sorted(c[:k] + c[k + 1:]))) for k in range(4)]
        acc = [k for k, ids in fl if feats.get((r, k, ids), ('', False, -1))[2] >= 0]
        v = any(k == 1 for k in acc); ef = any(k > 1 for k in acc)
        t[('vertex' if v else '') + ('+EF' if ef else '') or 'none'] += 1
        hold = any(tuple(sorted(c[:k] + c[k + 1:])) in off for k in range(4))
        offc[(hold, bool(acc))] += 1
print(target, 'bad cells by the feature kinds that would accept:', dict(t))
print(target, 'off faces (GQC_P1 hand-over seed census)', len(off), '; bad cells (holds an off face, reached):', dict(offc))
