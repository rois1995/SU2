"""Cross-check every measured curve against 689689 and the equality of the initial mesh and reference."""
import csv
import math
from pathlib import Path
import struct
import sys
from collections import defaultdict, Counter

assert __debug__
old, saved=map(Path,sys.argv[1:3])
def read(file):
    with open(file) as f:
        yield from csv.DictReader(f)

def unique(data,cols):
    return {tuple(row[c] for c in cols) for row in data}

spans=defaultdict(list)
for row in read("spans.csv"):
    spans[int(row["edge"])].append(row)
legacy={int(row["edge"]):row for row in read(Path(__file__).with_name("legacy.csv"))}
assert set(legacy)==set(spans) and len(legacy)==144
changes=[]
for e,rs in spans.items():
    first=rs[0]
    assert (legacy[e]["a"],legacy[e]["b"])==(first["a"],first["b"])
    assert int(first["calls"])>=int(first["knots"])
    if first["smooth"]!=legacy[e]["old"]: changes.append(e)
    if first["smooth"]=="1":
        assert len(rs)==1 and float(first["end"])<float(first["start"])
    else:
        last=-math.inf
        for r in rs:
            low,high=map(float,(r["start"],r["end"]))
            assert float(r["first"])<=low<high<=float(r["last"]) and last<low
            last=high
print("curves",len(spans),"changed",changes,"normal pairs",sum(int(x[0]["calls"]) for x in spans.values()),
      "fallback",sum(int(x[0]["fallback"]) for x in spans.values()))
miss=Counter()
extra=Counter()
for row in read(old/"profile.csv"):
    e=int(row["edge"])
    if not math.isfinite(float(row["direct"])): continue
    angle=abs(float(row["direct"]))<math.cos(math.radians(15))
    physical=any(float(r["start"])<=float(row["t"])<=float(r["end"]) for r in spans[e])
    if angle and not physical: miss[e]+=1
    if not angle and physical: extra[e]+=1
print("miss",miss,"extra",extra,"curve 70")
for r in spans[70]:
    print([(float(r[k])-float(r["first"]))/(float(r["last"])-float(r["first"])) for k in ("start","end")])
assert 70 in changes and len(spans[70])==2 and not miss
if not Path("recovered.csv").is_file(): sys.exit(3)
original=list(read("recovered.csv"))
assert len(original)==97
pending=[r for r in original if r["split"]=="0"]
assert [(int(r["a"]),int(r["b"]),float(r["t0"]),float(r["t1"])) for r in pending]==[(1462,5339,0.,4.)]
if len(sys.argv)>3:
    edges=list(read(sys.argv[3]))
    assert len(edges)==len(original) and unique(edges,("a","b","edge","t0","t1"))==unique(original,("a","b","edge","t0","t1"))
    for r in edges:
        if r["a"]=="1462" and r["b"]=="5339":
            assert r["segments"]=="4"
            print("chain",r)
else:
    print("INCOMPLETE, four-member chain to check in its own coordinates",pending)
    edges=[r for r in original if r["split"]=="1"]
assert all(r["trace"]=="1" for r in original)
assert all(r["trace"]=="1" and r["split"]=="1" and min(float(r["t0"]),float(r["t1"]))<float(r["t"])<
           max(float(r["t0"]),float(r["t1"])) for r in edges)
recovered={tuple(sorted(map(int,(r["a"],r["b"])))) for r in edges if int(r["edge"])==70}
print("chains",Counter(int(r["edge"]) for r in edges),"6-17",len(recovered))
assert all((a,a+1) in recovered for a in range(673,684))
for key in sorted({int(r["edge"]) for r in edges}):
    part=[r for r in edges if int(r["edge"])==key]
    print(key,"segments",len(part),"max chord in",max(math.sqrt(sum(float(r[k])**2 for k in ("dx","dy","dz"))) for r in part))
before=list(read(old/"original-faces.csv"))
after=list(read("restored-faces.csv"))
assert unique(before,"abc")==unique(after,"abc")
assert unique(read(old/"original-points.csv"),["id","x","y","z"])==unique(read("restored-points.csv"),["id","x","y","z"])
for r in after:
    for label in ("ab","bc","ca"):
        if tuple(sorted((int(r[label[0]]),int(r[label[1]])))) in recovered: assert r[label]=="1"
with (saved/"input.bin").open("rb") as a, Path("updated.bin").open("rb") as b:
    head=a.read(40)
    assert head==b.read(40)
    _,version,ranks,wall,nv,nc=struct.unpack("<QIIQQQ",head)
    assert (version,ranks,wall,nv,nc)==(2,6,77264,219472,1224216)
    size_a,size_b=[struct.unpack("<Q",f.read(8))[0] for f in (a,b)]
    data=80*(nv+nc)
    while data:
        n=min(1<<20,data)
        assert a.read(n)==b.read(n)
        data-=n
    xa,xb=a.read(),b.read()
    assert len(xa)==size_a and len(xb)==size_b
    assert xa[:56]==xb[:56] and xa[64:72]==xb[64:72]
    _,_,_,_,np,nf,_,na,_=struct.unpack_from("<8Qd",xa)
    assert len(xa)==72+np*72+nf*32+na
    assert xa[72:len(xa)-na]==xb[72:len(xa)-na]
    print("same volume",nv,nc,"same parameters and boundary faces",np,nf,"old/new payload",size_a,size_b)
assert Path("reloaded.native_ref").read_bytes()==Path("updated.native_ref").read_bytes()
print("same reference after decoding and model reattachment")
if len(sys.argv)==3: sys.exit(4)
