"""Resolve a shorter bound than the corner taper with the facing-wall rule."""
from pathlib import Path
import numpy as np
import sys
import re
import math
assert __debug__
home=Path(sys.argv[1])
reader=Path(__file__).with_name("limit.py").read_text()
exec(reader[reader.index("source="):reader.index("def describe(")])
span=Path(sys.argv[2]).read_text()
details=np.loadtxt(home.parent.parent/"goal_frame1/hlp/frames.csv",delimiter=",",skiprows=1,usecols=(8,9,15,16,17))
mesh=raw[25*nv:25*nv+5*nt].reshape(nt,5)
reader=Path(__file__).with_name("gap_regions.py").read_text()
def facing(v):
    incident=edges[(edges==v).any(axis=1)]
    other=incident.sum(axis=1)-v
    near=other[kinds[other]==2]
    j=near[np.argmin(np.linalg.norm(xyz[near]-xyz[v],axis=1))]
    L=np.linalg.norm(xyz[v]-xyz[j])
    assert j==other[np.argmin(np.linalg.norm(xyz[other]-xyz[v],axis=1))]
    corner=.8*L*factor[j]
    q=xyz[v]
    direction=details[v,2:]
    assert abs(np.linalg.norm(direction)-1.)<1.e-12
    good=~np.isin(initial,incident.ravel()).any(axis=1)
    good&=(n@direction<=-.2)&((xyz[initial].mean(axis=1)-q)@direction>0)
    indices=np.flatnonzero(good)
    scope=dict(p=xyz[initial[good]],np=np)
    exec(reader[reader.index("a,b,c=p.transpose"):reader.index("g=np.genfromtxt")],scope)
    i,gap=scope["closest"](q,2*corner)
    t=indices[i]
    predicted=.325*gap
    print("wall point",ids[v],"nearest crease",ids[j],"distance",L,"T corner",corner,"curvature",details[v,:2])
    print("patches",np.unique(mesh[(initial==v).any(axis=1),3]),"facing",int(mesh[t,3]),"panel",t,ids[initial[t]])
    print("normal dot",n[t]@direction,"radius",2*corner,"gap",gap,"T gap",predicted,"actual",T[v])
    print("origin",q,"direction",direction,"triangle",xyz[initial[t]])
    assert abs(predicted-T[v])<H*1.e-12 and predicted<corner
for key in np.unique([[int(i),int(j)] for i,j in re.findall(r"^side \[(\d+), (\d+)\]",span,re.M)]):
    v,=np.flatnonzero(ids==key)
    if not kinds[v]: facing(v)
