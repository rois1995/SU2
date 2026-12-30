"""Screen one common decision on all cells incident on the unresolved volume sites."""
from collections import defaultdict, Counter
from itertools import product
from pathlib import Path
import sys
import csv
import numpy as np
from obstructions import dtype, exact, passes

assert __debug__

def least_move(constraints,wall):
    best=None
    seen=set()
    def cost(held):
        return len(wall & held),len(held),sorted(held)
    def visit(held):
        nonlocal best
        if held in seen or len(seen)>=200:return
        seen.add(held)
        if best is not None and cost(held)>=cost(best):return
        branch=None
        for scope,allowed in constraints:
            local=scope & held
            if local in allowed:continue
            children=[]
            for choice in sorted(allowed,key=cost):
                if local<=choice and all(not (x<=choice) for x in children):
                    children.append(choice)
            if not children:return
            if branch is None or len(children)<len(branch):branch=children
        if branch is None:
            best=held
        else:
            for c in branch:visit(held|c)
    visit(frozenset())
    if best is not None:assert all((best&s) in ok for s,ok in constraints)
    return best,len(seen)

def fixture():
    rng=np.random.default_rng(14)
    ids=range(7)
    def subsets(a):
        return [frozenset(j for j,v in zip(a,bits) if v) for bits in product([0,1],repeat=len(a))]
    options=subsets(ids)
    for count in range(1,29):
        wall=options[int(rng.integers(len(options)))]
        rules=[]
        for _ in range(count):
            cells=frozenset(rng.choice(7,4,replace=False))
            rules.append((cells,{x for x in subsets(cells) if rng.random()<.6}))
        feasible=[a for a in options if all((a&s) in ok for s,ok in rules)]
        actual,n=least_move(rules,wall)
        assert n<=128 and actual==min(feasible,default=None,key=lambda a:(len(a&wall),len(a),sorted(a)))

def trial(r):
    bad=r[r['failed']!=0]
    seeds=set(bad['ids'].ravel())
    assert len(set(r['cid']))==len(r) and len(bad)
    block=set(r[r['used']!=0]['ids'].ravel())
    wall=set()
    position={}
    for x in r:
        for j,v in enumerate(x['ids']):
            for f in ('before','after'):
                p=tuple(x[f][j])
                assert position.setdefault((v,f),p)==p
            if int(x['wall'])>>j&1:
                if int(x['active'])>>j&1:wall.add(v)
                else:block.add(v)
            elif int(x['fixed'])>>j&1:block.add(v)
            if position[v,'before']==position[v,'after']:block.add(v)
    pts=exact(position)
    live=seeds-block
    adj=defaultdict(set)
    pieces=[]
    for x in r:
        if x['used']:continue
        ids=x['ids']
        movable=frozenset(live.intersection(ids))
        options=set()
        for bits in product([False,True],repeat=len(movable)):
            hold=frozenset(v for v,b in zip(movable,bits) if b)
            trial=[(v,'before' if v in hold else 'after') for v in ids]
            if passes(pts,trial,x['floor']):options.add(hold)
        if not x['failed'] and frozenset() not in options:
            # Previously accepted unmoved cells are checked by the original gate on a change only.
            assert not movable and np.array_equal(x['before'],x['after'])
            continue
        if len(options)==2**len(movable):
            assert not x['failed']
            continue
        item=len(pieces)
        for v in movable:adj[v].add(item)
        pieces.append((movable,options,x))
    seen=set()
    for i,(_,_,x) in enumerate(pieces):
        if not x['failed'] or i in seen:continue
        group=set()
        todo={i}
        while todo:
            j=todo.pop()
            group.add(j)
            for v in pieces[j][0]:todo.update(adj[v]-group)
        seen.update(group)
        rules=[pieces[j][:2] for j in sorted(group)]
        chosen,n=least_move(rules,wall)
        old=[pieces[j][2] for j in sorted(group) if pieces[j][2]['failed']]
        direct=set().union(*(set(x['ids'])&wall for x in old))
        indirect=sum(x['active']==0 for x in old)
        vertices=set().union(*(pair[0] for pair in rules))
        status='unresolved' if chosen is None else 'termination' if chosen&wall else 'volume'
        yield [len(old),indirect,len(direct),len(group),len(vertices),len(vertices&wall),status,n,
               '' if chosen is None else len(chosen&wall),'' if chosen is None else len(chosen-wall),
               ' '.join(map(str,sorted(chosen or [])))]

def run(path,writer):
    data=np.concatenate([np.fromfile(path/f'obstacles-1-{i}.bin',dtype) for i in range(6)])
    counters=Counter()
    for k,j in sorted(set(zip(data['k'],data['retry']))):
        r=data[(data['k']==k)&(data['retry']==j)]
        for row in trial(r):
            writer.writerow([str(path),k,j,*row])
            counters[row[6]]+=row[0]
            counters['limit']+=(row[7]==200)
            if row[6]!='unresolved':
                counters['old direct']+=row[2]
                counters['new']+=row[8]
                counters['indirect']+=row[1]
    assert sum(counters[s] for s in ('volume','termination','unresolved'))==data['failed'].sum()
    print(path,dict(counters))

if __name__=='__main__':
    fixture()
    with Path(sys.argv[1]).open('w',newline='') as f:
        writer=csv.writer(f,lineterminator='\n')
        writer.writerow('path layer retry bad indirect direct rules movable on_wall status work stop hold ids'.split())
        for d in sorted(Path('.').glob('goal*/goal*')):run(d,writer)
