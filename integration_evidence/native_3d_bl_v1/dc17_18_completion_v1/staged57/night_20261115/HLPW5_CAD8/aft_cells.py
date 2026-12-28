"""Extract cells incident to the high-error aft apices, plus complete stars of their vertices."""
from pathlib import Path
from itertools import combinations
from collections import Counter
import csv
import numpy as np
from stars import sidecar
from supports import atlas


def main():
    path = Path('../prebl_ckpt_cad8.bin')
    _, nodes, cells = sidecar(path)
    skin, traces = atlas(path, nodes, cells)
    with open('active-stars.csv') as stream:
        stars = [s for s in csv.DictReader(stream)
                 if int(s['face']) == 7 and float(s['max_over_tol']) > 10]
    assert len(stars) == 8
    apices = {int(v) for row in stars for v in row['apex'].split()}
    targets = {int(v) for row in stars for v in row['cells'].split()}
    near = np.isin(cells['v'], np.array(sorted(apices), dtype='u8')).any(axis=1)
    halo = np.unique(cells['v'][near])
    cut = cells[np.isin(cells['v'], halo).any(axis=1)]
    assert targets.issubset(set(map(int,cut['id'])))
    assert np.all(cut['sensor'])
    assert apices.isdisjoint(map(int,skin['id']))
    ids = np.unique(cut['v'])
    pts = nodes[np.searchsorted(nodes['id'],ids)]
    assert np.array_equal(pts['id'],ids)
    with open('authority3/initial.csv') as stream:
        original = {int(row['id']): (int(row['dim']),int(row['feature']))
                    for row in csv.DictReader(stream) if row['kind'] == 'V'}
    scope = set()
    for p in skin[np.isin(skin['id'],ids)]:
        k, d, f = map(int,(p['version'],p['dim'],p['feature']))
        if k == 7 and d == 0:
            d, f = original.get(f,(-1,-1))
        elif k != 100:
            continue
        if d == 2 and f == 7:
            scope.add(int(p['id']))
    frozen = set(traces)
    triangles = []
    eligible = set()
    for c in cut[cut['mask'] != 0]:
        for k in range(4):
            if not (int(c['mask']) & (1<<k)):
                continue
            key = tuple(sorted(map(int,np.delete(c['v'],k))))
            inside = set(key).issubset(scope) and int(c['v'][k]) in apices
            triangles.append((int(c['id']),k,key,inside))
            if inside:
                eligible.add(int(c['facets'][k]))
            else:
                frozen.update(combinations(key,2))
    inc = Counter(e for _,_,tri,on in triangles if on for e in combinations(tri,2))
    focus = [tuple(map(int,(r['a'],r['b']))) for r in stars]
    print('crop',len(cut),'tets',len(pts),'nodes',len(apices),'interior apices',
          len(eligible),'eligible facet ids',sum(int(on) for _,_,_,on in triangles),'on shared face')
    for e in focus:
        print('target',*e,'incident',inc[e],'protected',int(e in frozen))
    assert inc[323,368] == 2 and (323,368) not in frozen
    # Keep one label per original facet. Excluded triangles are protected on all three sides.
    frozen.intersection_update(set(e for _,_,t,_ in triangles for e in combinations(t,2)))
    with open('aft.dat','w') as dst:
        print(len(pts),len(cut),len(frozen),len(focus),int(nodes['id'][-1]),file=dst)
        for p in pts:
            print(int(p['id']),*map(float,p['xyz']),*map(float,p['metric']),file=dst)
        for c in cut:
            print(int(c['id']),*map(int,c['v']),int(c['mask']),*map(int,c['facets']),file=dst)
        for e in sorted(frozen) + focus:
            print(*e,file=dst)
        print(len(eligible), *sorted(eligible),file=dst)


if __name__ == '__main__':
    assert __debug__
    main()
