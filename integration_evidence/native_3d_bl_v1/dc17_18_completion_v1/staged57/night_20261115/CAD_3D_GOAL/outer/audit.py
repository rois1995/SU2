"""Oriented pairing, fixed skin, ownership of offending edges and independent P1 shape."""
from pathlib import Path
from itertools import combinations
import hashlib
import numpy as np
import re
import sys
from stars import sidecar
from volume import report, measures

assert __debug__
path=Path(sys.argv[1])
case=sys.argv[2]
assert case in ('m6','hlp')
ids=np.loadtxt(path/'columns.csv',delimiter=',',skiprows=1,usecols=(1,),dtype='<u8')
panels=np.loadtxt(path/'triangles.csv',delimiter=',',dtype=int)
assert np.array_equal(np.unique(panels),np.arange(len(ids))) and len(np.unique(ids))==len(ids)
skin=np.sort(ids[panels],axis=1)
assert len(skin)==(20420 if case=='m6' else 168649)

if len(sys.argv)==4:
    assert sys.argv[3]=='prepare'
    skin.tofile(case+'-skin.bin')
    sys.exit(0)

assert len(sys.argv)==3
log=Path(case+'.log').read_text().splitlines()
def table(label):
    for line in log:
        if line.startswith(label+' case='+case+' '):
            yield dict(re.findall(r'(\w+)=(\S+)',line))

def count(stage):
    if stage=='initial':
        return [249541,575,506,656,6570,6769] if case=='m6' else [2897814,42562,39779,44256,124744,131120]
    entries=[r for r in table('ARM') if r['stage']==stage]
    assert sorted(int(r['rank']) for r in entries)==list(range(6))
    def total(k):return sum(int(r[k]) for r in entries)
    assert total('sent')==total('received') and total('grouped')==total('original')==count('initial')[0]
    assert all(int(r['cells'])<=int(r['limit'])==4*int(r['original'])+1000 for r in entries)
    print(case,stage,'sent, splits, moves',total('sent'),total('splits'),total('moves'))
    return [total(k) for k in ('cells','q','J','shape','long','bad')]

def pair_id(a,b):
    return (np.minimum(a,b)<<32) | np.maximum(a,b)

def faces(v,rows,nodes):
    keys=np.empty((4,len(v)),dtype='<u8')
    signs=np.empty_like(keys,dtype=bool)
    physical=np.empty_like(signs)
    # The boundary of a simplex changes parity on odd opposite indices.
    for k in range(4):
        t=np.delete(v,k,axis=1)
        a,b,c=t.T
        signs[k]=((a>b)^(a>c)^(b>c))^bool(k%2)
        physical[k]=(rows['mask']&(1<<k))!=0
        t.sort(axis=1)
        keys[k]=(a<<42)|(b<<21)|c
    ix=np.argsort(keys.ravel())
    seq=keys.flat[ix]
    paired=seq[1:]==seq[:-1]
    assert not np.any(paired[1:]&paired[:-1])
    s=signs.flat[ix]
    assert np.all((s[1:]!=s[:-1])|~paired)
    singles=np.ones(len(seq),dtype=bool)
    singles[1:]&=~paired
    singles[:-1]&=~paired
    assert physical.sum()==physical.flat[ix[singles]].sum()
    key=seq[singles]
    local=np.stack((key>>42,(key>>21)&2097151,key&2097151),axis=1)
    global_=nodes['id'][local]
    f=physical.flat[ix[singles]]
    assert np.array_equal(global_[~f],skin[np.lexsort(skin.T[::-1])])
    k,j=divmod(ix[singles][f],len(v))
    proof=hashlib.sha256(global_.tobytes()+s[singles].tobytes()+f.tobytes()+rows['facets'][j,k].tobytes())
    proof.update(nodes[np.unique(local)].tobytes())
    print('boundary skin physical',len(skin),int(f.sum()),proof.hexdigest())
    return proof.digest(),local,f

def pairs(t):
    return np.unique(np.concatenate([pair_id(t[:,a],t[:,b]) for a,b in combinations(range(3),2)]))

