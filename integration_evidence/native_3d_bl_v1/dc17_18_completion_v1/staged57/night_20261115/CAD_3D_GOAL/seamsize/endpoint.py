import csv,math,struct
from pathlib import Path
assert __debug__
pairs=[(600,601,63),(5601,5602,98),(5622,5623,97),(5646,5647,96),(5755,5756,93),(5779,5780,92),(8233,9675,112),(25533,42443,113)]
def get(i):
    f.seek(48+80*i)
    v,*p=struct.unpack('<Q3d',f.read(32))
    assert v==i
    return p
with Path('goal_seam1/profile.csv').open() as p:
    rows=[(int(r["edge"]),tuple(float(r[i]) for i in "xyz")) for r in csv.DictReader(p) if float(r["f"]) in (0.,1.)]
assert len(rows)==288
with Path('goal_fresh2/input.bin').open('rb') as f:
    for i,j,vid in pairs:
        a,b=get(i),get(j)
        d=math.dist(a,b)
        mid=[(x+y)*.5 for x,y in zip(a,b)]
        print(i,j,vid,"length",round(d,8))
        for _,k,x in sorted((math.dist(x,mid),k,x) for k,x in rows)[:3]:
            print("  edge",k,"fraction",round(sum((x[l]-a[l])*(b[l]-a[l]) for l in range(3))/d**2,10),
                  "closest end","%.10g"%min(math.dist(x,a),math.dist(x,b)))
