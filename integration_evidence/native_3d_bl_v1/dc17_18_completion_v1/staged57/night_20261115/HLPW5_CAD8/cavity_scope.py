"""Join the final global stars to the captured input. Do not infer rank ownership from v1."""
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path
import csv
import numpy as np
from stars import sidecar
from supports import atlas


def captured_faces(files):
    by_key, by_id = {}, {}
    for path in files:
        with path.open() as stream:
            for line in stream:
                row = line.split()
                if not row or row[0] != "C":
                    continue
                assert len(row) == 59
                v = tuple(map(int, row[3:19:4]))
                for i in range(4):
                    start = 43 + 4*i
                    present, facet, marker, face = map(int, row[start:start+4])
                    if not present:
                        continue
                    key = tuple(sorted(v[:i] + v[i+1:]))
                    assert by_key.setdefault(key, facet) == facet
                    assert by_id.setdefault(facet, (marker, face, key)) == (marker, face, key)
    return by_key, by_id


def main():
    case = Path('..')
    snapshot = case / 'prebl_ckpt_cad8.bin'
    _, nodes, cells = sidecar(snapshot)
    points, traces = atlas(snapshot, nodes, cells)
    surface = set(map(int, points['id']))
    by_key, by_id = captured_faces(sorted((case/'cavity_686136').glob('pre_pass1_r*.dat')))
    assert by_id
    with open('active-stars.csv') as stream:
        stars = list(csv.DictReader(stream))
    gids = {int(g) for row in stars for g in row['apex'].split()}
    requested = {int(c) for row in stars for c in row['cells'].split()}
    active_tets = cells[cells['mask'] != 0]
    matches, seen, per_cell = Counter(), Counter(), {}
    for i in range(4):
        rows = active_tets[(active_tets['mask'] & (1 << i)) != 0]
        for c in rows:
            facet = int(c['facets'][i])
            apex = int(c['v'][i])
            cid = int(c['id'])
            if facet not in by_id and apex not in gids and cid not in requested:
                continue
            key = tuple(sorted(map(int, np.delete(c['v'], i))))
            if key in by_key:
                matches['equal' if by_key[key] == facet else 'unequal'] += 1
            if facet in by_id:
                seen[facet] += 1
            if cid in requested:
                per_cell.setdefault(cid, []).append((apex, facet))
    print("earlier physical facets",len(by_id),"also referenced",len(seen),
          "unchanged triples",dict(matches))
    # A matched key anchors just that face. No inference from global numbering alone.
    equal_by_key = matches['equal'] and not matches['unequal']
    print("historical labels usable for comparison", bool(equal_by_key))
    physical_counts = Counter()
    physical = {int(c['id']): bin(int(c['mask'])).count("1") for c in active_tets if int(c['id']) in requested}
    tets = Counter()
    surf = defaultdict(list)
    for i in range(4):
        mask = np.isin(cells['v'][:, i], np.array(sorted(gids), dtype='u8'))
        tets.update(map(int,cells['v'][mask,i]))
        for c in cells[mask & (cells['mask'] == (1 << i))]:
            surf[int(c['v'][i])].append(tuple(sorted(map(int,np.delete(c['v'],i)))))
    def reachable(apex, edge):
        graph = defaultdict(list)
        for tri in surf[apex]:
            for e in combinations(tri,2):
                if e not in traces:
                    graph[e].append(tri)
        seed = graph[edge]
        reached, todo = set(seed), list(seed)
        while todo:
            for e in combinations(todo.pop(),2):
                for nb in graph[e]:
                    if nb not in reached:
                        reached.add(nb)
                        todo.append(nb)
        return len(reached)
    with open("scope.csv","w",newline="") as out:
        wr = csv.writer(out,lineterminator="\n")
        wr.writerow("a b nearest_face ratio traced surface_apex distinct_apices wall_faces apex_tets single_wall_tets connected_upper facets history".split())
        for row in stars:
            e = tuple(map(int,(row['a'],row['b'])))
            ap = sorted(set(map(int,row['apex'].split())))
            ids = list(map(int,row['cells'].split()))
            assert all(a in tets for a in ap)
            facets = sorted(f for c in ids for a,f in per_cell.get(c,()) if a in ap)
            history = [by_id[f][1] for f in facets if equal_by_key and f in by_id]
            counts = sorted(physical.get(c,0) for c in ids)
            on_surf = any(a in surface for a in ap)
            if float(row['max_over_tol']) > 10:
                physical_counts[(row['face'],e in traces,on_surf,len(ap),max(counts))] += 1
            def joined(values):
                return ' '.join(map(str,values))
            wr.writerow([*e,row['face'],row['max_over_tol'],int(e in traces),int(on_surf),len(ap),
                         joined(counts),joined(tets[a] for a in ap),joined(len(surf[a]) for a in ap),
                         joined(reachable(a,e) for a in ap),joined(facets),joined(history)])
    print("counts above 10 by nearest face, trace, surface apex, distinct apices, max physical faces",dict(physical_counts))


if __name__ == '__main__':
    assert __debug__
    main()
