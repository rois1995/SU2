"""Replay each expanded wall proposal on a private pre-BL copy with the full vertex halo."""
import csv
from itertools import combinations
from pathlib import Path
import numpy as np
from stars import sidecar
from supports import atlas
from neighbors_bounded import read, merge, canonical


def crop(tag, fid, nodes, cells, supports, traces):
    xyz, old, targets = read(Path("independent")/(tag+".dat"))
    with open(tag+".bounded") as disk:
        index, n, m = map(int,next(disk).split())
        tets = [tuple(map(int,s.split())) for s in disk]
    assert index == 0 and n <= 64 and m <= 128 and len(tets)==n+m and tets[:len(old)]==old
    source, fresh = tets[:n], tets[n:]
    before, after = merge([],source), merge([],fresh)
    assert after==merge(targets[index],source[len(old):])
    wall = set(map(canonical,targets[index]))
    assert before-after==merge([],old)-wall and after-before==wall-merge([],old)
    remove = {tuple(sorted(f)) for f in before-after}
    assert len(remove)==len(after-before)>0
    assert {v for f in remove for v in f}=={v for f in after-before for v in f}
    vs = sorted({v for t in source for v in t})
    cut = cells[np.isin(cells['v'],np.array(vs,dtype='u8')).any(axis=1)]
    ids = np.unique(cut['v'])
    pts = nodes[np.searchsorted(nodes['id'],ids)]
    assert np.array_equal(pts['id'],ids) and np.all(cut['sensor'])
    assert all(tuple(p['xyz'])==xyz[int(p['id'])] for p in pts if int(p['id']) in xyz)
    keys = {tuple(sorted(t)) for t in source}
    found = [int(c['id']) for c in cut if tuple(sorted(c['v'])) in keys]
    assert len(set(found))==len(found)==n
    print(tag,"source",found,"halo",len(cut)-n,"released",source[len(old):])
    eligible, frozen, hit, physical = set(), set(traces), set(), set()
    for c in cut[cut['mask']!=0]:
        for j in range(4):
            if not (int(c['mask']) >> j & 1):
                continue
            key = tuple(sorted(map(int,np.delete(c['v'],j))))
            facet = int(c['facets'][j])
            assert key not in physical
            physical.add(key)
            if key in remove:
                hit.add(key)
                eligible.add(facet)
            else:
                frozen.update(combinations(key,2))
    print(tag,"replaced",len(hit),"facet IDs",sorted(eligible),"witness support",{supports.get(k) for k in hit})
    assert hit == remove and {supports[k] for k in hit}=={fid}
    assert len(physical & {tuple(sorted(f)) for f in after-before})==0
    all_edges = {e for t in physical for e in combinations(t,2)}
    frozen.intersection_update(all_edges)
    losing = {e for t in remove for e in combinations(t,2)}
    losing -= {e for t in after-before for e in combinations(sorted(t),2)}
    assert losing and not (losing & frozen)
    out = Path("vol"+str(fid))
    out.mkdir()
    with (out/"aft.dat").open("x") as dst:
        print(len(pts),len(cut),len(frozen),len(losing),int(nodes['id'][-1]),file=dst)
        for p in pts:
            print(int(p['id']),*map(float,p['xyz']),*map(float,p['metric']),file=dst)
        for c in cut:
            print(int(c['id']),*map(int,c['v']),int(c['mask']),*map(int,c['facets']),file=dst)
        for e in sorted(frozen) + sorted(losing):
            print(*e,file=dst)
        print(len(eligible), *sorted(eligible),file=dst)
    with (out/"proposals.dat").open("x") as stream:
        print(1,file=stream)
        print(tag,fid,n,m,len(remove),len(after-before),file=stream)
        for t in tets+sorted(remove)+[f[::-1] for f in sorted(after-before)]:
            print(*t,file=stream)


if __name__=="__main__":
    assert __debug__
    source = Path("prebl.bin")
    _, nodes, cells = sidecar(source)
    _, traces = atlas(source,nodes,cells)
    # The paired volume and witness share vertex triples. Initial import facet IDs are partition-local.
    with open("active-witness.csv") as f:
        labels = {tuple(sorted(int(r[v]) for v in "abc")):int(r['face']) for r in csv.DictReader(f)}
        assert len(labels)==405
    for label,face in [("142130",6),("306766",7)]:
        crop(label,face,nodes,cells,labels,traces)
