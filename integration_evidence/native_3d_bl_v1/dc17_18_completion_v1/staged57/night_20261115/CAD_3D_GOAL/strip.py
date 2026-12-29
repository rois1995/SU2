"""Simultaneous subdivision at the saved STEP feet on the initial CRM-HL grid."""
from itertools import permutations, combinations
from pathlib import Path
import sys
import numpy as np
from bindings import authority, data
from stars import sidecar, vol6

assert __debug__
root = Path(sys.argv[1])
trace = root/"goal_trace1"
old = root/"prebl1"
wall = np.loadtxt(trace/"initial.csv", skiprows=1, delimiter=",")
log = np.vstack([np.loadtxt(trace/f"coarse-{i}.csv", delimiter=",") for i in range(6)])
log = log[np.argsort(log[:,0])]
assert len(wall)==len(log)==77264 and np.array_equal(log[:,0], wall[:,0])
faces = wall[:,1:4].astype(int)
ratio = log[:,3] / wall[:,-1]
marked = np.flatnonzero((ratio>16)&(log[:,2]>=4)&(log[:,2]<=6)&(log[:,13]==0))

# A recorded nearest point is a hypothesis, never an authorization to change supports.
def key(e):
    return tuple(sorted(map(int,e)))


feet = {}
choice = {}
for i in marked:
    k = int(log[i,2])-4
    a,b = key((faces[i,k],faces[i,(k+1)%3]))
    w = wall[i,4:13].reshape(3,3)
    assert np.allclose((w[k]+w[(k+1)%3])/2,log[i,7:10],rtol=0,atol=1e-10)
    p = log[i,10:13]
    candidate = (log[i,3],int(log[i,1]),i)
    if (a,b) in feet:
        delta = np.linalg.norm(p-feet[a,b])
        if delta:
            print("two witnesses",a,b,choice[a,b],candidate,"separation",delta)
    if (a,b) not in feet or candidate<choice[a,b]:
        feet[a,b] = p
        choice[a,b] = candidate
    assert np.isclose(np.linalg.norm(p-log[i,7:10]),log[i,3],rtol=1e-9,atol=1e-10)

nw,nodes,cells = sidecar(old/"input.bin")
_,original,sheets = data(old/"input.bin")
assert nw==len(wall) and len(cells)==1224216
ends = list({v for a in feet for v in a})
affected = np.flatnonzero(np.isin(faces,ends).sum(axis=1)>=2)
surface = {i:list(map(int,faces[i])) for i in affected if any(key(e) in feet for e in combinations(faces[i],2))}
incident = {e:[i for i,t in surface.items() if set(e)<=set(t)] for e in feet}
active = {e for e,rows in incident.items() if len(rows)==2 and wall[rows[0],13]==wall[rows[1],13]}
assert all(len(incident[e]) in (1,2) for e in feet)
relevant = {i for e in active for i in incident[e]}
orig = original[np.isin(original[:,:3],ends).any(axis=1)]
ids = {key(f[:3]):int(f[3]) for f in orig}
facets,nets = authority(old,set(ids.values()))
sheet = {f:int(sheets[np.searchsorted(sheets[:,0],f),1]) for f in facets}
assert all(key(t) in ids for t in surface.values())
index = {e:-1-j for j,e in enumerate(sorted(active))}
xyz = {index[e]:feet[e] for e in active}
bulk = cells[np.isin(cells["v"],ends).sum(axis=1)>=2]
bulk = [c for c in bulk if any(key(e) in active for e in combinations(c["v"],2))]
vertices = sorted({int(p) for c in bulk for p in c["v"]})
records = nodes[np.searchsorted(nodes["id"],vertices)]
assert np.array_equal(records["id"],vertices)
xyz.update(zip(vertices,records["xyz"]))


def unit(a):
    assert np.linalg.norm(a)>0
    return a/np.linalg.norm(a)


def normal(triangle):
    a,b,c = (xyz[i] for i in triangle)
    return unit(np.cross(b-a,c-a))


def tangents(nets):
    mapped = {}
    for fid,net in nets.items():
        for i,(u,v) in enumerate(((3,8),(5,4),(7,6))):
            a = facets[fid][i]
            mapped.setdefault((a,sheet[fid]),[]).append(unit(np.cross(net[u]-net[i],net[v]-net[i])))
    return mapped


def split(simplex,order):
    parts = [list(simplex)]
    for e in order:
        a,b = e
        parts = [q for p in parts for q in (
            [[index[e] if v==end else v for v in p] for end in e] if a in p and b in p else [p])]
    return parts


