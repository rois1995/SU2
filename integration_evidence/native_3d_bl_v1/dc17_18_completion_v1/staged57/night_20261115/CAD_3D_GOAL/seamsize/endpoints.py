"""Check the change from an endpoint near-duplicate to subdivision of the actual trim segment."""
from pathlib import Path
import numpy as np
from stars import sidecar,vol6

assert __debug__
table=Path("endpoint-0.csv").read_bytes()
assert all(Path(f"endpoint-{i}.csv").read_bytes()==table for i in range(1,6))
queries=np.genfromtxt("endpoint-0.csv",names=True,delimiter=",")
assert len(queries)==8
_,nodes,cells=sidecar(Path("../goal_fresh2/input.bin"))
assert (len(nodes),len(cells))==(219472,1224216)
vertices=cells["v"]
active={98,112,113}
misses=0
for row in queries:
    i,j,k=map(int,[row["a"],row["b"],row["junction"]])
    selected=vertices[(vertices==i).any(axis=1)&(vertices==j).any(axis=1)]
    points=nodes[np.searchsorted(nodes["id"],selected)]
    assert np.array_equal(points["id"],selected)
    alt=[row[l] for l in "xyz"]
    ok=k in [row["left"],row["right"]]
    dims=int(row["dim"]),int(row["feature"])
    valid=ok==(k in active) and (dims[0]==1 if ok else dims==(0,k))
    valid=valid and row["code"]==row["back"]==0 and row["same"]==1 and row["minimum"]>0
    size=0
    for v,pts in zip(selected,points["xyz"]):
        assert vol6(*pts)>0
        for end in (i,j):
            x=pts.copy()
            x[v==end]=alt
            size+=vol6(*x)>0
    print(i,j,k,"initial",ok,"proposal",dims,"min length",row["minimum"],"positive",size,"of",len(selected)*2)
    misses+=int(not valid or size!=len(selected)*2 or not len(selected))
assert misses==0,misses
