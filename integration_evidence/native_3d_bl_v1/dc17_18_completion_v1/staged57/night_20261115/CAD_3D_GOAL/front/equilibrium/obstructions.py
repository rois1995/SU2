"""Screen one interior vertex removal per blocked star, without installing a mesh."""
from collections import Counter, defaultdict
import csv
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
assert __debug__
dtype=np.dtype([('cid','<u8'),('ids','<u8',4),('before','<f8',(4,3)),('after','<f8',(4,3)),
                *[(n,'<f8') for n in ('floor','ratio0','ratio1','clearance')],
                ('k','<u4'),('retry','<u4'),
                *[(n,'u1') for n in ('active','wall','fixed','slip','failed','used','positive','rank')]])
assert dtype.itemsize==280

def exact(points):
    # All coordinates at one instant use a common power of two as denominator.
    data={i:[float(x).as_integer_ratio() for x in p] for i,p in points.items()}
    mult=max(y for p in data.values() for _,y in p)
    return {i:tuple(x*(mult//y) for x,y in p) for i,p in data.items()}

def passes(p,ids,clearance=0.):
    def minus(a,b):
        return a[0]-b[0],a[1]-b[1],a[2]-b[2]
    def cross(a,b):
        return a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]
    def dot(a,b):
        return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]
    a,b,c,d=(p[i] for i in ids)
    u,v,w=minus(b,a),minus(c,a),minus(d,a)
    n=cross(v,w)
    det=dot(u,n)
    if det<=0 or not clearance:return det>0
    t,r,s=minus(c,b),minus(d,b),minus(d,c)
    ll=max(dot(e,e) for e in (u,v,w,t,r,s))
    aa=max(dot(f,f) for f in (n,cross(u,v),cross(u,w),cross(t,r)))
    x,y=float(clearance).as_integer_ratio()
    return (det*y)**2>=ll*aa*x*x

def removals(v,star,before,after,limit):
    # The opposite triangles form the boundary kept by coning to a neighbour.
    links=Counter()
    for tet in star:
        links.update(combinations(sorted(set(tet)-{v}),2))
    if not links or set(links.values())!={2}:return None
    viable=[]
    for b in sorted(set().union(*star)-{v}):
        new=[tuple(b if i==v else i for i in t) for t in star if b not in t]
        if new and all(passes(before,t) and passes(after,t,limit) for t in new):
            viable.append((b,len(new)))
    return viable

def examine(rows,local,glob):
    assert len(set(rows['cid']))==len(rows) and len(set(rows['clearance']))==1
    blocked=rows[rows['failed']!=0]
    before,after={},{}
    fixed=set()
    incident=defaultdict(list)
    seeds=set(blocked['ids'].ravel())
    for j,x in enumerate(rows):
        for i,v in enumerate(x['ids']):
            for p,name in ((before,'before'),(after,'after')):
                a=tuple(x[name][i])
                assert p.setdefault(v,a)==a,(v,name,p[v],a)
            if (int(x['wall'])|int(x['fixed'])|int(x['slip'])) & (1<<i):fixed.add(v)
            if v in seeds:incident[v].append(j)
    old,new=exact(before),exact(after)
    for x in rows:
        assert passes(old,x['ids'])
        assert passes(new,x['ids'])==x['positive']
    viable={}
    for v in seeds-fixed:
        part=rows[incident[v]]
        if part['used'].any():continue
        targets=removals(v,part['ids'].tolist(),old,new,rows[0]['clearance'])
        if targets:
            viable[v]=(len(set(part['rank'])),targets)
    def join(items):return ' '.join(map(str,items))
    direct=set()
    for x in blocked:
        assert not x['used'] and (not x['positive'] or x['ratio1']<x['floor'])
        votes=[v for i,v in enumerate(x['ids']) if int(x['active']) & (1<<i)]
        assert set(votes)<=local[int(x['rank'])]
        direct.update(votes)
        choices=[v for v in x['ids'] if v in viable]
        opts=['%d>%d/%d/%d'%(v,b,viable[v][0],n) for v in choices for b,n in viable[v][1]]
        yield [x['k'],x['retry'],x['rank'],x['cid'],join(x['ids']),join(votes),
               x['positive'],x['floor'],x['ratio0'],x['ratio1'],len(set(x['ids'])-fixed),
               len(choices),sum(viable[v][0]==1 for v in choices),join(opts)]
    assert direct<=glob

def main():
    local=defaultdict(lambda:defaultdict(set))
    glob=defaultdict(lambda:defaultdict(set))
    groups=defaultdict(list)
    for rank in range(6):
        with open(f'stops-1-{rank}.csv') as f:
            for x in csv.DictReader(f):
                key=int(x['layer']),int(x['retry'])
                assert x['reason'] in ('L','G')
                (local if x['reason']=='L' else glob)[key][rank].add(int(x['id']))
        path=Path(f'obstacles-1-{rank}.bin')
        assert path.stat().st_size%dtype.itemsize==0
        data=np.fromfile(path,dtype)
        assert np.all(data['rank']==rank)
        for key in sorted(set(zip(data['k'],data['retry']))):
            groups[key].append(data[(data['k']==key[0])&(data['retry']==key[1])])
    assert (local.keys()|glob.keys())<=groups.keys()
    with open('obstructions.csv','w') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow('k retry rank cell points direct positive floor initial proposed interior viable local alternatives'.split())
        for key in sorted(groups):
            union=set().union(*local[key].values())
            assert all(union==glob[key][r] for r in range(6))
            results=list(examine(np.concatenate(groups[key]),local[key],union))
            assert results
            out.writerows(results)
            print(*key,'blocked',len(results),'negative_or_zero',sum(not r[6] for r in results),
                  'local',sum(r[12]>0 for r in results),'any',sum(r[11]>0 for r in results),
                  'direct',len(set(' '.join(r[5] for r in results).split())),'global',len(union))

def test():
    p=exact({0:[0,0,0],1:[1,0,0],2:[0,1,0],3:[0,0,1],4:[.25,.25,.25]})
    start=[0,1,2,3]
    assert passes(p,start,.4) and not passes(p,start,.5)
    star=[start[:i]+[4]+start[i+1:] for i in range(4)]
    assert all(passes(p,t) for t in star)
    bad=dict(p)
    bad[4]=p[0]
    assert not all(passes(bad,t) for t in star)
    assert removals(4,star,p,bad,.4)==[(i,1) for i in range(4)]
    assert removals(4,star,p,bad,.5)==[]
    assert removals(4,star[:-1],p,bad,.4) is None
    sample=np.zeros(4,dtype)
    for j,t in enumerate(star):
        row=sample[j]
        row['ids'],row['cid'],row['rank'],row['clearance']=t,j,j%2,.4
        row['wall']=15 ^ (1<<j)
        for key,data in [('before',p),('after',bad)]:
            row[key]=[data[v] for v in t]
        row['positive']=passes(bad,t)
        if not row['positive']:
            row['failed']=row['active']=1
    found=list(examine(sample,{0:{0},1:{0}},{0}))
    assert len(found)==3 and all(row[10:13]==[1,1,0] for row in found)
    bad[1],bad[2]=bad[2],bad[1]
    assert removals(4,star,p,bad,.4)==[]
    print('Exact sign, clearance, interior removal, open star and inversion checked.')

if __name__=='__main__':
    if sys.argv[1:]==['--check']:test()
    else:main()
