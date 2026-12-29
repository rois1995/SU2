"""Allow tangential motion in a sealed M6 stack and solve on the joint post-H8 volume."""
import ctypes as ct
import hashlib
from pathlib import Path
import sys
import numpy as np
from stars import sidecar
from volume import measures,report

assert __debug__
helper=Path(sys.argv[2])/"front_paths.py"
assert hashlib.sha256(helper.read_bytes()).hexdigest()=="2dffbe10cec0d47bac3dd649de1ed4856b6b100f5628c1de5e2014bb483e45da"
exec(helper.read_text().split("def inputs(")[0].replace("__file__","str(helper)"))
lib=ct.CDLL("./tangent.so")
assert lib.check()==0
root=Path(sys.argv[1])/"first"
c=np.genfromtxt(root/"columns.csv",names=True,delimiter=",",dtype=None,encoding="ascii")
tri=np.loadtxt(root/"triangles.csv",delimiter=",",dtype=int)
_,base,_=sidecar(root/"prebl.bin")
_,stack,inner=sidecar(root/"front-protected.bin")
nw,p,mesh=sidecar(root/"after_h9.bin")
assert nw==len(tri) and len(inner)==c["layers"][tri].sum()
assert (mesh["sensor"]==1).all()
def indices(ids,query):
    u=np.searchsorted(ids,query)
    assert np.array_equal(ids[u],query)
    return u

ip=indices(p["id"],stack["id"])
ic=indices(mesh["id"],inner["id"])
for name,a,b in (('coords',p['xyz'][ip],stack['xyz']),('verts',mesh['v'][ic],inner['v']),('unordered',np.sort(mesh['v'][ic],axis=1),np.sort(inner['v'],axis=1))):
    i=np.flatnonzero((a!=b).any(axis=1))
    print(name,len(a),len(i),i[:4],a[i[:2]],b[i[:2]])
for arr in (mesh,inner):
    print(arr['id'][:6],arr['v'][:3],arr['id'][-6:],arr['v'][-1])
skin=indices(p["id"],c["front"])
joint=indices(stack["id"],c["front"])
print("metric",np.sum(np.any(p["metric"][skin]!=stack["metric"][joint],axis=1)))
d=np.linalg.norm(p["xyz"][ip]-stack["xyz"],axis=1)
print("max",max(d),"first",max(d[len(c):2*len(c)]),"front",max(d[joint]))
print("delta",np.max(abs(p["xyz"][ip]-stack["xyz"]),axis=0))
