"""Combine the two verified replacements on the original HLPW5 snapshot, without writing into it."""
from pathlib import Path
import os
import numpy as np
from stars import sidecar
from rim_verify import parity, faces


def key(v):
    return tuple(sorted(map(int,v)))


def wall_and_cells():
    old, new, walls = set(), [], {}
    for fid, run in [(6,'vol6p'),(7,'vol7')]:
        root = Path('..') / run
        log = (root/'trial.log').read_text()
        assert ' refusal=0\n' in log and 'PATCH step=1 accepted=1\n' in log
        with (root/'proposals.dat').open() as f:
            def read(n):
                return [tuple(map(int,next(f).split())) for _ in range(n)]
            assert int(next(f))==1
            tag,face,n,m,r,a = read(1)[0]
            assert face==fid and r==a and n<=64 and m<=128
            old.update(map(key,read(n)))
            new.extend(read(m))
            remove, add = read(r),read(a)
            # NativeRemeshRun exports inward faces. PatchRepair consumes outward ones.
            inward = {key(f):f for t in new[-m:] for f in faces(t)}
            for before, after in zip(remove,add):
                assert parity(inward[key(after)]) == -parity(after)
                walls[key(before)] = (fid,after[::-1])
            assert not f.read().strip()
        print("plan",tag,face,n,m,r)
    assert len(old)==45 and len(set(map(key,new)))==len(new)==69 and len(walls)==24
    return old,new,walls


def write_surface(walls, xyz):
    source = Path(os.environ["CASE"])/'prebl_surface_cad8ab.csv'
    seen, patch = set(), {}
    # Require the exact oriented wall frontier of the original CSV.
    boundary = {}
    def insert(ids, sgn):
        for i,j in [(0,1),(1,2),(2,0)]:
            edge = ids[i],ids[j]
            k = key(edge)
            boundary[k] = boundary.get(k,0)+sgn*parity(edge)
    with source.open() as f, open("merged.csv","x") as out:
        out.write(next(f))
        for index,line in enumerate(f):
            row = line.rstrip().split(',')
            ids = tuple(map(int,row[1:4]))
            assert len(row)==15 and int(row[0])==index
            if key(ids) not in walls:
                out.write(line)
                continue
            assert key(ids) not in seen and row[-2]=="0" and float(row[-1])==.05
            seen.add(key(ids))
            fid,fresh = walls[key(ids)]
            assert np.array_equal(np.array(row[4:13],dtype=float).reshape(3,3),xyz[list(ids)])
            insert(ids,1)
            insert(fresh,-1)
            patch.setdefault(fid,set()).update(ids)
            out.write(','.join([row[0],*map(str,fresh),*map(str,xyz[list(fresh)].ravel()),*row[-2:]])+'\n')
    assert index+1==394194 and seen==walls.keys() and set(patch)=={6,7}
    assert not any(boundary.values()),"wall frontier mismatch"
    print("unchanged",index+1-len(seen),"replaced",len(seen),"oriented_boundary_ok")


def contacts(old, new, cells, xyz):
    # A strict coordinate gap is an exact separating plane. Preserve all touching boxes.
    q = xyz[np.array(new)]
    lo,hi = q.min(axis=1),q.max(axis=1)
    lower, upper = lo.min(axis=0), hi.max(axis=0)
    removed = set()
    kept = []
    for start in range(0,len(cells),65536):
        ids = cells['v'][start:start+65536]
        x = xyz[ids]
        assert np.isfinite(x).all()
        take = ((x.min(axis=1)<=upper) & (x.max(axis=1)>=lower)).all(axis=1)
        if not take.any():
            continue
        x,ids = x[take],ids[take]
        a,b = x.min(axis=1),x.max(axis=1)
        hit = np.zeros(len(ids),dtype=bool)
        for l,h in zip(lo,hi):
            hit |= ((a<=h)&(b>=l)).all(axis=1)
        for t in ids[hit]:
            k = key(t)
            if k in old:
                assert k not in removed
                removed.add(k)
            else:
                kept.append(tuple(map(int,t)))
    assert removed==old and kept
    vertices = sorted({v for t in new+kept for v in t})
    with open("pairs.dat","x") as stream:
        print(len(vertices),len(new),len(kept),file=stream)
        for v in vertices:
            print(v,*map(float,xyz[v]),file=stream)
        for t in new+kept:
            print(*t,file=stream)
    print("all old",len(cells),"new total",len(cells)+len(new)-len(old),
          "removed",len(removed),"fresh",len(new),"exterior candidates",len(kept))


if __name__=="__main__":
    assert __debug__
    _, nodes, cells = sidecar(Path("../prebl.bin"))
    assert nodes["id"][-1] < 10000000 and (nodes["id"][1:]>nodes["id"][:-1]).all()
    xyz = np.full((int(nodes["id"][-1])+1,3),np.nan)
    xyz[nodes["id"]] = nodes["xyz"]
    old,new,walls = wall_and_cells()
    write_surface(walls,xyz)
    contacts(old,new,cells,xyz)
