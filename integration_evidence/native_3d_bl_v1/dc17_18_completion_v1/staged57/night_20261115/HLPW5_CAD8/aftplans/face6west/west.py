"""Find a connectivity witness for a prescribed non-star-shaped cavity, with no new vertices.

The floating point relaxation searches for incidence. Recheck integer incidence, orientation and
volume with exact binary64 rationals. A failed search is inconclusive. The solver still owns all
contact, interface and geometry decisions.
"""
from collections import Counter
from itertools import combinations
from pathlib import Path
import numpy as np
from scipy.optimize import linprog
from scipy.sparse import coo_matrix, hstack, vstack
from m6_region import boundary, key, shape, signed, turn, prebl_floor
import rim_support as test
import rim_volume as volume
from rim_kernel import pins


def inward(f):
    return min(f, f[1:]+f[:1], f[2:]+f[:2])


def connect(tag, old, shells):
    # The boundary of each positive tetrahedron must cancel at internal faces.
    ids = sorted({i for c in old for i in c})
    points = test.mesh.point
    for shell in shells:
        assert {i for t in shell for i in t} == set(ids)
        assert len(ids)<=32 and len(shell)==len(set(map(key,shell)))
    floor = prebl_floor(old)
    cells = []
    for t in combinations(ids,4):
        v = signed(t)
        if v:
            cells.append(t if v>0 else (t[1],t[0],t[2],t[3]))
    index = {t:i for i,t in enumerate(combinations(ids,3))}
    def sign(t):
        return 1 if inward(t)==key(t) else -1
    def rhs(shell):
        b = np.zeros(len(index), dtype=np.int64)
        for f in shell:
            b[index[key(f)]] = sign(f)
        return b
    # Face ordering toward the opposite vertex, as in boundary().
    ri,ci,values = [],[],[]
    for i,(a,b,c,d) in enumerate(cells):
        for f in [(a,b,c),(a,d,b),(a,c,d),(b,d,c)]:
            ri.append(index[key(f)])
            ci.append(i)
            values.append(sign(f))
    matrix = coo_matrix((values,(ri,ci)),shape=(len(index),len(cells))).tocsc()
    old_keys = set(map(key,old))
    keep = np.array([int(key(t) in old_keys) for t in cells])
    assert sum(keep)==len(old) and np.array_equal(matrix@keep,rhs(boundary(old)))
    targets = np.vstack(list(map(rhs,shells)))
    with open(tag+".dat","x") as stream:
        print(len(ids),len(old),len(shells),file=stream)
        for i in ids:
            print(i,*(float(x).hex() for x in points[i]),file=stream)
        for tet in old:
            print(*tet,file=stream)
        for shell in shells:
            print(len(shell),file=stream)
            for tri in sorted(shell):
                print(*tri,file=stream)
    print("SEARCH vertices",len(ids),"positive_tets",len(cells),"rows",len(index),
          "control_cells",sum(keep),"floor",floor,"shells",len(shells),flush=True)
    # First check whether any nonnegative combination even has the required oriented boundary.
    # This relaxation deliberately includes positive cells below the shape floor.
    system = vstack([hstack([matrix,-targets.T]),coo_matrix([[0]*len(cells)+[1]*len(shells)])])
    cost = np.r_[2-keep,np.arange(len(shells))/len(shells)]
    result = linprog(cost,A_eq=system,b_eq=[0]*len(index)+[1],method="highs-ds")
    if result.status==2:
        dual = linprog(np.zeros(len(index)),A_ub=vstack([-matrix.T,targets]),
                       b_ub=[0]*len(cells)+[-1]*len(shells),bounds=(None,None),method="highs-ds")
        if dual.success and max(abs(dual.x))<10000:
            for scale in (1,10,100,1000,10000):
                y = np.rint(scale*dual.x).astype(np.int64)
                # Four terms per tet and at most 128*4 per shell fit easily in int64.
                if min(matrix.T@y)>=0 and max(targets@y)<0:
                    print("OBSTRUCTION min_cell",min(matrix.T@y),"max_target",max(targets@y),
                          "control",rhs(boundary(old))@y,"nonzero",np.count_nonzero(y))
                    with open(tag+".separator","x") as stream:
                        for f,j in index.items():
                            if y[j]:
                                print(*f,y[j],file=stream)
                    return
    if not result.success:
        print("INCONCLUSIVE",result.message)
        return
    chosen = np.rint(result.x[:len(cells)]).astype(int)
    target = int(np.argmax(result.x[len(cells):]))
    shell = shells[target]
    if max(chosen)>1 or not np.array_equal(matrix@chosen,targets[target]):
        print("INCONCLUSIVE fractional",max(abs(result.x-np.rint(result.x))))
        return
    fresh = [t for t,x in zip(cells,chosen) if x]
    print("CANDIDATE index",target,"cells",len(fresh),"quality",min(map(shape,fresh)))
    if min(map(shape,fresh))<floor:
        print("REFUSED ratio below driver threshold")
        return
    assert 0<len(fresh)<=128 and not pins(fresh)
    assert all(signed(t)>0 for t in fresh)
    assert min(map(shape,fresh))>=floor
    assert {inward(f) for f in boundary(fresh)}=={inward(f) for f in shell}
    total = sum(signed(f+(ids[0],)) for f in shell)
    assert total>0 and total==sum(map(signed,fresh))
    print("WITNESS cells",len(fresh),"retained",len(set(map(key,fresh))&old_keys),
          "min_ratio",min(map(shape,fresh)), "vol6",float(total))
    return target,fresh


