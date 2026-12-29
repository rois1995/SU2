"""Plan whole endpoint migrations on the initial volume, before inserting any chord point."""
import csv
from collections import Counter
from pathlib import Path
import numpy as np
from stars import sidecar

assert __debug__
root=Path("../goal_pair2")
_,nodes,cells=sidecar(root/"input.bin")
assert len(cells)==1224216 and len(nodes)==219472
refused=set()
requests=0
for rank in range(6):
    with (root/f"chords-{rank}.csv").open() as stream:
        for row in csv.DictReader(stream):
            if row["level"]=="16" and row["result"]=="1":
                requested=tuple(sorted((int(row["a"]),int(row["b"]))))
                refused.add(requested)
                requests+=1
anchors=set(v for pair in refused for v in pair)
assert requests==67 and len(refused)==35 and len(anchors)==52
parent={v:v for v in anchors}


def group(v):
    while parent[v]!=v:
        parent[v]=parent[parent[v]]
        v=parent[v]
    return v


marked=np.isin(cells["v"],np.array(sorted(anchors),dtype="u8"))
index=np.flatnonzero(marked.any(axis=1))
if not len(index):
    raise ValueError("No cells in the endpoint stars")
rows=[]
for i in index:
    touched=list(map(int,cells["v"][i,marked[i]]))
    rows.append(touched)
    for v in touched[1:]:
        a,b=group(touched[0]),group(v)
        parent[max(a,b)]=min(a,b)
owners={group(v):set() for v in parent}
for row,i in zip(rows,index):
    owners[group(row[0])].add(int(cells["owner"][i]))
chosen={v:min(owners[group(v)]) for v in parent}
before=cells["owner"]
after=before.copy()
for row,i in zip(rows,index):
    destination={chosen[v] for v in row}
    assert len(destination)==1
    after[i]=destination.pop()
assert np.all(after<=before) and np.array_equal(after[~marked.any(axis=1)],before[~marked.any(axis=1)])
split=Counter()
for v in anchors:
    assert set(after[index][[v in row for row in rows]])=={chosen[v]}
for a,b in sorted(refused):
    ring=index[[a in row and b in row for row in rows]]
    assert len(ring) and len(set(after[ring]))==1
    split[len(set(before[ring]))]+=1
print("Before first cuts",requests,"border attempts",len(refused),"edges",len(anchors),"vertices",len(owners),"components")
print("Incident ranks in original rings",sorted(split.items()),"total star cells",len(index),"moved",int((after!=before).sum()))
print("Original",np.bincount(before,minlength=6).tolist(),"proposed",np.bincount(after,minlength=6).tolist())
with open("ownership.csv","x") as f:
    writer=csv.writer(f,lineterminator="\n")
    writer.writerow(["vertex","group","owner"])
    for v in sorted(chosen):
        writer.writerow([v,group(v),chosen[v]])
