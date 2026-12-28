"""Restrict one additional M6 private trial to the neighbours of the obstructed 5972 shell."""
from pathlib import Path
import os
import rim_support as test
from m6_region import key, triangulations
from neighbors_m6 import screen

assert __debug__
checkpoint=Path("m6free/prebl.bin")
_,regions,_=test.setup("M6",checkpoint)
region,=[r for r in regions if r[0]=="5972"]
tag,_,_,group,loop,selected,old,fixed,_,_=region
alt,=[s for s in triangulations(loop) if not group.intersection(map(key,s))]
ids=sorted({v for c in old for v in c})
assert len(ids)==6 and len(fixed)==6 and len(old)==3
os.chdir("m6free")
disk=Path(tag+".dat")
with disk.open("x") as out:
    print(len(ids),len(old),1,file=out)
    for i in ids:
        print(i,*(float(p).hex() for p in test.mesh.point[i]),file=out)
    for c in old:
        print(*c,file=out)
    print(len(fixed)+len(alt),file=out)
    for t in sorted(fixed.values())+list(alt):
        print(*t,file=out)
screen(tag,disk)