if __name__=="__main__":
    queries,regions,physical = test.setup("HLPW5","prebl.bin")
    with open("HLPW5-support.in") as stream:
        assert stream.read()=="".join(" ".join(map(str,[i,*q]))+"\n" for i,q in enumerate(queries))
    with open("HLPW5-support.out") as stream:
        data={int(i):(int(valid),float(dot),float(d)) for i,valid,dot,d in map(str.split,stream)}
    assert len(queries)==len(data)==756
    for tag in ("210093",):
        region, = [r for r in regions if r[0]==tag]
        _,fid,tol,group,loop,selected,old,_,base,asks = region
        expected = {"210093":(6,13,[],13,16),"306766":(7,26,[(204597,1552598)],28,80),"142130":(6,14,[],14,16)}[tag]
        assert (fid,len(old),pins(old))==expected[:3]
        extra = set().union(*(test.stars[e] for e in pins(old)))-selected
        selected |= extra
        old += [tuple(map(int,test.cells["v"][i])) for i in sorted(extra)]
        ids = sorted({v for c in old for v in c})
        rows = np.searchsorted(volume.nodes["id"],ids)
        assert np.array_equal(volume.nodes["id"][rows],ids)
        test.mesh.point.update(zip(ids,volume.nodes["xyz"][rows]))
        assert len(old)==expected[3] and not pins(old) and all(signed(c)>0 for c in old)
        scores = {}
        for t,r in base.items():
            scores[t] = float("inf")
            if r<=1:
                ok,dot,d = data[asks[t]]
                if ok and -dot>.05 and d<=tol:
                    scores[t]=r
        disks = test.feasible(loop,scores)
        assert len(disks)==expected[4]
        plans = sorted((max(base[key(t)] for t in p),turn(p,group),p) for p in disks)
        fixed = {f for f in boundary(old) if key(f) not in group}
        shells = []
        for ratio,angle,plan in plans:
            assert ratio<=1 and set(map(key,fixed)).isdisjoint(map(key,plan))
            shell = fixed|set(plan)
            assert not test.mesh.rim(shell)
            shells.append(shell)
        print("TARGET",tag,"best",plans[0][:2],"fixed",len(fixed))
        result = connect(tag,old,shells)
        if result:
            target,fresh = result
            ratio,angle,plan = plans[target]
            print("PLAN",target,ratio,angle)
            assert angle<90
            with Path(tag+".plan").open("x") as stream:
                print(tag,fid,len(old),len(fresh),len(group),len(plan),file=stream)
                for t in old+fresh+sorted(group)+[t[::-1] for t in plan]:
                    print(*t,file=stream)
