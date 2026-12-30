"""Audit the candidate on the old placement tree, separately from the retained mesh."""
import csv
from collections import Counter,defaultdict
import re
from pathlib import Path

assert __debug__
wall = {}
associations = {}
for line in Path('run.log').read_text().splitlines():
    if line.startswith(('WALL rank=', 'ASSOCIATION rank=')):
        row = dict(re.findall(r'(\w+)=(\w+)',line))
        rank=int(row.pop('rank'))
        table=wall if line.startswith('WALL') else associations
        assert rank not in table
        table[rank]=row
assert sorted(wall)==sorted(associations)==list(range(6))
assert len(set(tuple(r.items()) for r in associations.values()))==1
assert associations[0]==dict(facets="c92de09711c7ae92",points="7cbf7d419bb9069c")
summary={k:sum(int(r[k]) for r in wall.values()) for k in wall[0]}
assert summary['count']==168649 and summary['after']<=summary['before']
print('association',associations[0],'wall on retained mesh',summary)

short=set()
with open('obstruction.csv') as f:
    for r in csv.DictReader(f):
        if float(r['ratio_required'])>1.000002:
            short.add((int(r['a']),int(r['b'])))
assert len(short)==266
pairs=defaultdict(list)
for rank in range(6):
    with open(f'chain-{rank}.csv') as f:
        for record in csv.DictReader(f):
            r={k:float(x) for k,x in record.items()}
            key=tuple(int(r[k]) for k in ('i','j','a','b'))
            assert abs(.7*r['hausd']-r['limit'])<1.e-13
            assert r['new']<=r['sample'] and r['direct_new']<=r['direct']
            pairs[key].append(r)
assert len({k[:2] for k in pairs})==2560
counts=Counter()
roots=Counter()
charts=Counter()
short_roots=Counter()
targets=[]
changed=set()
parent={}
for k,(a,b) in sorted(pairs.items()):
    assert a['side']==0 and b['side']==1
    assert all(a[t]==b[t] for t in ('mid','depth','len','move','inserted'))
    cut=bool(a['inserted'])
    if k[2:] in short:
        assert not cut
        targets.append(k)
        short_roots[k[:2]]+=1
    if cut and not a['mid']:
        counts['not recovered']+=1
        continue
    if cut:
        for i in k[2:]:
            child=k[:2]+tuple(sorted([i,int(a['mid'])]))
            assert child in pairs and child not in parent
            parent[child]=k
    bucket='split' if cut else 'leaf'
    counts[bucket]+=1
    if a['move']>min(a['limit'],b['limit']):counts[bucket,'crossing or chord']+=1
    for x,y in [('sample','new'),('direct','direct_new')]:
        if min(a[x],b[x])<0:
            counts[bucket,x,'missing third']+=1
            continue
        if max(r[x]/r['limit'] for r in (a,b))<=1:continue
        counts[bucket,x,'before']+=1
        if max(r[y]/r['limit'] for r in (a,b))>1:
            counts[bucket,x,'after']+=1
            continue
        if x=='sample':
            for r in (a,b):
                if r[x]<=r['limit']: continue
                assert r['neighbor']>=0
                charts[bucket,int(r['face']),int(r['neighbor']),int(r['curve'])]+=1
        if a['move']>=0 and a['move']<=min(a['limit'],b['limit']):
            counts[bucket,x,'covered chord']+=1
            if cut:
                changed.add(k)
                roots[x,k[:2]]+=1
print(counts)
print('charts',charts.most_common(14),'top roots',roots.most_common(10))
print('short on these traces',len(targets),short_roots)
affected=Counter()
for child in targets:
    depth=0
    while child in parent:
        child=parent[child]
        depth+=child in changed
    affected[depth]+=1
print('short by number of covered ancestors',affected)
with open('contrast.csv','w') as stream:
    writer=csv.DictWriter(stream,fieldnames=pairs[next(iter(pairs))][0].keys(),lineterminator='\n')
    writer.writeheader()
    for k in sorted(pairs):
        if k in changed or k[:2] in short_roots:
            writer.writerows(pairs[k])