def review(stage,file):
    _,p,b=sidecar(file)
    assert p.size<2**21 and np.all(p['id'][1:]>p['id'][:-1]) and (b['sensor']==1).all()
    v=np.searchsorted(p['id'],b['v']).astype('<u8')
    assert np.array_equal(p['id'][v],b['v'])
    signature,tri,f=faces(v,b,p)
    barrier,wall=pairs(tri[~f]),pairs(tri[f])
    stats=np.empty((len(b),3))
    vol=np.longdouble(0)
    for i in range(0,len(v),50000):
        r=slice(i,i+50000)
        pts=p['xyz'][v[r]]
        stats[r]=measures(pts,p['metric'][v[r]])
        vol+=np.linalg.det(pts[:,1:]-pts[:,:1]).sum(dtype=np.longdouble)
    got=report(case+' '+stage,stats,b['id'])
    assert np.array_equal(got,count(stage)),(got,count(stage))
    long=stats[:,2]>1.8
    shape=(stats[:,0]<.2)|(stats[:,1]<.05)
    owners=np.zeros(len(p),dtype=np.uint8)
    np.bitwise_or.at(owners,v.ravel(),np.repeat(1<<b['owner'],4).astype(np.uint8))
    shared=(owners&(owners-1))!=0
    print('bad shape on skin, bordering ranks',np.isin(v[shape],np.unique(tri[~f])).any(axis=1).sum(),
          shared[v[shape]].any(axis=1).sum())
    cell=v[long]
    tags=np.zeros(len(cell),dtype=int)
    edges=[]
    incidence=[]
    for a,c in combinations(range(4),2):
        t=cell[:,[a,c]]
        d=p['xyz'][t[:,0]]-p['xyz'][t[:,1]]
        m=p['metric'][t][:,:,[0,1,2,1,3,4,2,4,5]].reshape(-1,2,3,3)
        lengths=np.sqrt(np.einsum('ni,nkij,nj->nk',d,m,d))
        hi=lengths.max(axis=1)
        r=lengths.min(axis=1)/hi
        idx=np.flatnonzero(hi*(2./3.)*(1+r+r*r)/(1+r)>1.8)
        codes=pair_id(*t[idx].T)
        edges.append(codes)
        incidence.append(b['owner'][long][idx])
        tags[idx]|=1+2*np.isin(codes,barrier)+4*np.isin(codes,wall)
    assert (tags>0).all()
    edges,inv=np.unique(np.concatenate(edges),return_inverse=True)
    mask=np.zeros(len(edges),dtype=np.uint8)
    np.bitwise_or.at(mask,inv.ravel(),(1<<np.concatenate(incidence)).astype('u1'))
    exposed=np.isin(edges,barrier)|np.isin(edges,wall)
    print('L edges, front, physical, internal shared, internal local',len(edges),np.isin(edges,barrier).sum(),
          np.isin(edges,wall).sum(),((~exposed)&((mask&(mask-1))!=0)).sum(),((~exposed)&((mask&(mask-1))==0)).sum())
    print('L cells with long interior only, front, physical, both',np.bincount(tags,minlength=8)[1::2])
    faces_with_long=np.logical_or.reduce([np.isin(pair_id(tri[:,a],tri[:,b]),edges) for a,b in combinations(range(3),2)])
    print('fixed faces over length, lower bound on cells',faces_with_long.sum(),(faces_with_long.sum()+3)//4)
    return signature,vol,edges.size
before,volume,n=review('initial',path/'after.bin')
for stage in ('local','focus'):
    sig,vol,number=review(stage,Path(case+'-'+stage+'.bin'))
    print(stage,'relative volume discrepancy',float(abs(vol-volume)/volume),'edges removed net',n-number)
    assert sig==before and abs(vol-volume)<=1.e-10*volume
for stage in sorted({r['stage'] for r in table('COST')}):
    costs=[r for r in table('COST') if r['stage']==stage]
    assert sorted(int(r['rank']) for r in costs)==list(range(6))
    peak=sum(int(r['kib']) for r in costs)
    assert all(int(r['sum'])==peak for r in costs)
    print(stage,peak,'KiB',max(float(r['elapsed']) for r in costs),'s cumulative')
