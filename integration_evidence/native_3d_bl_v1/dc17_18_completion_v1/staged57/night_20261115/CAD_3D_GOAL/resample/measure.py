"""Rebind changed stars to the incident owners and verify every retained target."""
from collections import defaultdict, Counter
from itertools import combinations
from pathlib import Path
import re
import shutil
import struct
import numpy as np
from stars import sidecar
from volume import audit
from atlas import traces
import check_prefix

assert __debug__
before=Path("../goal_balance1/base/prebl.bin")
after=Path("rebuilt.bin")
check_prefix.verify(before)
single=check_prefix.verify(after,1)
w,p,c=sidecar(before)
u,q,d=sidecar(after)
log=Path("wall.log").read_text()
proof=re.findall(r"^JOINT_SURFACE .*",log,re.M)
assert len(proof)==2 and all("passed=1" in row and "seam=valid" in row for row in proof)
assert re.search(r"^WALL_CONTACT calls=[1-9]",log,re.M)
table=np.atleast_1d(np.genfromtxt("drops.csv",delimiter=",",names=True))
removed=table["id"].astype("u8")
assert w==20902 and len(c)==224656 and len(removed)>0 and len(np.unique(removed))==len(removed)
assert u+2*len(removed)==w and np.all(table["new_score"]<table["old_score"])
assert len(p)-len(q)==len(removed) and np.array_equal(q,p[~np.isin(p["id"],removed)])
assert traces(before)==traces(after)
seed=re.search(r"WALL_SEED panels=20902 first=(\d+) front=(\d+)",log)
data=re.search(r"WALL_STEP .* first=(\d+) front=(\d+) panels=(\d+)",log)
assert int(data[3])==u
for label,count,end in zip(("first","long"),map(int,seed.groups()),map(int,data.groups())):
    delta=table[label+"_before"]-table[label+"_after"]
    assert np.all(delta>=0) and count-end==delta.sum()
    print(label,count,end)
control=audit(before)
updated=audit(after)
assert control[-1]==206 and updated[4]==0 and updated[-1]<=control[-1]

def faces(row):
    return combinations(sorted(map(int,row)),3)

# Unchanged cells retain their owners. Each connected group of new cells inherits the owners
# of the old cells which shared its boundary faces, propagated across the replacement.
same,old,new=np.intersect1d(c["id"],d["id"],assume_unique=True,return_indices=True)
for k in ("v","facets","mask","sensor"):
    assert np.array_equal(c[k][old],d[k][new]),k
rows=d.copy()
owners=rows["owner"]
owners[:]=6
owners[new]=c["owner"][old]
front=defaultdict(list)
for row in c[~np.isin(c["id"],same)]:
    for key in faces(row["v"]):
        front[key].append(int(row["owner"]))
known={key:r[0] for key,r in front.items() if len(r)==1}
pending=set(np.where(owners==6)[0])
assert len(pending)>0
while pending:
    next_layer={}
    for i in sorted(pending):
        votes=Counter(known[key] for key in faces(rows[i]["v"]) if key in known)
        if votes:
            owners[i]=min(votes,key=lambda k:(-votes[k],k))
            for key in faces(rows[i]["v"]):
                next_layer[key]=int(owners[i])
    assert next_layer
    pending={i for i in pending if owners[i]==6}
    known=next_layer

target=Path("base/prebl.bin")
assert not target.exists()
shutil.copyfile(after,target)
with target.open("r+b") as f:
    f.seek(12)
    f.write(struct.pack("<I",6))
    f.seek(48+len(q)*80)
    f.write(rows.tobytes())
assert check_prefix.verify(target)==single
_,vertices,restored=sidecar(target)
assert np.array_equal(vertices,q) and np.array_equal(restored,rows)
print("Drops",len(removed),"unchanged",len(same),"replaced",len(c)-len(same),"new",len(d)-len(same))
peak,=re.findall(r"^JOINT_STOP peak_KiB=(\d+)",log,re.M)
assert 0<int(peak)<=19073*1024