def report(label,order):
    mapped = tangents(nets)
    nchild = nvol = inverted = folded = rejected = 0
    failed = set()
    for i in sorted(relevant):
        t = surface[i]
        fid = ids[key(t)]
        ref = normal(t)
        cuts = [e for e in order if set(e)<=set(t)]
        assert cuts
        for child in split(t,cuts):
            nchild += 1
            n = normal(child)
            j = min(max(d@n for d in mapped[v,sheet[fid]]) for v in child if v>=0)
            folded += int(ref@n<=.05)
            rejected += int(j<=0)
            if j<=0 or ref@n<=.05:
                failed.add(i)
    for c in bulk:
        verts = list(map(int,c["v"]))
        cuts = [e for e in order if set(e)<=set(verts)]
        assert cuts and vol6(*(xyz[v] for v in verts))>0
        for sub in split(verts,cuts):
            nvol += 1
            inverted += int(vol6(*(xyz[v] for v in sub))<=0)
    print(label,"new faces",nchild,"dot<=.05",folded,"mapped<=0",rejected,"faces affected",len(failed),
          "volume",nvol,"nonpositive",inverted)
    return failed


print("marked face samples",len(marked),"unique",len(feet),"two same-marker parents",len(active),
      "triangles",len(relevant),"tets",len(bulk))
order = sorted(active,key=lambda e:(-np.linalg.norm(feet[e]-(xyz[e[0]]+xyz[e[1]])/2),e))
blocked = report("decreasing displacement",order) | report("increasing displacement",order[::-1])
mapped = tangents(nets)
for e in order:
    if e!=(8240,25525) and e!=(8241,25525):
        continue
    for i in incident[e]:
        t = surface[i]
        sid = sheet[ids[key(t)]]
        for stage in ("single","group"):
            cuts = [e] if stage=="single" else [p for p in order if set(p)<=set(t)]
            opt = []
            for sequence in permutations(cuts):
                children = split(t,sequence)
                least = min(normal(t)@normal(ch) for ch in children)
                corner = min(max(d@normal(ch) for d in mapped[v,sid]) for ch in children for v in ch if v>=0)
                opt.append((min(least,corner),least,corner))
            print(e,i,sid,stage,"cuts",cuts,"best minimum parent and mapped cosine",*max(opt)[1:])
assert (8240,25525) in active and (8241,25525) in active

# Compare a quadratic edge interpolating the trimmed midpoint, elevated to cubic,
# only inside the failed panel. The CAD and the physical vertices stay fixed.
from math import factorial


def jacobian(net):
    # Floating-point screen of the 15 projected Bernstein coefficients.
    ij = [(3,0),(0,3),(0,0),(2,1),(1,2),(0,2),(0,1),(1,0),(2,0),(1,1)]
    pole = dict(zip(ij,net))
    slopes = {}
    for i in range(3):
        for j in range(3-i):
            weight = 2/(factorial(i)*factorial(j)*factorial(2-i-j))
            slopes[i,j] = (weight*(pole[i,j+1]-pole[i+1,j]), weight*(pole[i,j]-pole[i+1,j]))
    base = np.cross(net[1]-net[0],net[2]-net[0])
    result = np.zeros(15)
    for (i,j),(u,_) in slopes.items():
        for (k,l),(_,v) in slopes.items():
            a,b = i+k,j+l
            w = factorial(a)*factorial(b)*factorial(4-a-b)/24
            result[5*a-a*(a-1)//2+b] += w*(np.cross(u,v)@base)
    return 9*result.min()/(base@base)


assert abs(jacobian(np.array([(3,0,0),(0,3,0),(0,0,0),(2,1,0),(1,2,0),(0,2,0),(0,1,0),
                              (1,0,0),(2,0,0),(1,1,0)]))-1)<1e-14
assert blocked=={8862}
change = {e for i in blocked for e in active if set(e)<=set(surface[i])}
touched = {i for e in change for i in incident[e]}
old_nets = {ids[key(surface[i])]:nets[ids[key(surface[i])]] for i in touched}
assert min(jacobian(net) for net in old_nets.values())>0
for fid,net in old_nets.items():
    patch = net.copy()
    for k in range(3):
        a,b = facets[fid][k],facets[fid][(k+1)%3]
        e = key((a,b))
        if e not in change:
            continue
        p,q = xyz[a],xyz[b]
        offset = (feet[e]-(p+q)/2)*4/3
        offset *= min(1.,.30*np.linalg.norm(q-p)/np.linalg.norm(offset))
        patch[3+2*k] = (2*p+q)/3+offset
        patch[4+2*k] = (2*q+p)/3+offset
        def error(n):
            return np.linalg.norm((p+q+3*(n[3+2*k]+n[4+2*k]))/8-feet[e])
        print("edge",e,"facet",fid,"old and new midpoint deviations",error(net),error(patch))
    patch[9] = 1.5*patch[3:9].mean(axis=0)-.5*patch[:3].mean(axis=0)
    print("minimum normalized Bernstein coefficient",fid,jacobian(net),jacobian(patch))
    nets[fid] = patch
for e in change:
    controls = []
    for i in incident[e]:
        fid = ids[key(surface[i])]
        k, = [j for j in range(3) if key((facets[fid][j],facets[fid][(j+1)%3]))==e]
        row = nets[fid][3+2*k:5+2*k]
        controls.append(row if facets[fid][k]==e[0] else row[::-1])
    assert np.array_equal(*controls)
report("fitted decreasing",order)
report("fitted increasing",order[::-1])
