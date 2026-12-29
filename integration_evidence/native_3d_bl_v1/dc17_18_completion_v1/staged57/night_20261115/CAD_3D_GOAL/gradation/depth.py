"""Reproduce the thickness sweeps, identify each first unsatisfied edge and its minimum path."""
from pathlib import Path
import heapq
import sys
import numpy as np

assert __debug__


def analyse(home, name):
    frame = np.loadtxt(home/(name+".csv"), delimiter=",")
    original, ids = frame[:,:2].astype(int).T
    if name == "control":
        with (home/"plan.dat").open("rb") as stream:
            nv, nt, ne = map(int, stream.readline().split())
            assert nv == len(frame)
            values = np.fromfile(stream, sep=" ")
            assert len(values) == 25*nv+5*nt+2*ne
            tri = values[25*nv:25*nv+5*nt].reshape(nt,5)[:,:3].astype(int)
    else:
        tri = np.loadtxt(home/"triangles.csv", delimiter=",", usecols=(0,1,2), dtype=int)
    assert np.array_equal(np.unique(tri),original)
    tri = np.searchsorted(original, tri)
    pairs = np.stack((tri, np.roll(tri,-1,axis=1)), axis=2)
    a, b = np.unique(np.sort(pairs.reshape(-1,2), axis=1),axis=0).T
    dx = frame[a,2:5]-frame[b,2:5]
    length = np.sqrt((dx*dx).sum(axis=1))
    alt, height, raw = frame[:,5], frame[:,6], frame[:,18]
    n = len(raw)
    print(home.name,name,"points",n,"edges",len(a))
    print("first height gradient violations",
          np.count_nonzero(np.maximum(alt[a],alt[b])*(1.-1.e-6) >
                          np.minimum(np.minimum(alt[a],alt[b])+.05*length,1.14*np.minimum(alt[a],alt[b]))))
    neighbours = [[] for _ in range(n)]
    for i,j,cost in zip(a.tolist(), b.tolist(), (.4*length).tolist()):
        neighbours[i].append((j,cost))
        neighbours[j].append((i,cost))
    floor = alt.tolist()
    start = raw.tolist()

    def sweeps(order):
        z=start.copy()
        for _ in range(16):
            changed=False
            for i in order:
                for j,weight in neighbours[i]:
                    allowed=z[i]+weight
                    if allowed<z[j]*(1.-1.e-6):
                        z[j]=max(floor[j],allowed)
                        changed=True
            if not changed: break
        return np.array(z)
    old = sweeps(range(n))
    rev = sweeps(range(n-1,-1,-1))
    discrepancy = np.abs(old-height)
    print("max vs 16 sweeps",discrepancy.max(),"reversing visits changes",sum(np.abs(rev-old)>1.e-12*raw.max()))
    assert np.allclose(old,height,rtol=1.e-12,atol=1.e-15)
    dist=start.copy()
    via=np.full(n,-1)
    queue=[(value,i) for i,value in enumerate(dist)]
    heapq.heapify(queue)
    visits=0
    while queue:
        value,i=heapq.heappop(queue)
        if value!=dist[i]: continue
        visits+=1
        for j,cost in neighbours[i]:
            offer=max(floor[j],value+cost)
            if offer<dist[j]:
                dist[j]=offer
                via[j]=i
                heapq.heappush(queue,(offer,j))
    assert visits==n
    dist=np.array(dist)
    assert (dist>=alt).all() and (dist<=raw).all()
    def violations(z):
        return np.maximum(z[a],z[b])*(1.-1.e-6)-np.minimum(z[a],z[b])-.4*length
    residual=violations(height)
    print("slope violations",sum(residual>0),"reversed",sum(violations(rev)>0),"envelope",sum(violations(dist)>0),
          "lowered",sum(dist<height*(1.-1.e-6)),"max reduction",max(height-dist))
    for k in sorted(set(np.flatnonzero(residual>0)[:1].tolist()+[int(residual.argmax())])):
        if residual[k]<=0: continue
        i,j=a[k],b[k]
        if height[i]>height[j]: i,j=j,i
        print("edge",ids[i],ids[j],"length",length[k],"T",height[i],height[j],"allowed",height[i]+.4*length[k],
              "floor",alt[j],"excess",residual[k],"new T",dist[i],dist[j])
        path=[j]
        while via[path[-1]]>=0:
            path.append(via[path[-1]])
            assert len(path)<=n
        print("minimum path",len(path)-1,"edges","reverse-index steps",sum(np.diff(path)>0),"ids",ids[path[::-1]].tolist())
    assert (violations(dist)<=0).all()


for d in sys.argv[1:]:
    for label in ("control","current"):
        analyse(Path(d),label)
