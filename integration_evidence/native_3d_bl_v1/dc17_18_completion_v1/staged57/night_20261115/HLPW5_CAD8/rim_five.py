"""One private HLPW5 volume and wall with all five tested fuselage disks."""
from collections import Counter
import csv
from pathlib import Path
import numpy as np
from rim_inward import wall_and_cells, write_surface, contacts, sidecar, key, faces, parity

assert __debug__
old, new, walls = wall_and_cells()
for path, log, count in (("../trial", "../trial/run.log", 2),
                         ("../face6west/vol6p", "../face6west/vol6p/trial.log", 1)):
    receipts = [line for line in Path(log).read_text().splitlines() if line.startswith("CAD_RIM ")]
    with (Path(path)/"proposals.dat").open() as stream:
        def read(n):
            return [tuple(map(int, next(stream).split())) for _ in range(n)]
        assert int(next(stream)) == len(receipts) == count
        for _ in range(count):
            tag, fid, n, m, r, a = read(1)[0]
            assert fid in (6,7) and n<=64 and m<=128 and r==a
            prefix = f"CAD_RIM tag={tag} fid={fid} cells={n} fresh={m} "
            assert sum(s.startswith(prefix) and s.endswith(" refusal=0") for s in receipts) == 1
            old.update(map(key,read(n)))
            fresh = read(m)
            new.extend(fresh)
            inward = {key(f):f for t in fresh for f in faces(t)}
            for before, after in zip(read(r),read(a)):
                assert parity(inward[key(after)]) == -parity(after)
                walls[key(before)] = (fid,after[::-1])
            print("plan", tag, fid, n, m, r)
        assert not stream.read().strip()
assert len(old)==79 and len(new)==len(set(map(key,new)))==115
assert len(walls)==len({key(f) for _,f in walls.values()})==53
with open("../active-witness.csv") as f:
    rows = {key(r[k] for k in "abc"):r for r in csv.DictReader(f)}
assert len(rows)==405 and walls.keys() <= rows.keys()
residual = [r for t,r in rows.items() if t not in walls]
assert len(residual)==352
for label, selected in (("captured", list(rows.values())), ("unmodified", residual)):
    print(label, "grouped", sorted(Counter((int(r["marker"]),r["class"]) for r in selected).items()))
    print(label, "over10", Counter(int(r["marker"]) for r in selected if float(r["ratio"])>10))
    for k in sorted({int(r["marker"]) for r in selected}):
        region = [r for r in selected if int(r["marker"])==k]
        top = max(region,key=lambda r:float(r["distance"]))
        print(label,"marker",k,"n",len(region),"peak",top["distance"],"at",top["tri"],top["x"],top["y"],top["z"])
_, nodes, cells = sidecar(Path("../prebl.bin"))
assert len(cells)==3020898 and nodes['id'][-1]<10000000 and (nodes["id"][1:]>nodes["id"][:-1]).all()
xyz = np.full((int(nodes["id"][-1])+1,3),np.nan)
xyz[nodes["id"]] = nodes["xyz"]
write_surface(walls,xyz)
contacts(old,new,cells,xyz)
