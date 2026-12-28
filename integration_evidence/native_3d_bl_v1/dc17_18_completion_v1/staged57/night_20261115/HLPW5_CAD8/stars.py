"""Join M->S witnesses to the full SU2BLBAS tetrahedral stars before rank redistribution.

Read-only. Splitting a chord at its nearest trimmed witness tests the geometric
obstruction only. This does not infer a production refusal or MPI ownership.
"""
import csv
from collections import Counter, defaultdict
from fractions import Fraction
from itertools import combinations
from pathlib import Path
import math
import struct
import sys
import numpy as np


def sidecar(path):
    header = struct.Struct("<QIIQQQQ")
    with path.open('rb') as f:
        magic, version, workers, nw, nv, nc, length = header.unpack(f.read(header.size))
    if magic != 0x535532424C424153 or not ((version == 1 and workers == 0) or
                                           (version == 2 and 0 < workers < 2**31)):
        raise ValueError("Invalid SU2BLBAS header")
    if path.stat().st_size != header.size + 80 * (nv + nc) + length:
        raise ValueError("Invalid sidecar length")
    vertex = np.dtype([('id','<u8'), ('xyz','<f8',3), ('metric','<f8',6)])
    tet = np.dtype([('id','<u8'), ('v','<u8',4), ('facets','<u8',4),
                    ('mask','u1'), ('sensor','u1'), ('padding','u1',2), ('owner','<u4')])
    assert vertex.itemsize == tet.itemsize == 80
    nodes = np.memmap(path, mode='r', offset=header.size, shape=nv, dtype=vertex)
    cells = np.memmap(path, mode='r', offset=header.size+80*nv, shape=nc, dtype=tet)
    if version == 2 and np.any(cells['owner'] >= workers):
        raise ValueError("Invalid SU2BLBAS owner")
    return nw, nodes, cells


def vol6(a,b,c,d):
    x,y,z = [tuple(Fraction(float(r)) - Fraction(float(s)) for r,s in zip(p,a)) for p in (b,c,d)]
    return sum(x[i]*(y[(i+1)%3]*z[(i+2)%3] - y[(i+2)%3]*z[(i+1)%3]) for i in range(3))


def normals_angle(a,b,c,d):
    x, y = np.cross(b-a,c-a), np.cross(a-b,d-b)
    return math.degrees(math.atan2(np.linalg.norm(np.cross(x, y)), np.dot(x,y)))


