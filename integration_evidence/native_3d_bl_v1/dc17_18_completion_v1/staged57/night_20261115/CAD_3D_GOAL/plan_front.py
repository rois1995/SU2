"""Predict a normal transition on the M6 base and install it only in a private replay input."""
from heapq import heappush, heappop
from itertools import combinations
from pathlib import Path
import shutil
import numpy as np
from stars import sidecar

assert __debug__
source = Path("../h8observer2")
field = Path("../goal_heights1/field")
_, base, original = sidecar(source/"adapted_mesh_adap_00001.su2.native_bl_base")
_, outer, cells = sidecar(source/"front-outer.bin")
_, bl, protected = sidecar(source/"front-protected.bin")
c = np.genfromtxt(field/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
tri = np.loadtxt(field/"triangles.csv",dtype=int,delimiter=",")
assert np.array_equal(np.loadtxt(source/"front-wall.txt",dtype="u8"),c["front"][tri])
assert len(c)==8181 and len(cells)==215411 and len(protected)==1645164
for key in ["id","owner","sensor"]:
    assert np.array_equal(original[key],cells[key])
indices = np.searchsorted(outer["id"],cells["v"])
back = np.zeros(len(outer),dtype=np.uint64)
back[indices] = original["v"]
assert np.array_equal(outer["id"][indices],cells["v"]) and np.array_equal(back[indices],original["v"])
assert np.array_equal(np.sort(back),base["id"])
wall = np.searchsorted(outer["id"],c["front"])
assert np.array_equal(back[wall],c["wall"])
m = base["metric"][np.searchsorted(base["id"],back)][:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)
x = np.column_stack([c[k] for k in "xyz"])
d = np.column_stack([c["d"+k] for k in "xyz"])
h = c["h0"]
# Compute the analytic terminal front before using any observed stops or moved coordinates.
miter = c["miter"]
ray = np.minimum(2.85,miter)
physical = h*miter+(c["target_T"]-h)*ray
front = x+physical[:,None]*d
a,b,s = front[tri].transpose(1,0,2)
area = np.cross(b-a,s-a)
normal = np.zeros_like(x)
for t in tri.T:
    np.add.at(normal,t,area)
normal /= np.linalg.norm(normal,axis=1)[:,None]
assert np.isfinite(normal).all()
# Use precisely the node floors and hgrad of the control, extending the normal along the shortest graded path.
ini = np.maximum(2*h*c["growth"]**(c["layers"]-1),5e-4)
assert np.all((ini>=1e-4)&(ini<=100))
adjacent = [set() for _ in outer]
for i,j in combinations(range(4),2):
    for u,v in indices[:,[i,j]]:
        adjacent[u].add(v)
        adjacent[v].add(u)
size = np.full(len(outer),100.)
size[wall] = ini
owner = np.full(len(outer),-1)
owner[wall] = np.arange(len(c))
q = []
for k,s in enumerate(wall):
    heappush(q, (size[s],k,s))
xyz = outer["xyz"]
while q:
    val,origin,i = heappop(q)
    if (val,origin)!=(size[i],owner[i]):
        continue
    for j in adjacent[i]:
        distance = val+.6*np.linalg.norm(xyz[i]-xyz[j])
        if (distance,origin)<(size[j],owner[j]):
            size[j],owner[j] = distance,origin
            heappush(q, (distance,origin,j))
assert np.all(owner>=0)
old = {}
for k in range(6):
    for line in (source/f"front-size-{k}.txt").read_text().splitlines():
        vid,value = line.split()
        assert old.setdefault(int(vid),float(value))==float(value)
assert np.all(size[wall] <= np.array([old[i] for i in c["front"]])*(1+1e-12))
unit = normal[owner]
dual = np.einsum("ni,nij,nj->n",unit,np.linalg.inv(m),unit)
gain = np.maximum(0,size**(-2)-1/dual)
result = m+gain[:,None,None]*np.einsum("ni,nj->nij",unit,unit)
np.linalg.cholesky(result)
assert np.max(np.einsum("ni,nij,nj->n",unit,np.linalg.inv(result),unit)/size**2)<1+1e-10
dest = Path("front-proposed.bin")
assert not dest.exists()
shutil.copyfile(source/"front-outer.bin",dest)
new = np.memmap(dest,mode="r+",offset=48,dtype=outer.dtype,shape=len(outer))
new["metric"] = result.reshape(-1,9)[:,[0,1,2,4,5,8]]
new.flush()
_,after,retained = sidecar(dest)
assert np.array_equal(after["xyz"],outer["xyz"]) and np.array_equal(after["id"],outer["id"])
assert np.array_equal(cells,retained)
np.savetxt("ids.txt",[int(max(max(z[key]) for z in group)) for key,group in
                     [("id",(bl,outer)),("id",(protected,cells))]],fmt="%d")
print("Changed nodes",np.count_nonzero(gain),"of",len(gain),"including",np.count_nonzero(gain[wall]),"of",len(wall))
print("Source owner differs from own column at",np.count_nonzero(owner[wall]!=np.arange(len(wall))))
print("Range of graded size",size.min(),size.max())
