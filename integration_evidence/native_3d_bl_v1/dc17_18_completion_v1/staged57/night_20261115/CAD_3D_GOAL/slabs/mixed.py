"""Join the worst edge of each first-row obstruction to the actual persistent seam roles."""
from collections import Counter, defaultdict
from pathlib import Path
import csv
import hashlib
import math
import struct
import sys

assert __debug__
case = Path(sys.argv[1])
root = case.parent
base = root/'checkpoints/goal_traceends2'
signatures = dict(line.split()[::-1] for line in (root/'goal_traceends2/results.sha256').read_text().splitlines())
for path in ('initial.native_ref','input.bin','before_focus.bin','after_focus.bin','prebl.bin','prebl.csv'):
    with (base/path).open('rb') as f:
        assert hashlib.file_digest(f,'sha256').hexdigest() == signatures[path]
with (base/'initial.native_ref').open() as f:
    assert f.readline().strip() == 'SU2_NATIVE_REFERENCE_3D 9'
    nm,nf = map(int,f.readline().split()[:2])
    names = [f.readline().strip().strip('"') for _ in range(nm)]
    markers = {}
    original = defaultdict(list)
    for _ in range(nf):
        row=f.readline().split()
        k,m,a,b,c=(int(row[i]) for i in (0,1,2,6,10))
        markers[k]=m
        for x,y in ((a,b),(b,c),(c,a)):
            original[min(x,y),max(x,y)].append(m)
    assert len(markers)==nf
    assert all(len(v)==2 for v in original.values())
with (base/'prebl.bin').open('rb') as f:
    _,version,_,nw,nv,nc,_ = struct.unpack('<QIIQQQQ',f.read(48))
    f.seek(80*(nv+nc),1)
    magic,schema,_,_,n,s,_,length,_ = struct.unpack('<8Qd',f.read(72))
    assert version==2 and magic==0x4e41544956454138 and schema==9 and nw==168649
    points = {}
    xyz = {}
    for p in struct.iter_unpack('<Q3d3Q2d',f.read(72*n)):
        points[p[0]]=p[4:7]
        xyz[p[0]]=p[1:4]
    assert len(points)==n
    triangles = list(struct.iter_unpack('<4Q',f.read(32*s)))
    tag,generation,identity,_,nr,nfeatures,ncorners,_,_,_,_ = struct.unpack('<3Qd7Q',f.read(88))
    assert tag==1 and generation==2 and identity and nr==nm
    roles = {a:b//4 for a,b in struct.iter_unpack('<2Q',f.read(nr*16))}
    assert sorted(roles)==list(range(nm))
    f.seek(24*nfeatures,1)
    corners = {v for v, in struct.iter_unpack('<Q',f.read(8*ncorners))}
    assert len(corners)==ncorners
edges = sorted(original)
mixed = {e for e,(i,j) in original.items() if roles[i]!=roles[j]}
mixed_vertices = {v for e in mixed for v in e}
assert mixed_vertices <= corners
manifest = dict(line.split()[::-1] for line in (case/'hlp/band.sha256').read_text().splitlines())
with (case/'hlp/obstruction.csv').open('rb') as stream:
    assert hashlib.file_digest(stream,'sha256').hexdigest()==manifest['obstruction.csv']
with (case/'hlp/obstruction.csv').open() as stream:
    cases = list(csv.DictReader(stream))
pairs = {(int(r['a']),int(r['b'])) for r in cases}
used = {v for e in pairs for v in e}
sides = defaultdict(list)
incident = defaultdict(set)
for a,b,c,k in triangles:
    m=markers[k]
    for v in (a,b,c):
        if v in used:
            incident[v].add(m)
    for x,y in ((a,b),(b,c),(c,a)):
        if x>y:
            x,y=y,x
        if (x,y) in pairs:
            sides[x,y].append(m)
assert set(sides)==pairs and all(len(v)==2 for v in sides.values())
def frozen(v):
    feature,version,dim = points[v]
    assert version in (7,100,101) and dim<=2, (v,version,dim)
    if dim==2 or version==101:
        return False
    if version==7:
        return edges[feature] in mixed if dim else feature in mixed_vertices
    return len({roles[k] for k in incident[v]})>1
print('role classes',sorted((names[k],c) for k,c in roles.items()))
with (base/'prebl.csv').open() as f:
    next(f)
    area={}
    for row in csv.reader(f):
        ids=list(map(int,row[1:4]))
        if not used.intersection(ids):
            continue
        p=[list(map(float,row[j:j+3])) for j in (4,7,10)]
        x,y=[[b-a for a,b in zip(p[0],v)] for v in p[1:]]
        normal=[x[i-2]*y[i-1]-x[i-1]*y[i-2] for i in range(3)]
        centroid=tuple(round(sum(u)/3,7) for u in zip(*p))
        assert centroid not in area
        area[centroid]=(ids,names[int(row[13])+2],math.hypot(*normal)/2)
totals=Counter()
affected=Counter()
classes=Counter()
short=set()
obstacles=set()
for r in cases:
    a,b=int(r['a']),int(r['b'])
    ids,name,A=area[tuple(round(float(r[q]),7) for q in 'xyz')]
    assert a in ids and b in ids
    pair=tuple(sorted(names[k] for k in sides[a,b]))
    fixed=frozen(a)+frozen(b)
    trace=int(r['trace'])
    if len(set(pair))==2:
        assert trace
    small=float(r['ratio_required'])>1+2e-6
    totals[name]+=1
    affected[name]+=A
    classes[pair,trace,fixed,small]+=1
    if small:
        short.add((a,b))
        if fixed==2:
            obstacles.add((a,b))
    if r['panel']=='165247':
        print('worst',name,a,b,pair,points[a],points[b],fixed,'A',A)
print('totals',len(cases),totals)
print('area in^2',affected)
print('short distinct',len(short),'frozen at both ends',len(obstacles))
for path in ('input.bin','before_focus.bin','after_focus.bin','prebl.bin'):
    with (base/path).open('rb') as f:
        _,version,_,nw,nv,nc,_ = struct.unpack('<QIIQQQQ',f.read(48))
        f.seek(80*(nv+nc),1)
        magic,schema,_,_,n,s,_,length,_ = struct.unpack('<8Qd',f.read(72))
        assert version==2 and magic==0x4e41544956454138 and schema==9
        x={p[0]:p[1:4] for p in struct.iter_unpack('<Q3d3Q2d',f.read(72*n))}
        spans=defaultdict(set)
        for a,b,c,k in struct.iter_unpack('<4Q',f.read(32*s)):
            m=markers[k]
            if names[m] in ('Fuselage','WingUpper'):
                for u,v in ((a,b),(b,c),(c,a)):
                    spans[min(u,v),max(u,v)].add(m)
        seam={e for e,mm in spans.items() if len(mm)==2}
        present={e for e in seam & obstacles if all(x[v]==xyz[v] for v in e)}
        lengths=sorted(math.dist(x[a],x[b]) for a,b in seam)
        print(path,'junction',len(seam),'min/p10/p50 in',*(lengths[len(seam)*i//10] for i in (0,1,5)),
              'fixed short, same IDs and xyz',len(present),'of',len(obstacles),
              'endpoints present',Counter(sum(x.get(v)==xyz[v] for v in e) for e in obstacles))
        if path=='prebl.bin':
            assert present==obstacles
for k,count in sorted(classes.items()):
    print(*k,count)
