"""Discriminate a wrong face hint from a lack of single-face triangles in the six trim-limited disks."""
from itertools import combinations
from pathlib import Path
import subprocess
import sys
import numpy as np
from supports import atlas
import rim_support as test
from rim_support import setup, count, volume, key

name, path, model, units, domain = sys.argv[1:]
queries, regions, _ = setup(name,path)
points, traces = atlas(Path(path), volume.nodes, test.cells)
faces = list(map(int, Path(domain).read_text().split()))
assert faces == list(range(8) if name=="M6" else range(6,33))
with open(name+"-support.out") as f:
    checks = {int(i):int(valid) for i,valid,dot,worst in map(str.split,f)}
blocked = []
wanted = set()
for tag,fid,tol,g,loop,selected,old,fixed,base,asks in regions:
    if count(loop,{t:v if v<=1 and checks[asks[t]] else float("inf") for t,v in base.items()}):
        continue
    blocked.append((tag,fid,tol,loop,base,asks))
    wanted.update(asks[t] for t,r in base.items() if r<=1)
assert len(blocked)==3
prefix = name+"-allfaces"
pairs = [(i,fid) for i in sorted(wanted) for fid in faces]
lines = [" ".join(map(str,[j,fid,*queries[i][1:]]))+"\n" for j,(i,fid) in enumerate(pairs)]
source, target = Path(prefix+".in"), Path(prefix+".out")
if source.exists():
    assert source.read_text().splitlines(keepends=True)==lines
else:
    source.write_text("".join(lines))
completed = []
if target.exists():
    completed = [s for s in target.read_text().splitlines(keepends=True) if s.endswith("\n")]
    assert all(len(s.split())==4 and int(s.split()[0])==k for k,s in enumerate(completed))
    print(name,"complete rows recovered",len(completed),"total",len(lines))
while len(completed)<len(lines):
    start = max(0,len(completed)-len(faces))
    stop = min(len(completed)+4096,len(lines))
    part = Path(prefix+".chunk")
    part.write_text("".join(lines[start:stop]))
    subprocess.run(["./rim_support",model,units,str(part),prefix+".tmp"],check=True,timeout=240)
    rows = Path(prefix+".tmp").read_text().splitlines(keepends=True)
    assert len(rows)==stop-start and rows[:len(completed)-start]==completed[start:]
    completed[start:] = rows
    assert len(completed)==stop and all(len(s.split())==4 and int(s.split()[0])==k for k,s in enumerate(completed))
    target.write_text("".join(completed))
with open(prefix+".out") as f:
    table = {pairs[int(j)]:(int(ok),float(dot),float(d)) for j,ok,dot,d in map(str.split,f)}
assert len(table)==len(pairs)
for tag,fid,tol,loop,base,asks in blocked:
    ids = np.searchsorted(points["id"],sorted(loop))
    assert np.array_equal(points["id"][ids],sorted(loop))
    surf = sorted({int(p["feature"]) for p in points[ids] if p["version"]==100 and p["dim"]==2})
    protected = {e for e in combinations(sorted(loop),2) if e in traces}
    possible = {}
    for t,r in base.items():
        possible[t]=set()
        if r>1:
            continue
        for support in faces:
            ok,dot,d=table[asks[t],support]
            if ok and abs(dot)>.05 and d<=tol:
                possible[t].add(support)
    def paths(face):
        return count(loop,{t:v if (face in possible[t] if face is not None else possible[t])
                           else float("inf") for t,v in base.items()})
    single = {f:paths(f) for f in faces if paths(f)}
    # Optimistic union. Ignore sign, adjacency, physical features and volume here only.
    missing = [key(e) for e in zip(loop,loop[1:]+loop[:1])
               if not any(set(e)<=set(t) and s for t,s in possible.items())]
    print(name,tag,"face",fid,"dim2",surf,"traced",len(protected),"single",single,
          "any",paths(None),"used",sorted(set.union(*possible.values())),"uncovered_rim",missing)
    for edge in missing:
        incident = [asks[t] for t,r in base.items() if r<=1 and set(edge)<=set(t)]
        valid = [(dot,d) for j in incident for f in faces for ok,dot,d in [table[j,f]] if ok]
        near = [(dot,d) for dot,d in valid if d<=tol]
        print("edge",edge,"traced",edge in protected,"admitted_by_samples",len(incident),
              "in_trim",len(valid),"same_support_near",len(near),
              "best_in_trim",min((d for _,d in valid),default=None))
        assert all(abs(dot)<=.05 for dot,_ in near)
    assert paths(None)>=max(single.values(),default=0)
