"""Join the compact pre-BL trace index to the recorded stack defects of 689898."""
from collections import defaultdict
from pathlib import Path
import csv
import struct
assert __debug__
root=Path("../goal_balance1")
with (root/"base/prebl.bin").open("rb") as f:
    f.seek(48+80*sum(struct.unpack("<QIIQQQQ",f.read(48))[4:6]))
    atlas=struct.unpack("<8Qd",f.read(72))[7]
    f.seek(-atlas,2)
    sid,_,identity,_,r,e,c,b,s,t,_=struct.unpack("<3Qd7Q",f.read(88))
    assert sid==1 and identity
    f.seek(16*r+24*e,1)
    corners=set(struct.unpack(f"<{c}Q",f.read(c*8)))
    f.seek(16*(b+s),1)
    locked=set(corners)
    edges=set()
    for _ in range(t):
        a,b,n=struct.unpack("<3Q",f.read(24))
        assert a<b and n and (a,b) not in edges
        edges.add((a,b))
        locked.update([a,b])
        for _ in range(n):
            f.seek(8,1)
            for _ in range(5):
                sign,x,y=struct.unpack("<3Q",f.read(24))
                assert sign<2 and y
                f.seek(8*(x+y),1)
moved={int(r["new"]) for r in csv.DictReader(open(root/"moves.csv"))}
assert len(moved)==1397 and not moved&locked
points={int(r["wall"]):tuple(float(r[k]) for k in "xyz") for r in csv.DictReader(open(root/"columns.csv"))}
buckets=defaultdict(lambda:[0]*5)
worst={}
def rows(name):
    with open(Path("../goal_balanced1")/(name+"-step.csv")) as f:
        yield from csv.DictReader(f)
for w,q in zip(rows("wall"),rows("quality")):
    tri=tuple(int(q[k]) for k in "abc")
    assert tri==tuple(int(w[k]) for k in "abc")
    key=(sum(v in locked for v in tri),sum(v in moved for v in tri))
    count=int(q["any"])
    short=float(w["Lmin"])<.2
    for i,k in enumerate([1,int(count>0),count,count*short,count if float(w["Linterface"])>1.8 else 0]):
        buckets[key][i]+=k
    if key not in worst or worst[key][0]<count:
        worst[key]=count,tri
print("locked moved stacks failed cells at_short at_long_front worst vertices location")
assert sum(v[0] for v in buckets.values())==20902 and sum(v[2] for v in buckets.values())==39281
for key,v in sorted(buckets.items()):
    count,tri=worst[key]
    print(*key,*v,count,*tri,*points[tri[0]])
