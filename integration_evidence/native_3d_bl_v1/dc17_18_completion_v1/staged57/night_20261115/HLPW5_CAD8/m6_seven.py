"""Test the one diagonal with a dense forward gain on the same six-disk control."""
from collections import defaultdict
import os
import numpy as np
from m6_combined import (all_old, all_new, cells, points, traces, mesh,
                         key, contacts, merge, canonical, test)

# The six-disk exporter has moved into m6free. Keep its artifacts immutable.
rows = np.loadtxt("wall.csv", delimiter=",", skiprows=1)
changed = np.loadtxt("changed.dat")
target = key(rows[7380,1:4])
assert target == (64451, 66257, 67937)
mesh.adjacent = defaultdict(list)
stars, physical = test.volume.index(cells, np.asarray(target))
edge = (66257, 67937)
assert edge not in traces
group = {key((*edge, v)) for v in mesh.adjacent[edge]}
assert target in group and group <= physical and len(group) == 2
selected = stars[edge]
old = [tuple(map(int,cells["v"][j])) for j in sorted(selected)]
assert len(old) == 2 and not all_old.intersection(map(key,old))
mesh.point.update((v,points[v]) for tet in old for v in tet)
shell = mesh.boundary(old)
loop = mesh.ring({t for t in shell if key(t) in group})
fixed = {key(t):t for t in shell if key(t) not in group}
alt, = [disk for disk in mesh.triangulations(loop) if not group.intersection(map(key,disk))]
fresh = []
test.volume.check(alt,fixed,selected,old,stars,physical,cells,fresh)
assert len(fresh) == 2 and all(mesh.signed(t)>0 for t in fresh)
assert min(map(mesh.shape,fresh)) >= mesh.prebl_floor(old)
a,b = merge([],old), merge([],fresh)
assert set(map(key,a-b)) == group and set(map(canonical,alt)) == b-a
assert set(map(key,b-a)).isdisjoint(physical)
all_old.update(map(key,old))
all_new.extend(fresh)
assert len(all_old)==35 and len(set(map(key,all_new)))==len(all_new)==27
indices = [i for i,r in enumerate(rows) if key(r[1:4]) in group]
assert len(indices)==2 and np.array_equal(rows[indices,4:13],changed[indices])
print("witness rows", indices, "flip", edge, "->", alt, "min_ratio", min(map(mesh.shape,fresh)))
for i, t in zip(indices,alt):
    changed[i]=points[list(t)].ravel()
os.mkdir("witness")
os.chdir("witness")
np.savetxt("changed.dat",changed,fmt="%.17g")
contacts(all_old,all_new,cells,points)
