"""Classify exclusions from the same measurements. No additional CAD query or mesh change."""
from collections import Counter
from functools import lru_cache
import sys
import rim_support as test
from m6_region import key, turn
from rim_volume import check


def feasible(loop, scores):
    @lru_cache(None)
    def visit(i,j):
        if j == i+1:
            return [()]
        out = []
        for k in range(i+1,j):
            t = (loop[i],loop[k],loop[j])
            if scores[key(t)] <= 1:
                out.extend(a+b+(t,) for a in visit(i,k) for b in visit(k,j))
        return out
    return visit(0,len(loop)-1)


name, checkpoint = sys.argv[1:]
assert name in ("M6", "HLPW5")
queries, regions, physical = test.setup(name,checkpoint)
with open(name+"-support.in") as f:
    assert f.read() == "".join(" ".join(map(str,[i,*row]))+"\n" for i,row in enumerate(queries))
with open(name+"-support.out") as f:
    data = {int(i):(int(valid),float(dot),float(worst)) for i,valid,dot,worst in map(str.split,f)}
assert len(data)==len(queries)
for tag,fid,tol,g,loop,selected,old,fixed,base,asks in regions:
    old_min = min(map(test.mesh.shape, old))
    floor = test.mesh.prebl_floor(old)
    assert 0 < floor == min(.004, old_min)
    print("RATIO", name, tag, "old_min", old_min, "required", floor)
    def keep(condition):
        return {t:r if r <= 1 and condition(*data[asks[t]]) else float("inf") for t,r in base.items()}
    trimmed = keep(lambda ok,dot,d: ok)
    near = keep(lambda ok,dot,d: ok and d<=tol)
    turns, refusal, signed = [],Counter(),[]
    for sign in [1,-1]:
        oriented = keep(lambda ok,dot,d: ok and d<=tol and sign*dot>.05)
        n = test.count(loop,oriented)
        signed.append(n)
        if n == 0:
            continue
        assert n <= 80
        options = feasible(loop, oriented)
        assert len(options) == n
        for plan in options:
            out = check(plan,fixed,selected,old,test.stars,physical,test.cells)
            if out == "all_exposed" or out.startswith("exposed="):
                turns.append(round(turn(plan,g),4))
            else:
                refusal[out] += 1
    assert sum(signed)==len(turns)+sum(refusal.values())
    print(name,tag,fid,"samples",test.count(loop,base),"trim",test.count(loop,trimmed),
          "same_support_distance",test.count(loop,near),"signed",*signed,"shell_ok",len(turns),
          "turn_minmax",(min(turns),max(turns)) if turns else "-",dict(refusal))