def main():
    directory = Path(sys.argv[1])
    surface, base = map(Path, sys.argv[2:4])
    count, nodes, cells = sidecar(base)
    samples = {}
    for part in sorted(directory.glob('witness-*.csv')):
        for row in csv.reader(part.open()):
            i = int(row[0])
            assert len(row) == 13 and i not in samples
            samples[i] = row
    if not samples or len(samples) != int(sys.argv[4]):
        raise ValueError("Missing or repeated rank output")
    print("checkpoint", count, "wall triangles", len(nodes), "vertices", len(cells), "tets")
    print("MPI ownership unavailable in v1. All stars are global.")
    edge_hits, faces = {}, {}
    amounts, markers, severe_markers, winners = Counter(), Counter(), Counter(), Counter()
    with surface.open() as stream:
        reader = csv.reader(stream)
        next(reader)
        for i, row in enumerate(reader):
            assert int(row[0]) == i
            if i not in samples:
                continue
            vids = tuple(map(int,row[1:4]))
            marker, tol = int(row[-2]), float(row[-1])
            p = np.array(row[4:13],dtype=float).reshape(3,3)
            idx = np.searchsorted(nodes['id'], np.array(vids,dtype='u8'))
            assert all(nodes['id'][idx] == vids) and np.array_equal(nodes['xyz'][idx],p)
            hit = samples[i]
            face, win = int(hit[1]), int(hit[2])
            err, vertex, chord = map(float,hit[3:6])
            code = 'vertex' if vertex>tol else 'chord' if chord>tol else 'interior'
            amounts[code] += 1
            markers[marker] += 1
            assert err>tol
            if err/tol>10.0:
                severe_markers[marker] += 1
                winners[code] += 1
            if 4 <= win <= 6:
                e = tuple(sorted((vids[win-4], vids[(win-3)%3])))
                if e not in edge_hits or edge_hits[e][0]<err/tol:
                    edge_hits[e] = (err/tol,err,i,face,np.array(hit[10:13],dtype=float))
            faces[i] = (vids, marker, tol, code, err/tol)
        assert i+1 == count
    print("all", len(samples), dict(amounts), "by marker", sorted(markers.items()))
    print("above 10x", sum(winners.values()), dict(winners), "by marker", sorted(severe_markers.items()))
    ids = {x for e in edge_hits for x in e}
    stars = defaultdict(list)
    both = np.isin(cells['v'], np.array(sorted(ids),dtype='u8')).sum(axis=1)>=2
    for cell in cells[both]:
        v = tuple(map(int,cell['v']))
        for e in combinations(sorted(ids.intersection(v)),2):
            if e in edge_hits:
                stars[e].append(cell)
    def pt(v):
        j = np.searchsorted(nodes['id'],np.uint64(v))
        assert nodes['id'][j] == v
        return nodes['xyz'][j]
    grouped = Counter()
    with (directory/'stars.csv').open('w',newline='') as stream:
        writer = csv.writer(stream)
        writer.writerow(['a','b','face','max_over_tol','error','tri','n_tets','n_apex','bad_children',
                         'min_child_vol6','normal_deg','alt_normal_deg','cells','opposite','apex'])
        for e, (ratio,err,i,face,mid) in sorted(edge_hits.items(),key=lambda x:-x[1][0]):
            children, apex, opposite = [], [], []
            for cell in stars[e]:
                v = tuple(map(int,cell['v']))
                xyz = list(map(pt,v))
                before = vol6(*xyz)
                assert before != 0
                for k, vid in enumerate(v):
                    if vid in e:
                        new = xyz.copy()
                        new[k] = mid
                        children.append(vol6(*new) * (1 if before>0 else -1))
                    elif int(cell['mask']) & (1<<k):
                        apex.append(vid)
                        opposite.append(next(x for x in v if x not in e and x!=vid))
            assert len(apex)==2, (e,apex)
            a,b,c,d = map(pt,(*e,*opposite))
            angle = normals_angle(a,b,c,d)
            alt = normals_angle(c,d,b,a)
            bad = sum(val<=0 for val in children)
            grouped[('>10' if ratio>10 else '<=10',len(set(apex)),bad>0)] += 1
            row = [*e, face, ratio, err, i, len(stars[e]), len(set(apex)), bad, float(min(children)),
                   angle, alt, ' '.join(str(cell['id']) for cell in stars[e]), ' '.join(map(str,opposite)),
                   ' '.join(map(str,apex))]
            writer.writerow(row)
            if ratio>10:
                print('%d-%d face=%d x%.3f star=%d apex=%d bad=%d min6=%.6g normal=%.2f alt=%.2f'
                      % (*e,face,ratio,len(stars[e]),len(set(apex)),bad,float(min(children)),angle,alt))
    print("Unique edges with a midpoint worst sample", len(edge_hits))
    print("Counts by severity, apex count, nonpositive child", sorted(grouped.items()))
    with (directory/'witness.csv').open('w',newline='') as stream:
        writer=csv.writer(stream)
        writer.writerow('tri face sample distance vertex chord edge x y z cad_x cad_y cad_z a b c marker tol class ratio'.split())
        for i, hit in sorted(samples.items()):
            v,marker,tol,code,ratio=faces[i]
            writer.writerow(hit+[*v,marker,tol,code,ratio])


if __name__ == '__main__':
    main()
