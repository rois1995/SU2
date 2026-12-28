"""Section 5C. Recover the three mixed M6 disks, including adjacent triangles for the turn check."""
from collections import Counter
import csv
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
from supports import atlas
import rim_support as test
from rim_support import volume
from rim_verify import faces
import m6_region as mesh


def write(tag, variant, label, coords):
    # The boundary of a positive tet in rim_verify faces the fourth vertex.
    # The production normal sign was measured using the opposite, outward order.
    print(tag,variant,label,*np.concatenate(list(coords)[::-1]),file=out)


assert __debug__
path = Path(sys.argv[1])
_,regions,physical = test.setup("M6",path)
nodes,cells = volume.nodes,test.cells
skin,traces = atlas(path,nodes,cells)
support = {int(p['id']):int(p['feature']) for p in skin if p["version"]==100 and p["dim"]==2}
with open("m6reader/ms1/support.csv") as f:
    signs = {(int(r['cad0']),int(r['sign'])) for r in csv.DictReader(f)}
assert len(signs)==len(dict(signs))
with open("m6-interface.in","x") as out:
    print(len(signs),file=out)
    for k,s in sorted(signs):
        print(k,s,file=out)
    samples = Counter()
    for c in cells[cells["mask"]!=0]:
        for j,t in enumerate(faces(tuple(map(int,c["v"])))):
            if not (int(c["mask"])>>j & 1):
                continue
            fid = support.get(t[0])
            if fid is None or any(support.get(v)!=fid for v in t) or samples[fid]>=64:
                continue
            pts = nodes[np.searchsorted(nodes["id"],t)]
            assert np.array_equal(pts["id"],t)
            write(0,0,fid,pts["xyz"])
            samples[fid] += 1
    print("calibration",samples,"recorded signs",sorted(signs))
    seen = set()
    for tag,fid,tol,group,loop,selected,old,fixed,base,asks in regions:
        if len(loop)!=4:
            continue
        assert tol==.0001 and len(group)==2 and not set(combinations(sorted(loop),2)) & traces
        assert all(mesh.signed(t)>0 for t in old)
        tris = [t for t in mesh.boundary(old) if mesh.key(t) in group]
        alt, = [disk for disk in mesh.triangulations(loop) if not group.intersection(map(mesh.key,disk))]
        assert mesh.rim(tris)==mesh.rim(alt)
        result = volume.check(alt,fixed,selected,old,test.stars,physical,cells)
        print(tag,"rim",loop,"volume",result,"old tets",len(old))
        for variant,plan in enumerate([tris,alt]):
            print(tag,variant,"factor",max(base[mesh.key(t)] for t in plan),"turn",mesh.turn(plan,group))
            for t in sorted(plan):
                write(tag,variant,fid,[mesh.point[v] for v in t])
        seen.add(tag)
    assert seen=={"5171","5972","2777"}
