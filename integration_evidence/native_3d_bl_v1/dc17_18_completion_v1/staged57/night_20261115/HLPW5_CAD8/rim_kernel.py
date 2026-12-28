"""Test visibility on the immutable part of each shell. Only exact dual witnesses imply emptiness."""
from collections import Counter
from fractions import Fraction
from itertools import combinations
from pathlib import Path
import numpy as np
from scipy.optimize import linprog
import m6_region as mesh
import rim_support as test
import rim_volume as volume


def dot(x,y):
    return sum(a*b for a,b in zip(x,y))


def cross(x,y):
    return tuple(x[i-2]*y[i-1]-x[i-1]*y[i-2] for i in range(3))


def plane(a,b,c):
    # The apex x of a positive tet obeys n.x >= n.a, including faces that contain x.
    n = cross(tuple(t-s for t,s in zip(b,a)),tuple(t-s for t,s in zip(c,a)))
    return n, dot(n,a)


def certificate(planes):
    normals = np.array([n for n,b in planes],dtype=float)
    rhs = np.array([b for n,b in planes],dtype=float)
    scale = np.linalg.norm(normals,axis=1)
    assert np.all(scale>0)
    # The LP locates a possible four-row dual support. It never certifies a sign.
    result = linprog(-rhs/scale, A_eq=np.vstack(((normals/scale[:,None]).T,np.ones(len(planes)))),
                     b_eq=[0,0,0,1],method="highs-ds")
    if not result.success:
        return None
    ids = list(np.flatnonzero(result.x))
    if len(ids)!=4:
        return None
    rows = [planes[i] for i in ids]
    weights = []
    for i in range(4):
        a,b,c = [n for j,(n,d) in enumerate(rows) if j!=i]
        weights.append((-1)**i * dot(a,cross(b,c)))
    if sum(weights)<0:
        weights = [-x for x in weights]
    if min(weights)<0 or not sum(weights):
        return None
    for k in range(3):
        assert dot(weights,[n[k] for n,b in rows])==0
    gap = dot(weights,[b for n,b in rows])
    return ids,weights,gap


def pins(cells):
    uses = Counter(e for f in mesh.boundary(cells) for e in combinations(sorted(f),2))
    return sorted(e for e,count in uses.items() if count!=2)


if __name__ == "__main__":
    xyz = [(1,0,0),(0,1,0),(0,0,1),(-1,-1,-1)]
    assert certificate([(n,1) for n in xyz])[2]>0
    assert certificate([(n,-1) for n in xyz])[2]<0
    queries,regions,physical = test.setup("HLPW5","prebl.bin")
    with open("aft.dat") as stream:
        points,cells,*_ = map(int,next(stream).split())
        for _ in range(points):
            next(stream)
        crop = {int(next(stream).split()[0]) for _ in range(cells)}
    assert len(crop)==2692
    for tag,fid,tol,group,loop,selected,old,_,base,asks in regions:
        if fid not in (6,7):
            continue
        bad = pins(old)
        extra = set().union(*(test.stars[e] for e in bad))-selected
        full = old+[tuple(map(int,test.cells["v"][j])) for j in sorted(extra)]
        ids = sorted({v for t in full for v in t})
        pos = np.searchsorted(volume.nodes["id"],ids)
        assert np.array_equal(volume.nodes["id"][pos],ids)
        mesh.point.update(zip(ids,volume.nodes["xyz"][pos]))
        assert len(full)<=64 and all(mesh.signed(t)>0 for t in full)
        assert not pins(full)
        print("REGION",tag,"old",len(old),"old_in_crop",sum(int(test.cells["id"][j]) in crop for j in selected),
              "pin",bad,"extra",len(extra),"expanded",len(full))
        # A face using a point off the wall rim cannot turn into a wall in this experiment.
        fixed = sorted(t for t in mesh.boundary(full) if not set(t)<=set(loop))
        exact = {v:tuple(Fraction(float(x)) for x in mesh.point[v]) for v in ids}
        rows = [plane(*(exact[v] for v in f)) for f in fixed]
        result = certificate(rows)
        if result is None or result[2]<=0:
            print("NO_EXCLUSION",tag,"fixed",len(fixed))
            continue
        chosen,weights,gap = result
        print("EMPTY",tag,"fixed",len(fixed),"positive_gap",gap)
        for k,w in zip(chosen,weights):
            print("DUAL",tag,*fixed[k],w)
            for v in fixed[k]:
                print("POINT",v,*(float(x).hex() for x in mesh.point[v]))
