"""Check the frozen target, full relabeling of the incident stars and coordinates."""
from pathlib import Path
import shutil
import struct
import re
import numpy as np
from stars import sidecar
from volume import audit
from atlas import traces
import check_prefix

assert __debug__
before=Path("../goal_elastic2/first/prebl.bin")
after=Path("rebuilt.bin")
check_prefix.verify(before)
single=check_prefix.verify(after,1)
w,p,c=sidecar(before)
u,q,d=sidecar(after)
assert w==u==20902 and p.shape==q.shape and len(d)==len(c)==224656
log=Path("wall.log").read_text()
rows=re.findall(r"^JOINT_SURFACE .*",log,re.M)
assert len(rows)==2 and all("passed=1" in row and "seam=valid" in row for row in rows)
assert re.search(r"^WALL_CONTACT calls=[1-9]",log,re.M)
table=np.atleast_1d(np.genfromtxt("moves.csv",delimiter=",",names=True))
assert len(table)>0 and np.all(table["trial"]<table["cost"])
assert np.isin(table["step"],[1,.5,.25]).all()
old,new=table["old"].astype("u8"),table["new"].astype("u8")
assert len(np.unique(old))==len(np.unique(new))==len(table)
n=np.searchsorted(q["id"],new)
m=np.searchsorted(p["id"],old)
assert np.array_equal(q["id"][n],new) and np.array_equal(p["id"][m],old)
assert not np.isin(old,q["id"]).any() and not np.isin(new,p["id"]).any()
assert np.array_equal(p[~np.isin(p["id"],old)],q[~np.isin(q["id"],new)])
lengths=np.linalg.norm(q["xyz"][n]-p["xyz"][m],axis=1)
assert np.all(lengths>0) and np.allclose(lengths,table["distance"],atol=0,rtol=1.e-13)
assert traces(before)==traces(after)
ids=q["id"].copy()
ids[n]=old

def signature(vertices,cells):
    vertex=vertices[np.searchsorted(cells[0]["id"],cells[1]["v"])]
    order=vertex.argsort(axis=1)
    group=[vertex,cells[1]["facets"],(cells[1]["mask"][:,None]>>np.arange(4))&1]
    result=np.column_stack([np.take_along_axis(x,order,axis=1).astype("u8") for x in group])
    order=np.lexsort(result[:,:4].T)
    return order,result[order]
src,a=signature(p["id"],(p,c))
dst,b=signature(ids,(q,d))
assert np.array_equal(a,b) and not np.any(np.all(a[:-1,:4]==a[1:,:4],axis=1))
# Match the unique oriented cell, boundary facet and all four vertex identities before restoring ownership.
target=Path("base/prebl.bin")
assert not target.exists()
owner=np.empty(len(d),dtype="<u4")
owner[dst]=c["owner"][src]
shutil.copyfile(after,target)
with target.open("r+b") as f:
    f.seek(12)
    f.write(struct.pack("<I",6))
    f.seek(48+len(q)*80)
    rows=d.copy()
    rows["owner"]=owner
    f.write(rows.tobytes())
assert check_prefix.verify(target)==single
_,vertices,restored=sidecar(target)
assert np.array_equal(vertices,q) and np.array_equal(restored,rows)
print("Rebound",len(old),"distance min/p50/max",np.percentile(lengths,[0,50,100]))
data=re.search(r"WALL_STEP .* first=(\d+) front=(\d+) panels=20902",log)
for label,count,end in zip(("first","long"),(1060,1042),map(int,data.groups())):
    delta=(table[label+"_before"]-table[label+"_after"])
    assert np.all(delta>=0) and count-end==delta.sum()
    print(label,count,end)
control=audit(before)
updated=audit(after)
assert updated[-1]<=control[-1]
assert (table["shape_before"]-table["shape_after"]).sum()==control[3]-updated[3]
peak,=re.findall(r"^JOINT_STOP peak_KiB=(\d+)",log,re.M)
assert 0<int(peak)<=19073*1024
