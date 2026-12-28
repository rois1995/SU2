"""Check the frozen H7 interface and count the production shape and length thresholds on both replays."""
from pathlib import Path
import re
import numpy as np
from stars import sidecar
from volume import audit

assert __debug__
source = Path("../h8observer2")
_, initial, _ = sidecar(source/"front-outer.bin")
tri = np.loadtxt(source/"front-wall.txt",dtype="u8")
keys = np.unique(tri)
boundary = np.unique(np.sort(tri,axis=1),axis=0)
assert len(keys)==8181 and len(boundary)==16128
for label,entry in [("control",source/"front-outer.bin"),("plan",Path("front-proposed.bin"))]:
    output = Path(label+".bin")
    _, vertices, cells = sidecar(output)
    _, start, _ = sidecar(entry)
    log = Path(label+".log").read_text()
    workers = sorted(map(int,re.findall(r"H8 rank=(\d+)",log)))
    assert workers==list(range(6)) and int(re.search(r"peak_KiB=(\d+)",log)[1])<=19073*1024
    a = np.searchsorted(vertices["id"],keys)
    b = np.searchsorted(initial["id"],keys)
    assert np.array_equal(vertices["id"][a],keys)
    assert np.array_equal(vertices["xyz"][a],initial["xyz"][b])
    assert np.array_equal(vertices["metric"][a],start["metric"][b])
    hits = np.isin(cells["v"],keys).sum(axis=1)
    tet = cells["v"][hits>=3]
    rows = np.concatenate([tet[:,np.arange(4)!=k] for k in range(4)])
    face,count = np.unique(np.sort(rows[np.isin(rows,keys).all(axis=1)],axis=1),axis=0,return_counts=True)
    assert count.max()<=2 and np.array_equal(face[count==1],boundary)
    print(label,"conforming contact triangles",len(boundary),"points",len(keys),"incident cells",sum(hits>0))
    for stage,path in [("before",entry),("after",output)]:
        measured = audit(path)
        exact = [int(n) for n in re.search(stage+r" cells=(\d+) shape=(\d+) long=(\d+) any=(\d+)",log).groups()]
        assert measured[0:1]+measured[3:]==exact
        if label=="control":
            old=[215411,4946,114411,114549] if stage=="before" else [544389,10058,178260,178467]
            print("Control versus 689410",stage,np.array(exact)-old)
            if stage=="before":
                assert old==exact
