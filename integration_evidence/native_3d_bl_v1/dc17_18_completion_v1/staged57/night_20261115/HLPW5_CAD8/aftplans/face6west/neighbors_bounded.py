"""One incidence experiment on existing vertices, limited to immediate face neighbors of the proven obstruction."""
from collections import Counter
from itertools import combinations
from pathlib import Path
import math
import sys
import numpy as np
from scipy.optimize import linprog
from scipy.sparse import csc_matrix, hstack, vstack
from stars import sidecar
from rim_volume import incident_pairs
from rim_verify import cross, dot, sub, faces, parity
import m6_region as mesh


def read(path):
    with path.open() as stream:
        def line():
            return tuple(map(int, next(stream).split()))
        n,m,count = line()
        xyz = {}
        for _ in range(n):
            key,*p = next(stream).split()
            xyz[int(key)] = tuple(map(float.fromhex,p))
        old = [line() for _ in range(m)]
        targets = [[line() for _ in range(line()[0])] for _ in range(count)]
        assert not stream.read().strip()
    return xyz,old,targets


def canonical(f):
    return min(f,f[1:]+f[:1],f[2:]+f[:2])


def merge(shell,extra):
    table = {}
    for f in shell + [f for t in extra for f in faces(t)]:
        k = tuple(sorted(f))
        if k in table:
            assert parity(table.pop(k)) == -parity(f)
        else:
            table[k] = canonical(f)
    return set(table.values())


