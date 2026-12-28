"""Reconcile both sides of the actual H7 interface and decompose metric lengths without editing any mesh."""
import hashlib
from pathlib import Path
import sys
import numpy as np

h = Path(__file__).resolve().parent.parent / "HLPW5_CAD8"
sys.path.insert(0, str(h))
from stars import sidecar

root = Path(sys.argv[1])
assert __debug__
expected = {name: digest for digest, name in (s.split() for s in (h/"cad9/h8observer2/outputs.sha256").read_text().splitlines())}


def checked(name):
    p = root/name
    with p.open('rb') as f:
        digest = hashlib.sha256()
        for data in iter(lambda: f.read(1 << 20), b''):
            digest.update(data)
    assert digest.hexdigest() == expected[name], p
    return p


def align(nodes, ids):
    idx = np.searchsorted(nodes["id"], ids)
    assert np.array_equal(nodes["id"][idx], ids)
    return nodes[idx]


def matrix(t):
    a,b,c,d,e,f = t.T
    return np.stack((a,b,c,b,d,e,c,e,f), axis=-1).reshape(-1,3,3)


def dot(a,b):
    return np.einsum("...i,...i->...", a,b)


def unit(x):
    return x/np.linalg.norm(x, axis=1)[:,None]


def length(d, m):
    # Same P1 integral as the solver. m is in front-vertex order.
    a,b = np.sqrt(np.einsum('ni,nkij,nj->nk', d, m[edges], d)).T
    return integrate(a,b)


def integrate(a,b):
    hi,lo = np.maximum(a,b), np.minimum(a,b)
    r = np.divide(lo,hi,out=np.zeros_like(lo),where=hi>0)
    return hi*(2./3.)*(1+r+r*r)/(1+r)


def report(name, values, limit=None):
    assert np.isfinite(values).all()
    counts = "" if limit is None else f" above_{limit}={np.sum(values>limit)}"
    print(name, "min,p50,p95,p99,max", *(f"{v:.10g}" for v in np.percentile(values,[0,50,95,99,100])), counts)


def boundary(cells, node_ids):
    # Count incidences even for tets with all four vertices on the interface.
    hits = np.isin(cells["v"], node_ids).sum(axis=1)
    tet = cells["v"][hits>=3]
    rows = np.concatenate([tet[:, np.arange(4)!=k] for k in range(4)])
    f, counts = np.unique(np.sort(rows[np.isin(rows,node_ids).all(axis=1)],axis=1),axis=0,return_counts=True)
    assert counts.max() <= 2
    return f[counts==1]


nw,w,base = sidecar(checked("adapted_mesh_adap_00001.su2.native_bl_base"))
_,x,outer = sidecar(checked("front-outer.bin"))
_,p,inner = sidecar(checked("front-protected.bin"))
assert (nw,len(outer),len(inner)) == (16128,215411,1645164)
for field in ("id","owner","sensor"):
    assert np.array_equal(base[field],outer[field]), field
tri = np.loadtxt(checked("front-wall.txt"),dtype=np.uint64)
ids, inv = np.unique(tri, return_inverse=True)
assert len(ids)==8181
face = inv.reshape(tri.shape)
canonical = np.unique(np.sort(tri,axis=1),axis=0)
assert len(canonical)==nw
for part in (inner,outer):
    assert np.array_equal(boundary(part,ids),canonical)
print("Matched triangles on both volumes",len(canonical))
front = align(x,ids)
protected = align(p,ids)
for field in ("xyz","metric"):
    assert np.array_equal(front[field], protected[field]), field
to_front = np.searchsorted(x["id"],outer["v"])
assert np.array_equal(x["id"][to_front],outer["v"])
back = np.zeros(len(x),dtype=np.uint64)
back[to_front] = base["v"]
assert np.array_equal(back[to_front],base["v"]) and np.unique(back).size==len(w)
wall = align(w,back[np.searchsorted(x["id"],ids)])
data = np.loadtxt(checked("front-xyz.txt"))
data = data[np.argsort(data[:,0])]
assert np.array_equal(data[:,0],ids) and np.array_equal(data[:,1:4],front['xyz'])
normal = data[:,4:]
sizes = {}
for i in range(6):
    for line in checked(f"front-size-{i}.txt").read_text().splitlines():
        vid,value=line.split()
        assert sizes.setdefault(int(vid),float(value))==float(value)>0
assert set(ids)==sizes.keys()
hf = np.array([sizes[i] for i in ids])
edges = np.unique(np.sort(np.concatenate([face[:,[k,(k+1)%3]] for k in range(3)]),axis=1),axis=0)
assert len(edges)==24308
a,b = edges.T
y = front["xyz"]
z = wall["xyz"]
delta = y-z
d0, d = z[b]-z[a], y[b]-y[a]
m = matrix(wall["metric"])
imposed = matrix(front["metric"])
lo,lp,li = length(d0,m),length(d,m),length(d,imposed)
assert (np.sum(lp>1.8), np.sum(li>1.8)) == (309,21186)
report("wall chord in m",np.linalg.norm(d0,axis=1))
report("displacement in m",np.linalg.norm(delta,axis=1))
report("endpoint shift difference in m",np.linalg.norm(d-d0,axis=1))
report("propagated h in m",hf)
report("pre-growth sensor",lo,1.8)
report("pushed sensor",lp,1.8)
report("published isotropic lower size",li,1.8)
print("new long edges after push", np.sum((lp>1.8)&(lo<=1.8)), "after size", np.sum((li>1.8)&(lp<=1.8)))

# Compare lower bounds on the frozen chords. The normal bound alone never establishes feasibility.
u,v,t=face.T
area = np.cross(y[v]-y[u],y[t]-y[u])
advanced = np.zeros_like(y)
for k in (u,v,t):
    np.add.at(advanced,k,area)
advanced = unit(advanced)
report("angle of normals in degrees",np.rad2deg(np.arccos(np.clip(abs(dot(normal,advanced)),0,1))))
for label,n in (("wall",normal),("advanced",advanced)):
    nn = n[:,:,None]*n[:,None,:]
    inv_h2 = 1/hf**2
    # For rank-one tensors evaluate the norm directly, including exactly tangential edges.
    def normal_length(v):
        return integrate(np.abs(dot(v,n[a]))/hf[a], np.abs(dot(v,n[b]))/hf[b])
    normal_component = normal_length(d)
    report(label+" normal chord",normal_component,1.8)
    report(label+" normal shift difference",normal_length(d-d0),1.8)
    # Minimum rank-one PSD increment retaining both M and nn'/h^2. The tangent plane is unchanged.
    alpha = np.maximum(0,inv_h2 - 1/dot(n,np.linalg.solve(m,n[...,None])[...,0]))
    test = m + alpha[:,None,None]*nn
    np.linalg.cholesky(test)
    assert np.max(dot(n,np.linalg.solve(test,n[...,None])[...,0])/hf**2) < 1+1e-10
    lm = length(d,test)
    assert np.all(lm>=lp*(1-1e-10))
    report(label+" directional bound with sensor",lm,1.8)
    if label=="wall":
        assert np.sum(normal_component>1.8)==1104
    for what,arr in (("isotropic",li),("normal",normal_component),("directional",lm)):
        j=arr.argmax()
        i,k=edges[j]
        print(label,what,"front",ids[i],ids[k],"wall",wall["id"][i],wall["id"][k],
              "L0,Lpush,Liso,Ln,Ldir",lo[j],lp[j],li[j],normal_component[j],lm[j],
              "h",hf[i],hf[k],"normal jump",dot(d[j]-d0[j],n[i]),dot(d[j]-d0[j],n[k]))
