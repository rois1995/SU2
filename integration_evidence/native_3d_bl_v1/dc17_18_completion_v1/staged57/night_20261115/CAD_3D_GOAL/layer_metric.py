"""Measure the protected M6 tets against the requested row height and a priori directions."""
from pathlib import Path
import sys
import numpy as np
from stars import sidecar
from volume import measures, report

assert __debug__
old, field = map(Path,sys.argv[1:])
_,base,_ = sidecar(old/"adapted_mesh_adap_00001.su2.native_bl_base")
_,nodes,cells = sidecar(old/"front-protected.bin")
c = np.genfromtxt(field/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
tri = np.loadtxt(field/"triangles.csv",dtype=int,delimiter=",")
assert np.array_equal(np.loadtxt(old/"front-wall.txt",dtype="u8"),c["front"][tri])
assert (len(c),len(tri),len(cells))==(8181,16128,1645164)
x = np.column_stack([c[k] for k in "xyz"])
d = np.column_stack([c["d"+k] for k in "xyz"])
v = np.searchsorted(base["id"],c["wall"])
assert np.array_equal(base["id"][v],c["wall"]) and np.array_equal(base["xyz"][v],x)
m = base["metric"][v][:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)
inv = np.linalg.inv(m)
h,g,end = c["h0"],c["growth"],c["layers"]
n = len(x)
added = len(nodes)-n-end.sum()
assert added==561 and end.min()>=1
assert np.array_equal(nodes["id"][:n],np.sort(c["wall"]))

# Decode the emit order, including the four children of a layer-one height correction.
column = np.full(len(nodes),-1,dtype=int)
column[:n] = np.argsort(c["wall"])
off = n
start = 0
last = np.empty(n,dtype=int)
mid = x.copy()
pos = x.copy()
rise = np.zeros(n)
stats = np.empty((2,len(cells),3))
kind = np.zeros(len(cells),dtype=int)
for k in range(1,end.max()+1):
    active = np.where(end>=k)[0]
    ix = np.arange(off,off+len(active))
    off += len(active)
    last[active] = ix
    column[ix] = active
    step = h*g**(k-1)
    ray = d*np.minimum(c["miter"],12.5 if k==1 else 2.85)[:,None]
    actual = np.minimum(step,c["target_T"]-rise)
    pos[active] += (ray*actual[:,None])[active]
    rise[active] += actual[active]
    np.testing.assert_allclose(nodes["xyz"][ix],pos[active],rtol=0,atol=2.e-15)
    count = (end[tri]>=k).sum(axis=1)
    stop = start+count.sum()+(3*added if k==1 else 0)
    block = slice(start,stop)
    tet = cells["v"][block]
    idx = np.searchsorted(nodes["id"],tet)
    assert np.array_equal(nodes["id"][idx],tet)
    col = column[idx]
    if k==1:
        cap = (col<0).any(axis=1)
        assert cap.sum()==4*added
        corrected = np.flatnonzero(cap)[::4]-3*np.arange(added)
        assert np.all(corrected%3==0)
        count[corrected//3] += 3
        off += added
    parent = np.repeat(np.arange(len(tri)),count)
    ids = tri[parent]
    assert np.all((col<0)|np.any(ids[:,None,:]==col[:,:,None],axis=2))
    if k==1:
        kind[block] = np.where(cap,1,0)
    else:
        assert col.min()>=0
        kind[block] = np.where(count[parent]==3,2,3)

    # Reference directions are defined by wall targets and the growth law alone.
    # The second prescription uses the analytic half-step before any reactive clipping.
    for j,surface in enumerate((x,mid+.5*ray*step[:,None])):
        a,b,r = surface[tri].transpose(1,0,2)
        normal = np.cross(b-a,r-a)
        normal /= np.linalg.norm(normal,axis=1)[:,None]
        dual = np.einsum("ni,nkij,nj->nk",normal,inv[tri],normal)
        scale = np.maximum(0,1/step[tri]**2-1/dual)
        full = m[tri]+scale[:,:,None,None]*np.einsum("ni,nj->nij",normal,normal)[:,None]
        loc = np.argmax(ids[:,None,:]==col[:,:,None],axis=2)
        tensor = full[parent[:,None],loc]
        if k==1:
            ii,jj = np.where(col<0)
            tensor[ii,jj] = full[parent[ii]].mean(axis=1)
        stats[j,block] = measures(nodes["xyz"][idx],tensor.reshape(-1,4,9)[:,:,[0,1,2,4,5,8]])
    mid += ray*step[:,None]
    start = stop
assert start==len(cells) and off==len(nodes) and np.array_equal(nodes["id"][last],c["front"])
assert np.array_equal(nodes["xyz"][last],np.loadtxt(old/"front-xyz.txt")[:,1:4])
for j,policy in enumerate(("wall_normal","analytic_normal")):
    report(policy,stats[j],cells["id"])
    for k,label in enumerate(("first","stellar","full","terminated_neighbor")):
        mask = kind==k
        report(label,stats[j,mask],cells["id"][mask])
