"""Test the three original trace proposals on the complete terminal volume, prior to publication."""
import csv
from collections import defaultdict
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
from stars import sidecar, vol6, normals_angle
from supports import atlas

assert __debug__
path = Path(sys.argv[1])
nw, nodes, cells = sidecar(path)
_, traces = atlas(path, nodes, cells)
assert nw == 394194 and len(cells) == 3020898
edges = {(8235,8236), (25525,25526), (25523,25524)}
assert edges <= traces
vertices = sorted({v for e in edges for v in e})
stars = defaultdict(list)
for cell in cells[np.isin(cells["v"], np.asarray(vertices, dtype=np.uint64)).sum(axis=1)>=2]:
    for e in combinations(sorted(map(int, cell["v"])), 2):
        if e in edges:
            stars[e].append(cell)
labels = {}
with open(sys.argv[2]) as stream:
    for row in csv.DictReader(stream):
        t = tuple(sorted(int(row["v"+str(i)]) for i in range(3)))
        if edges.intersection(combinations(t, 2)):
            assert t not in labels
            labels[t] = int(row["spec"]), float(row["hausd"]), int(row["tri"])
proposals = {}
for row in Path("proposals.txt").read_text().splitlines():
    a,b,placed,*xyz = row.split()
    e = int(a),int(b)
    assert e in edges and e not in proposals and placed in ("0","1")
    proposals[e] = int(placed),np.asarray(xyz, dtype=float).reshape(3,3)


def point(v):
    row = nodes[np.searchsorted(nodes["id"],v)]
    assert v == row["id"]
    return row["xyz"]


for e in sorted(edges):
    ring, incident = stars[e], {}
    for c in ring:
        for i,v in enumerate(c["v"]):
            if v not in e and (int(c["mask"])>>i)&1:
                t = tuple(sorted(map(int,np.delete(c["v"],i))))
                assert t in labels and t not in incident
                incident[t] = labels[t]
    assert len(incident)==2
    print("edge",e,"tets",len(ring),"wall",sorted(incident.items()))
    if e not in proposals:
        print("no geometric proposal")
        continue
    placed,(a,b,q) = proposals[e]
    assert np.array_equal(a,point(e[0])) and np.array_equal(b,point(e[1]))
    values = []
    for c in ring:
        ids = tuple(map(int,c["v"]))
        xyz = list(map(point,ids))
        parent = vol6(*xyz)
        assert parent>0
        for v in e:
            child = xyz.copy()
            child[ids.index(v)] = q
            values.append((vol6(*child), int(c["id"]), v))
    assert len(values)==2*len(ring)
    turns = [normals_angle(q,point(next(iter(set(t)-set(e)))),a,b) for t in incident]
    value,cell,endpoint = min(values)
    print("initial_place",placed,"disp_in",np.linalg.norm(q-(a+b)/2),"nonpositive",
          sum(v<=0 for v,_,_ in values),"min_vol6",float(value),"at",cell,"replace",endpoint,
          "child_turn",turns)
print("matched",len(proposals),"out of",len(edges))
