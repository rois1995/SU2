"""Contract an actual terminal edge in the union of both complete stars, offline."""
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations
from pathlib import Path
import csv
import sys
import numpy as np
assert __debug__
g=Path(sys.argv[1])
sys.path[:0]=[str(g),str(g/'goal_crm1')]
from stars import vol6
from volume import measures

cell=np.dtype([('id','<u8'),('v','<u8',4),('p','<f8',(4,3)),('metric','<f8',(4,6)),
               ('level','<u4'),('skin','u1'),('physical','u1'),('reserved','u1',2)])
assert cell.itemsize==336

def link(rows,target):
    out=set()
    for vertices in rows:
        rest=set(vertices)
        if not target<=rest:continue
        side=sorted(rest-target)
        for k in range(1,len(side)+1):out.update(combinations(side,k))
    return out

def compatible(rows,a,b):
    common=link(rows,{a,b})
    return bool(common) and link(rows,{a})&link(rows,{b})==common

def boundary(rows):
    faces=Counter()
    for t in rows:
        for i in range(4):
            a,b,c=t[(i+1)%4],t[(i+2)%4],t[(i+3)%4]
            parity=(i+int(a>b)+int(a>c)+int(b>c))%2
            faces[tuple(sorted((a,b,c)))]+=1-2*parity
    return {face:z for face,z in faces.items() if z}

def score(cells):
    x=measures(cells['p'],cells['metric'])
    q,j,l=x.T
    low=q<.2
    flat=j<.05
    high=l>1.8
    return np.array([low.sum(),flat.sum(),(low|flat).sum(),high.sum(),(low|flat|high).sum(),
                     -min(.2,q.min()),-min(.05,j.min()),max(1.8,l.max())])

def examine(old,a,b,p):
    dual=(old['level']>0)
    v=old['v']
    incident=(v==a)|(v==b)
    assert incident.any(axis=1).all()
    for j in range(4):
        if np.any((old['physical'] & (1<<j)) & np.where(incident.sum(axis=1)>incident[:,j],255,0)):
            return 'physical'
    for subset in [v,v[dual],v[~dual]]:
        if not compatible(subset,a,b):return 'link'
    edge=incident.sum(axis=1)==2
    new=old[~edge].copy()
    new['v'][new['v']==b]=a
    new['p'][new['v']==a]=p
    assert len(new)>0 and len(np.unique(np.sort(new['v'],axis=1),axis=0))==len(new)
    assert boundary(v)==boundary(new['v'])
    if any(a in face or b in face for face in boundary(v)):
        return 'open'
    # None of the changes is committed until the orientation and the complete cavity agree.
    y=new['p']
    if np.any(np.linalg.det(y[:,1:]-y[:,:1])<=0):return 'orientation'
    if any(vol6(*t)<=0 for t in y):return 'orientation'
    assert sum(vol6(*t) for t in old['p'])==sum(vol6(*t) for t in y)
    for is_layer in (True,False):
        before=score(old[dual==is_layer])
        after=score(new[(new['level']>0)==is_layer])
        if np.any(after>before):return 'layer' if is_layer else 'outer'
    return 'candidate'

def signed(folder,name,listname):
    path=folder/name
    assert (sha256(path.read_bytes()).hexdigest()+'  '+name) in (folder/listname).read_text().splitlines()
    return path

def read(folder):
    signed(folder,'raw.sha256','verified.sha256')
    with signed(folder,'pairs.csv','verified.sha256').open() as stream:
        pairs=list(csv.DictReader(stream))
    data=[]
    for rank in range(6):
        path=signed(folder,f'ends-{rank}.bin','raw.sha256')
        assert path.stat().st_size%cell.itemsize==0
        data.append(np.fromfile(path,dtype=cell))
    owners=np.repeat(np.arange(6),list(map(len,data)))
    r=np.concatenate(data)
    assert len(np.unique(r['id']))==len(r)
    where=defaultdict(list)
    for i,points in enumerate(r['v']):
        for v in points:where[int(v)].append(i)
    for pair in pairs:
        a,b=int(pair['a']),int(pair['b'])
        assert a in where and b in where
        ids=np.union1d(where[a],where[b])
        rows=r[ids]
        pair['owners']=int(len(np.unique(owners[ids])))
        pair['cells']=int(len(rows))
        pair['status']=examine(rows,a,b,np.array([float(pair[c]) for c in 'xyz']))
    print(folder.name,len(pairs),'pairs',len(r),'cells',Counter(p['status'] for p in pairs))
    if pairs:
        with (folder/'mergers.csv').open('w',newline='') as stream:
            out=csv.DictWriter(stream,fieldnames=pairs[0].keys(),lineterminator='\n')
            out.writeheader()
            out.writerows(pairs)

def test():
    # A short interior edge in a planar section with a pyramid on each side.
    x=np.array([[-1,-1,0],[1,-1,0],[1,1,0],[-1,1,0],[-.03,0,0],[.03,0,0],[0,0,1],[0,0,-1.]])
    face=np.array([[0,1,5],[5,4,0],[0,4,3],[4,5,3],[3,5,2],[5,1,2]])
    r=np.zeros(12,cell)
    r['v'][:6,:3]=face
    r['v'][6:,:3]=face[:,::-1]
    r['v'][:6,3]=6
    r['v'][6:,3]=7
    r['p']=x[r['v']]
    r['level'][6:]=2
    r['metric'][:,:,[0,3,5]]=.25
    assert all(vol6(*t)>0 for t in r['p'])
    assert examine(r,4,5,[0,0,0])=='candidate'
    assert examine(r,4,5,[2,0,0])=='orientation'
    r['physical'][1]=8
    assert examine(r,4,5,[0,0,0])=='physical'
    assert not compatible([[1,2,3,4],[1,3,4,5],[2,4,5,6]],1,2)
    print('two-sided contraction, signed movement, protected face and link checks passed')
if __name__=='__main__':
    test()
    for f in sys.argv[2:]:read(Path(f))
