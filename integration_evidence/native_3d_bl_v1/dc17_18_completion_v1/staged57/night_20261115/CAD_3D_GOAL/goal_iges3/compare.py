"""Reconcile local to collective stop IDs and compare growth across signed events."""
import csv
from itertools import zip_longest
from pathlib import Path
import sys
assert __debug__
local={'local','coordinates','constraints','slip','elastic','corrected','local_stop','motion'}

def read(path,tag):
    with (path/tag).open() as stream:
        return list(csv.reader(stream))

def reconcile(rows,votes):
    reference=None
    combined=set()
    for rank,(data,calls) in enumerate(zip(rows,votes)):
        assert data[0]==['layer','retry','field','n','checksum']
        assert calls[0]==['layer','retry','reason','id']
        keys=[tuple(v[:3]) for v in data[1:]]
        assert len(keys)==len(set(keys))
        assert keys[0]==('0','0','wall')
        assert any(k[2]=='motion' for k in keys)
        common=[r for r in data if r[2] not in local]
        published=set()
        assert len(calls[1:])==len(set(map(tuple,calls[1:])))
        for layer,retry,why,point in calls[1:]:
            assert why in ('L','G')
            (combined if why=='L' else published).add((int(layer),int(retry),int(point)))
        if not rank:reference=common,published
        assert common==reference[0],('replicated state',rank,next((r for r in zip_longest(common,reference[0]) if r[0]!=r[1]),None))
        assert published==reference[1]
    assert combined==reference[1],sorted(combined^reference[1])[:2]
    return len(combined)

def event(directory,index):
    stem=Path(directory)
    with_names=lambda field:[read(stem,f'{field}-{index}-{rank}.csv') for rank in range(6)]
    rows,votes=map(with_names,['growth','stops'])
    n=reconcile(rows,votes)
    print(directory,index,len(rows[0])-1,'records per rank',n,'distinct stop votes after union')
    return rows,votes

def first_diff(before,after):
    for group,left,right in zip(['growth','stops'],before,after):
        mismatch=[]
        for rank,(a,b) in enumerate(zip(left,right)):
            for position,(r,s) in enumerate(zip_longest(a,b)):
                if r!=s:
                    mismatch.append((position,rank,r,s))
                    break
        if mismatch:return group,min(mismatch)
    return None

def test():
    header=['layer','retry','field','n','checksum']
    rows=[[header,['0','0','wall','2','22'],['1','0','motion','2',str(i)]] for i in range(2)]
    vote=['1','0','G','17']
    calls=[[['layer','retry','reason','id'],vote] for i in range(2)]
    calls[1].append(['1','0','L','17'])
    pair=rows,calls
    assert reconcile(*pair)==1 and first_diff(pair,pair) is None
    changed=([rows[1],rows[0]],calls)
    assert first_diff(pair,changed)[1][:2]==(2,0)
    try:reconcile(rows,calls[:1]+calls[:1])
    except AssertionError:pass
    else:raise AssertionError('unbacked collective stop')
    rows[0][1][-1]='11'
    try:reconcile(*pair)
    except AssertionError:pass
    else:raise AssertionError('different walls')
if __name__=='__main__':
    test()
    assert len(sys.argv) in (1,3,5)
    if len(sys.argv)>1:
        left=event(*sys.argv[1:3])
        if len(sys.argv)==5:
            problem=first_diff(left,event(*sys.argv[3:5]))
            print('first difference',problem)
            assert problem is None