def screen(tag, path):
    xyz,old,targets = read(path)
    _,nodes,tets = sidecar(Path("prebl.bin"))
    common = set.intersection(*(set(map(canonical,s)) for s in targets)) & merge([],old)
    assert len(common) == {"306766":40,"142130":20,"210093":18}[tag]
    fixed = {tuple(sorted(f)) for f in common}
    old_keys = {mesh.key(t) for t in old}
    have, exterior, hits, physical = set(),{},Counter(),set()
    for i in incident_pairs(tets,list(xyz)):
        t = tuple(map(int,tets[i]["v"]))
        k = mesh.key(t)
        if k in old_keys:
            have.add(k)
            for j in range(4):
                if int(tets[i]["mask"]) >> j & 1:
                    physical.add(mesh.key(t[:j]+t[j+1:]))
            continue
        overlap = fixed.intersection(combinations(k,3))
        if overlap:
            hits.update(overlap)
            exterior[k] = t
    # Keep every physical face outside the proposed disk. Only internal faces need an opposite cell.
    assert have == old_keys and set(hits) == fixed-physical and set(hits.values()) == {1}
    assert merge([],old)-common and {mesh.key(f) for f in merge([],old)-common} <= physical
    neighbors = list(exterior.values())
    original = old+neighbors
    ids = sorted({v for t in original for v in t})
    rows = np.searchsorted(nodes["id"],ids)
    assert np.array_equal(nodes["id"][rows],ids)
    mesh.point = dict(zip(ids,nodes["xyz"][rows]))
    assert all(tuple(mesh.point[i])==v for i,v in xyz.items())
    print(tag,"old",len(old),"neighbors",len(neighbors),"vertices",len(ids),
          "targets",len(targets),"potential_tets",math.comb(len(ids),4),flush=True)
    assert len(original) <= 128 and math.comb(len(ids),4) <= 1000000
    shells = [merge(s,neighbors) for s in targets]
    assert all(fixed & physical <= set(map(mesh.key,s)) for s in shells)
    # A symmetry coordinate can be subnormal. Scale each axis in integer arithmetic for signs and volume sums.
    ratios = {i:[float(x).as_integer_ratio() for x in mesh.point[i]] for i in ids}
    scale = [max(r[k][1] for r in ratios.values()) for k in range(3)]
    p = {i:tuple(n*(scale[k]//d) for k,(n,d) in enumerate(r)) for i,r in ratios.items()}
    assert all(v*d == n*scale[k] for i,r in ratios.items() for k,((n,d),v) in enumerate(zip(r,p[i])))
    def det(t):
        a,b,c,d = map(p.get,t)
        return dot(sub(d,a),cross(sub(b,a),sub(c,a)))
    assert all(det(t)>0 for t in original)
    index = {k:i for i,k in enumerate(combinations(ids,3))}
    def rhs(shell):
        b = np.zeros(len(index), dtype=np.int64)
        for f in shell:
            b[index[mesh.key(f)]] += parity(f)
        return b

    # A positive tetrahedron contributes its four oriented faces. Minimize replaced neighbors first.
    cols,sign,cost,keys = [],[],[],[]
    for k in combinations(ids,4):
        v = det(k)
        if not v:
            continue
        keys.append(k)
        cols.extend(index[f] for f in combinations(k,3))
        sign.append(1 if v>0 else -1)
        cost.append(-257 if k in exterior else -1 if k in old_keys else 1)
    weights = (np.array(sign,dtype=np.int8)[:,None]*[1,-1,1,-1]).ravel()
    mat = csc_matrix((weights,cols,np.arange(0,len(cols)+1,4)),shape=(len(index),len(keys)))
    assert np.array_equal(mat @ (np.array(cost)<0).astype(int),rhs(merge([],original)))
    goals = np.stack([rhs(s) for s in shells],axis=1)
    system = vstack([hstack([mat,-csc_matrix(goals)]),csc_matrix([[0]*len(keys)+[1]*len(goals[0])])])
    c = np.r_[cost,np.arange(len(shells))/len(shells)]
    # Relaxed weights only propose connectivity. Validate a discrete result against the integer system.
    bounds = np.tile([0.,1.], (len(c),1))
    minimum = mesh.prebl_floor(original)
    while True:
        result = linprog(c,A_eq=system,b_eq=[0]*len(index)+[1],bounds=bounds,method="highs-ds",
                         options={"time_limit":180})
        print(tag,result.message,flush=True)
        if not result.success:
            return
        chosen = np.rint(result.x).astype(np.int64)
        if not np.array_equal(system@chosen,np.r_[np.zeros(len(index)),1]):
            print(tag,"fractional, inconclusive",np.max(abs(chosen-result.x)))
            return
        # Separate connectivity from the pre-existing aspect floor. Even including every neighbor
        # cannot lower the admissible floor below this minimum.
        bad = [i for i in np.flatnonzero(chosen[:len(keys)]) if mesh.shape(keys[i]) < minimum]
        if not bad:
            break
        assert all(bounds[i,1] and cost[i]>0 for i in bad)
        print(tag,"excluded by floor",minimum,[(keys[i],mesh.shape(keys[i])) for i in bad],flush=True)
        bounds[bad,1] = 0
    target, = np.flatnonzero(chosen[len(keys):])
    cells = [keys[i] if sign[i]>0 else (keys[i][1],keys[i][0],*keys[i][2:]) for i in np.flatnonzero(chosen[:len(keys)])]
    kept = set(exterior) & set(map(mesh.key,cells))
    release = [v for k,v in exterior.items() if k not in kept]
    fresh = [t for t in cells if mesh.key(t) not in kept]
    affected = old + release
    fixed_shell = merge(targets[target], release)
    counts = Counter(mesh.key(f) for t in fresh for f in faces(t))
    assert 0 < len(fresh) <= 128 and all(det(t)>0 for t in fresh) and max(counts.values())==2
    assert merge([],fresh)==fixed_shell
    assert sum(det(t) for t in fresh)==sum(det(f+(ids[0],)) for f in fixed_shell)
    assert all(set(t) <= {v for c in affected for v in c} for t in fresh)
    ratio = min(map(mesh.shape,fresh))
    floor = mesh.prebl_floor(affected)
    print(tag,"disk",target,"released",len(release),"old/new",len(affected),len(fresh),
          "min_ratio",ratio,"floor",floor,"passes_floor",ratio>=floor,flush=True)
    assert ratio>=floor
    with Path(tag+".bounded").open("x") as out:
        print(target,len(affected),len(fresh),file=out)
        for tet in affected + fresh:
            print(*tet,file=out)


assert __debug__
for name in sys.argv[1:]:
    assert name in {"210093"}
    screen(name,Path("independent")/(name+".dat"))
