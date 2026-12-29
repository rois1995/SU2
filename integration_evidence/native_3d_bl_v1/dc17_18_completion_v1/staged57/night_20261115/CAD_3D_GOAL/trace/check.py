from pathlib import Path
import struct,csv
root=Path("goal_closed2")
attempts={tuple(int(r[k]) for k in ("a","b")):r for r in csv.DictReader(open("goal_contour1/endpoint-0.csv"))}
pairs={}
for path in Path("goal_contour1").glob("chain-*.csv"):
    for r in csv.DictReader(path.open()):
        if r["depth"]!="0":continue
        p=tuple(sorted((int(r["i"]),int(r["j"]))))
        pairs.setdefault(p,{})[int(r["facet"])]=r["face"]
with (root/"input.bin").open("rb") as f:
    f.seek(48+80*sum(struct.unpack("<QIIQQQQ",f.read(48))[4:6]))
    atlas=struct.unpack("<8Qd",f.read(72))[7]
    f.seek(-atlas,2)
    sid,_,identity,_,r,e,c,b,s,t,_=struct.unpack("<3Qd7Q",f.read(88))
    f.seek(16*r+24*e+8*c+16*(b+s),1)
    traces={}
    for _ in range(t):
        a,b,n=struct.unpack("<3Q",f.read(24))
        face=[]
        for _ in range(n):
            face.append(struct.unpack("<Q",f.read(8))[0])
            for _ in range(5):
                sign,x,y=struct.unpack("<3Q",f.read(24))
                assert sign<2 and y
                f.seek(8*(x+y),1)
        traces[a,b]=face
cuts={}
for p in root.glob("chords-*.csv"):
    for r in csv.DictReader(p.open()):
        pair=int(r["a"]),int(r["b"])
        if pair in attempts: cuts.setdefault(pair,[]).append((r["result"],r["id"]))
for p,r in attempts.items():
    print(p,"proposal",r["dim"],r["feature"],"trace",traces[p],"faces",pairs.get(p),"edits",cuts.get(p))
assert t==len(traces)==3299 and len(attempts)==8
assert sum(any(code=="0" for code,_ in v) for v in cuts.values())==6
edge=(5622,5623)
assert traces[edge]==[8190] and pairs[edge]=={8190:"24",18368:"17"}
assert cuts[edge]==[("0","219498")]
curve={}
for p in csv.DictReader(open("goal_seam1/original-points.csv")):
    if int(p["id"]) in edge:
        assert int(p["assoc"])==1
        curve[int(p["id"])]=int(p["entity"])
assert curve=={5622:113,5623:112}
sides={}
for r in csv.DictReader(open("goal_seam1/profile.csv")):
    k=int(r["edge"])
    if k in curve.values():
        values={int(r["a"]),int(r["b"])}
        assert values==sides.setdefault(k,values)
assert sides=={113:{17,25},112:{17,24}}
ref=int(pairs[edge][traces[edge][0]])
common=sides[113]&sides[112]
print("side",ref,"members",sides,"common",common)
assert ref not in common and common=={17}
