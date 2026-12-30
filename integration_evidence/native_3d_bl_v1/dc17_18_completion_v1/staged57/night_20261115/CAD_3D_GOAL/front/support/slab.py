"""Reconstruct the physical clearance before and after the tangential correction at a partial panel."""
import csv
import hashlib
import math
import struct
from pathlib import Path
assert __debug__
def verify(manifest,name):
    f=Path(name)
    h=hashlib.sha256()
    with f.open('rb') as src:
        for buf in iter(lambda:src.read(1024*1024),b''):h.update(buf)
    assert h.hexdigest()+'  '+name in Path(manifest).read_text().splitlines(),f
    return f
def rows(name):
    with verify('verified.sha256',name).open() as f:
        yield from csv.DictReader(f)
verify('verified.sha256','raw.sha256')
samples=[r for r in rows('witness.csv') if r['zone']=='all' and r['criterion']=='J']
case,=samples
wanted=int(case['cell'])
count=[0,0,0]
record=None
for rank in range(6):
    path=verify('raw.sha256','failed-'+str(rank)+'.bin')
    with path.open('rb') as source:
        for block in iter(lambda:source.read(328*4096),b''):
            for r in struct.iter_unpack('<5Q12d3d144xI10B10x',block):
                cid=r[0]
                if r[18]<.00005:
                    count[0]+=1
                    count[1]+=bool(r[21])
                    count[2]+=bool(r[21] and r[26])
                if cid==wanted:
                    assert record is None
                    record=r
print('J below 0.00005 all, BL, partial BL',*count)
assert record and record[18]==float(case['J']) and record[21]==int(case['k'])
print('worst',wanted,record[17:20],record[20:])
k=record[21]
if not k or record[26]!=2:quit()
def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def cross(a,b):return tuple(a[i-2]*b[i-1]-a[i-1]*b[i-2] for i in range(3))
def length(a):return math.sqrt(dot(a,a))
def height(p):
    u,v,w=[sub(p[i],p[0]) for i in range(1,4)]
    areas=[length(cross(sub(p[i-1],p[i-2]),sub(p[i-1],p[i-3]))) for i in range(4)]
    return dot(u,cross(v,w))/max(areas)
def span(p):return max(length(sub(a,b)) for a in p for b in p)
p=list(zip(*[iter(record[5:17])]*3))
assert abs(height(p)-float(case['height']))<1e-12
with verify('verified.sha256','triangles.csv').open() as f:
    for i,line in enumerate(f):
        if i==record[20]:
            t=set(map(int,line.split(',')))
            break
columns=[r for i,r in enumerate(rows('columns.csv')) if i in t]
assert len(columns)==3
moving,=[r for r in columns if int(r['layers'])>=k]
print('columns',[(r['wall'],r['layers']) for r in columns],'moving',moving['wall'])
h=float(moving['h0'])
for step in range(1,k):h*=float(moving['growth'])
scale=h*min(2.85,float(moving['miter']))
dx=tuple(scale*float(moving[key]) for key in ('dx','dy','dz'))
assert record[30]==k
assert record[27:31].count(k)==1
base=record[27:31].index(k-1)
q=p[:3]+[tuple(a+b for a,b in zip(p[base],dx))]
print('step',h,'tangent slide in steps',length(sub(q[-1],p[-1]))/h,'axial error',dot(sub(q[-1],p[-1]),dx)/scale)
print('proposed and corrected minimum heights',height(q),height(p),'slab floor before motion',
      min(.5*height(q),.004*min(h,span(q))))
