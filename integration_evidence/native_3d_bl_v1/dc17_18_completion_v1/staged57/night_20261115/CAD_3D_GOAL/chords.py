"""Read saved wall chords with their original pre-BL, displaced and H8 transition metrics."""
from pathlib import Path
import sys
import numpy as np
from stars import sidecar

for name in sys.argv[1:]:
    path = Path(name)
    nw, base, _ = sidecar(path/"prebl.bin")
    _, front, _ = sidecar(path/"front-outer.bin")
    c = np.genfromtxt(path/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
    tri = np.loadtxt(path/"triangles.csv",dtype=int,delimiter=",")
    assert len(tri)==nw and np.array_equal(np.loadtxt(path/"front-wall.txt",dtype="u8"),c["front"][tri])
    edges = np.unique(np.sort(np.stack([tri.ravel(),np.roll(tri,-1,axis=1).ravel()],axis=1)),axis=0)
    wall = base[np.searchsorted(base["id"],c["wall"])]
    skin = front[np.searchsorted(front["id"],c["front"])]
    assert np.array_equal(wall["id"],c["wall"]) and np.array_equal(skin["id"],c["front"])
    print(path,nw,len(c),len(edges))
    marks = []
    for stage,points,field in (("base",wall,wall),("moved",skin,wall),("transition",skin,skin)):
        a,b = edges.T
        d = points["xyz"][a]-points["xyz"][b]
        m = field["metric"][:,[0,1,2,1,3,4,2,4,5]].reshape(-1,3,3)
        lengths = [np.sqrt(np.einsum("ni,nij,nj->n",d,m[index],d)) for index in (a,b)]
        hi,lo=np.maximum(*lengths),np.minimum(*lengths)
        assert np.all(lo>0)
        r=lo/hi
        length=hi*(2./3.)*(1+r+r*r)/(1+r)
        bad = length>1.8
        marks.append(bad)
        print(stage,"min p50 p95 max",*np.percentile(length,[0,50,95,100]),"long",bad.sum(),
              "over diagonal allowance",(length**2+1>1.8**2).sum(),
              "worst wall IDs",c["wall"][edges[length.argmax()]])
    assert np.all(~marks[1]|marks[2])
    print("introduced by motion",np.sum(marks[1]&~marks[0]),"by transition",np.sum(marks[2]&~marks[1]),
          "long from start",np.sum(marks[2]&marks[0]))
    # Flat midpoint construction screen on the saved triangles, independent of CAD placement.
    x = wall["xyz"]
    def altitude(a,b,z):
        scale = np.maximum.reduce([np.linalg.norm(b-a,axis=1),np.linalg.norm(z-a,axis=1),np.linalg.norm(z-b,axis=1)])
        return np.linalg.norm(np.cross(b-a,z-a),axis=1)/scale
    sides = np.column_stack((tri.ravel(),np.roll(tri,-1,axis=1).ravel()))
    pair, ids = np.unique(np.sort(sides,axis=1),axis=0,return_inverse=True)
    assert np.array_equal(pair,edges)
    a,b = x[sides.T]
    z = x[np.roll(tri,1,axis=1).ravel()]
    alt = np.minimum(altitude(a,(a+b)*.5,z),altitude((a+b)*.5,b,z))
    limit = 0.7*1e-4
    low = np.full(len(pair),np.inf)
    np.minimum.at(low,ids.reshape(-1),alt)
    print("base long flat midpoint below the M6 altitude floor",np.sum(marks[0]&(low<limit)),
          "min p5 p50 p95 max in mm",np.percentile(low[marks[0]],[0,5,50,95,100])*1000)
