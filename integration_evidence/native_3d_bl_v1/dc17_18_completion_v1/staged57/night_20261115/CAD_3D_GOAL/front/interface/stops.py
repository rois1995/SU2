"""Cross-reference just the angular sites touching the final unresolved constraints."""
from collections import Counter
import csv
from pathlib import Path
import struct
import sys
import zipfile
assert __debug__
archive,studied,saved=map(Path,sys.argv[1:])
def entries(folder,proof):
    return {f:h for h,f in (s.split('  ',1) for s in (folder/proof).read_text().splitlines())}
now=entries(studied,'failed.sha256')
prior=entries(saved,'verified.sha256')
for k in ['triangles.csv','panels.csv','stopping.csv']+[p+'-1-'+str(r)+'.csv' for p in ('growth','stops') for r in range(6)]:
    assert now[k]==prior[k]
with zipfile.ZipFile(archive) as fp:
    data=fp.read('sites.npy')
assert data.startswith(b'\x93NUMPY\x01\x00') and b"'<i4'" in data[:100]
offset=10+struct.unpack_from('<H',data,8)[0]
ids=[v[0] for v in struct.iter_unpack('<i',data[offset:])]
wall=set()
with (studied/'stars.bin').open('rb') as f:
    version,n,_,_,_=struct.unpack('<5Q',f.read(40))
    assert version==2 and 0<=min(ids)<=max(ids)<n
    for v in ids:
        f.seek(40+80*v)
        i,j,skin=struct.unpack('<3Q',f.read(24))
        if j<2**32:wall.add(j)
counts=Counter()
stops=set()
with (saved/'stopping.csv').open() as f:
    for v,r in enumerate(csv.DictReader(f)):
        if int(r['reason'])!=1:stops.add(v)
        if v in wall:counts[int(r['reason']),int(r['crease'])]+=1
near={v:set() for v in wall}
with (saved/'triangles.csv').open() as t,(saved/'panels.csv').open() as a:
    incidence=Counter()
    for line,patch in zip(t,a):
        face=set(map(int,line.split(',')))
        for v in wall&face:
            near[v].update(face)
            incidence[int(patch)]+=1
assert all(v in near[v] for v in wall)
print('sites',len(ids),'parents',len(wall),'(reason,crease)',sorted(counts.items()))
print('panel incidences',sorted(incidence.items()),'stops among parents',len(wall&stops),
      'including one ring',sum(bool(adj&stops) for adj in near.values()))
