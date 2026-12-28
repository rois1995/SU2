"""Recompute NodalShape and P1 MetricLength on frozen SU2BLBAS tetrahedra."""
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
from stars import sidecar

assert __debug__


def measures(x, tensor):
    metric = tensor[:,:, [0,1,2,1,3,4,2,4,5]].reshape(len(x),4,3,3)
    mean = metric.mean(axis=1)
    v = np.linalg.det(x[:,1:] - x[:,:1]) * np.sqrt(np.linalg.det(mean))
    assert np.all(v > 0)
    product = np.ones((len(x),4))
    total = np.zeros(len(x))
    longest = np.zeros(len(x))
    for i,j in combinations(range(4),2):
        d = x[:,j] - x[:,i]
        squared = np.einsum("ni,nij,nj->n", d,mean,d)
        total += squared
        product[:,i] *= squared
        product[:,j] *= squared
        a,b = (np.sqrt(np.einsum("ni,nij,nj->n", d,metric[:,k],d)) for k in (i,j))
        hi = np.maximum(a,b)
        r = np.minimum(a,b)/hi
        longest = np.maximum(longest,hi*(2./3.)*(1+r+r*r)/(1+r))
    q = 12*np.cbrt(v/2)**2/total
    j = np.minimum(1,np.sqrt(2)*v/np.sqrt(product.max(axis=1)))
    data = np.column_stack((q,j,longest))
    assert np.isfinite(data).all()
    return data


def report(label, stats, ids):
    q,j,length = stats.T
    shape = (q<.2) | (j<.05)
    bad = shape | (length>1.8)
    counts = [len(q), *map(np.count_nonzero, (q<.2,j<.05,shape,length>1.8,bad))]
    extrema = [q.argmin(),j.argmin(),length.argmax()]
    print(label, "cells q J shape long any", *counts, "extrema (value,id)",
          *[(float(stats[k,col]),int(ids[k])) for col,k in enumerate(extrema)])
    return counts


def audit(path, wall=None, locations=None):
    nw,nodes,cells = sidecar(path)
    assert np.all(cells["sensor"]==1)
    stats = np.empty((len(cells),3))
    for start in range(0,len(cells),50000):
        block = slice(start,start+50000)
        indices = np.searchsorted(nodes["id"],cells["v"][block])
        assert np.array_equal(nodes["id"][indices],cells["v"][block])
        stats[block] = measures(nodes["xyz"][indices],nodes["metric"][indices])
    result = report(path,stats,cells["id"])
    if wall:
        faces = np.loadtxt(wall,delimiter=",",dtype="u8",usecols=(1,2,3),skiprows=1)
        assert len(faces)==nw
        tri = np.unique(np.loadtxt(locations,delimiter=",",dtype=int,usecols=2,skiprows=1,ndmin=1))
        assert np.all((tri>=0)&(tri<nw))
        for name,vertices in (("wall_vertex",faces),("witness_vertex",faces[tri])):
            if vertices.size:
                active = np.isin(cells["v"],vertices).any(axis=1)
                report(name,stats[active],cells["id"][active])
    return result


if __name__=="__main__":
    # Direct comparison to all six production NodalShape observers on the M6 skin and exterior.
    root = Path(sys.argv[1])
    counts = np.zeros(6,dtype=int)
    for rank in range(6):
        for line in (root/f"exterior-{rank}.txt").read_text().splitlines():
            if line.startswith("exterior before "):
                n,q,j,s,l,b = map(int,line.split()[3:9])
                counts += [n,q,j,s,l,s+l-b]
    assert np.array_equal(audit(root/"front-outer.bin"),counts)
    for base,locations in zip(sys.argv[2::2],sys.argv[3::2]):
        audit(Path(base)/"prebl.bin",Path(base)/"prebl.csv",locations)
