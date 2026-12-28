"""Reorder the advance of each triangular front without moving a single point of the recorded M6 columns."""
from itertools import permutations
from pathlib import Path
import numpy as np
from stars import sidecar, vol6
from volume import measures

assert __debug__
source = Path("../h8observer2")
field = Path("../goal_heights1/field")
_, base, _ = sidecar(source/"adapted_mesh_adap_00001.su2.native_bl_base")
_, nodes, cells = sidecar(source/"front-protected.bin")
c = np.genfromtxt(field/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
tri = np.loadtxt(field/"triangles.csv",dtype=int,delimiter=",")
assert np.array_equal(np.loadtxt(source/"front-wall.txt",dtype="u8"),c["front"][tri])
assert (len(c),len(tri),len(cells))==(8181,16128,1645164)
x = np.column_stack([c[k] for k in "xyz"])
d = np.column_stack([c["d"+k] for k in "xyz"])
v = np.searchsorted(base["id"],c["wall"])
assert np.array_equal(base["id"][v],c["wall"]) and np.array_equal(base["xyz"][v],x)
m = base["metric"][v][:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)
inv = np.linalg.inv(m)
_,exterior,_ = sidecar(Path("front-proposed.bin"))
skin = np.searchsorted(exterior["id"],c["front"])
assert np.array_equal(exterior["id"][skin],c["front"])
transition = exterior["metric"][skin][:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)-m
h,g,end = c["h0"],c["growth"],c["layers"]
n = len(x)
added = len(nodes)-n-end.sum()
assert added==561 and end.min()>=1
assert np.array_equal(nodes["id"][:n],np.sort(c["wall"]))

# Edges of the same colour do not share a triangle. Each move reverses a whole lateral face.
edges = np.stack([tri, np.roll(tri,-1,axis=1)], axis=2)
pairs, eid, count = np.unique(np.sort(edges.reshape(-1,2),axis=1),axis=0,return_inverse=True,return_counts=True)
eid = eid.reshape(tri.shape)
assert (count<=2).all() and len(pairs)==24308
used = [set() for _ in tri]
batches = [[] for _ in range(5)]
indices = np.argsort(eid.ravel())
for edge, pos in enumerate(np.cumsum(count)-count):
    i,j = divmod(int(indices[pos]),3)
    p,q = divmod(int(indices[pos+1]),3) if count[edge]==2 else (len(tri),0)
    colour = next(b for b in range(5) if b not in used[i] and (p==len(tri) or b not in used[p]))
    used[i].add(colour)
    if p<len(tri):
        assert tuple(edges[i,j]) == tuple(edges[p,q,::-1])
        used[p].add(colour)
    batches[colour].append((edge,i,1<<j,p,1<<q))
batches = [np.array(a,dtype=int).T for a in batches if a]
assert all(len(u)==3 for u in used)


def normal(t):
    a,b,r = t.transpose(1,0,2)
    cross = np.cross(b-a,r-a)
    return cross / np.linalg.norm(cross,axis=1)[:,None]


def length(delta,a,b):
    qa = np.sqrt(np.einsum("...i,...ij,...j->...",delta,a,delta))
    qb = np.sqrt(np.einsum("...i,...ij,...j->...",delta,b,delta))
    hi = np.maximum(qa,qb)
    ratio = np.divide(np.minimum(qa,qb),hi,out=np.zeros_like(hi),where=hi>0)
    return hi*(2./3.)*(1+ratio+ratio*ratio)/(1+ratio)


def score(points,tensors):
    # Positive tetrahedra on this private geometry, then the existing quality measures from 689550.
    e = points[:,1:]-points[:,:1]
    det = np.linalg.det(e)
    uncertain = np.flatnonzero(abs(det)<=64*np.finfo(float).eps*np.prod(np.linalg.norm(e,axis=2),axis=1))
    for j in uncertain:
        det[j] = float(vol6(*points[j]))
    good = det>0
    data = np.zeros((len(points),5),dtype=int)
    data[:,0] = ~good
    q,j,line = measures(points[good], tensors[good].reshape(-1,4,9)[:,:,[0,1,2,4,5,8]]).T
    poor = (q<.2)|(j<.05)
    long = line>1.8
    data[good,1:4] = np.column_stack([poor|long,poor,long])
    return data


def proposals(k,a,b,metric,coupled):
    total = np.zeros((len(tri),8,5),dtype=int)
    total[:,[0,7],0] = 1  # Cycles cannot be split into three tetrahedra.
    for order in permutations(range(3)):
        rank = np.argsort(order)
        ix = int((rank<np.roll(rank,-1))@[1,2,4])
        now = a.copy()
        incoming = metric+np.where((end[tri]<k)[:,:,None,None],transition[tri],0) if coupled else metric
        outgoing = metric+np.where((end[tri]<=k)[:,:,None,None],transition[tri],0) if coupled else metric
        local = incoming.copy()
        for i in order:
            rows = np.flatnonzero(end[tri[:,i]]>=k)
            if not len(rows):
                continue
            tet = np.concatenate([now[rows],b[rows,i:i+1]],axis=1)
            tensor = np.concatenate([local[rows],outgoing[rows,i:i+1]],axis=1)
            data = score(tet,tensor)
            if k==1 and i==order[0]:
                height = h[tri[rows]].mean(axis=1)
                ratio = np.einsum("ni,ni->n", normal(tet[:,:3]),tet[:,3]-tet[:,0])/height
                data[ratio<.9,0] = 1
                cap = np.flatnonzero((ratio>1.08)&(data[:,0]==0))
                # Reproduce the existing four children, including the 689550 centroid sensor convention.
                if len(cap):
                    point = tet[cap,:3].mean(axis=1)
                    point += (tet[cap,3]-point)/ratio[cap,None]
                    xyz = np.concatenate([tet[cap],point[:,None]],axis=1)
                    tm = np.concatenate([tensor[cap],metric[rows[cap]].mean(axis=1)[:,None]],axis=1)
                    data[cap] = 0
                    for part in ([0,1,2,4],[0,1,4,3],[1,2,4,3],[2,0,4,3]):
                        data[cap] += score(xyz[:,part],tm[:,part])
                    data[cap,4] = 1
            total[rows,ix] += data
            now[rows,i] = b[rows,i]
            local[rows,i] = outgoing[rows,i]
    return total


def choose(k,totals,indices):
    # Lexicographic preference over at most two neighbouring prisms.
    costs = totals @ np.array([100000,256,8,8,1])
    costs = np.vstack([costs,np.zeros((1,8),dtype=int)])
    choice = np.r_[indices,0]
    changes = 0
    while True:
        prior = changes
        for e,i,a,j,b in batches:
            valid = end[pairs[e]].min(axis=1)>=k
            first,second = choice[i],choice[j]
            lower = costs[i,first^a]+costs[j,second^b] < costs[i,first]+costs[j,second]
            hit = valid&lower
            choice[i[hit]] ^= a[hit]
            inside = hit&(j<len(tri))
            choice[j[inside]] ^= b[inside]
            changes += hit.sum()
        if prior==changes:
            break
    assert choice[-1]==0
    for e,i,a,j,b in batches:
        shared = j<len(tri)
        assert np.all(((choice[i]&a)!=0)[shared] != ((choice[j]&b)!=0)[shared])
    rows = np.arange(len(tri))
    result = totals[rows, choice[:-1]]
    assert result[:,0].sum()==0
    lower_bound = totals[rows, np.argmin(costs[:-1],axis=1)]
    original = totals[rows,indices]
    assert original[:,0].sum()==0 and np.all(lower_bound[:,1]<=result[:,1])
    assert result[:,1].sum()<=original[:,1].sum()
    return np.stack((original,result,lower_bound)),changes


print("Quality on stored coordinates. Counts by policy and layer: invalid, any, shape, long, H9 caps, changes")
summary = np.zeros((3,5),dtype=int)
control = np.zeros(5,dtype=int)
demand = np.zeros((len(tri),7),dtype=int)
seen = np.zeros((len(pairs),3),dtype=bool)
offset = n
mid = x.copy()
pos = x.copy()
keys = c["wall"].astype("u8")
last = np.empty(n,dtype=int)
for k in range(1,end.max()+1):
    active = np.where(end>=k)[0]
    ix = np.arange(offset,offset+len(active))
    offset += len(active)+(added if k==1 else 0)
    last[active] = ix
    step = h*g**(k-1)
    ray = d*np.minimum(c["miter"],12.5 if k==1 else 2.85)[:,None]
    norm = normal((mid+.5*ray*step[:,None])[tri])
    dual = np.einsum("ni,nkij,nj->nk",norm,inv[tri],norm)
    scale = np.maximum(0,1/step[tri]**2-1/dual)
    metric = m[tri]+scale[:,:,None,None]*np.einsum("ni,nj->nij",norm,norm)[:,None]
    mid += ray*step[:,None]
    a = pos[tri]
    pos[active] = nodes["xyz"][ix]
    b = pos[tri]
    valid = (end[tri]>=k)
    other = np.roll(metric,-1,axis=1)
    shift_a,shift_b = np.roll(a,-1,axis=1),np.roll(b,-1,axis=1)
    moving = valid|np.roll(valid,-1,axis=1)
    axial = (length(b-a,metric,metric)>1.8)&valid
    chord = (np.maximum(length(shift_b-b,metric,other),length(shift_a-a,metric,other))>1.8)&moving
    diag = (np.minimum(length(shift_b-a,metric,other),length(shift_a-b,metric,other))>1.8)&moving&~chord
    for j,mask in enumerate((axial,chord,diag)):
        if j: seen[eid[mask],j] = True
        demand[:,j] += mask.any(axis=1)
    order = (keys[tri]>np.roll(keys[tri],-1,axis=1))@[1,2,4]
    independent = proposals(k,a,b,metric,False)
    control += independent[np.arange(len(tri)),order].sum(axis=0)
    joint = proposals(k,a,b,metric,True) if k>=min(end) else independent
    data,changes = choose(k,joint,order)
    counts = data.sum(axis=1)
    print(k,*counts.tolist(),changes)
    summary += counts
    demand[:,3:6] += data[:,:,1].T
    demand[:,6] += (data[2,:,1]>0)&(valid.sum(axis=1)<3)
    keys[active] = nodes["id"][ix]
assert offset==len(nodes) and np.array_equal(nodes["id"][last],c["front"])
print("Control before adding the transition term",control)
assert tuple(control)==(0,147949,13631,138295,561), control
print("ID, shared and independent",summary.tolist())
print("Affected faces by cause",np.count_nonzero(demand,axis=0),"unique chords and diagonals",seen[:,1:].sum(axis=0))
np.savetxt("demand.csv",np.column_stack([c["wall"][tri],demand]),delimiter=",",fmt="%d",
           header="a,b,c,axial_rows,chord_rows,diagonal_rows,ID_bad,shared_bad,minimum_bad,minimum_bad_taper_rows",comments="")
