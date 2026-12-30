"""Independent oriented boundary and metric checks for the final BL interface and outer mesh."""
from hashlib import sha256
from pathlib import Path
import csv
import sys
import numpy as np
from stars import sidecar
from volume import measures
from numpy import count_nonzero as count
assert __debug__

cell=np.dtype([('id','<u8'),('v','<u8',4),('p','<f8',(4,3)),('metric','<f8',(4,6)),
               ('level','<u4'),('skin','u1'),('physical','u1'),('reserved','u1',2)])
assert cell.itemsize==336

def encode(t):
    # Local indices are ordered like their global IDs.
    a,b,c=t.T
    sign=(a>b)^(a>c)^(b>c)
    a,b,c=np.sort(t,axis=1).T
    assert np.all((a<b)&(b<c)&(c<2**21))
    return (a<<42)|(b<<21)|c,sign

def boundary(v,physical,front,fringe=None):
    target,order=encode(front)
    ix=np.argsort(target)
    target=target[ix]
    assert np.all(target[1:]>target[:-1])
    keys=[]
    signs=[]
    flags=[]
    for j in range(4):
        selected=slice(None) if fringe is None else (fringe | (1<<j))==15
        k,s=encode(np.delete(v[selected],j,axis=1))
        keys.append(k)
        signs.append(s^bool(j%2))
        flags.append((physical[selected]&(1<<j))!=0)
    key=np.concatenate(keys)
    i=np.argsort(key)
    key=key[i]
    sign=np.concatenate(signs)[i]
    flag=np.concatenate(flags)[i]
    pair=key[1:]==key[:-1]
    assert not (pair[1:]&pair[:-1]).any()
    assert not ((flag[1:]|flag[:-1]|(sign[1:]==sign[:-1]))&pair).any()
    single=~flag
    single[1:]&=~pair
    single[:-1]&=~pair
    assert np.array_equal(key[single],target),'unlabelled free faces differ from current skin'
    # Face orientation on the lower side is that of an advancing panel.
    assert np.array_equal(sign[single],order[ix]^(fringe is None)),'winding'
    return int(flag.sum())

def score(p,m):
    q,j,l=measures(p,m).T
    shape=(q<.2)|(j<.05)
    return np.array([len(q),count(q<.2),count(j<.05),count(l>1.8),count(shape),count(shape|(l>1.8)),
                     count((q<.05)|(j<.0125)),count(l>4)],dtype=np.int64)

def local(ids,v):
    a=np.searchsorted(ids,v)
    assert np.array_equal(ids[a],v)
    return a.astype('<u8')

def check(folder,volume,initial):
    _,p,b=sidecar(volume)
    assert len(p)<2**21 and np.all(p['id'][1:]>p['id'][:-1]) and (b['sensor']==1).all()
    front=np.loadtxt(folder/'front.csv',delimiter=',',dtype='<u8',ndmin=2)
    assert front.shape[1]==3
    face=local(p['id'],front)
    skin=np.unique(face)
    outer=local(p['id'],b['v'])
    assert len(np.unique(b['id']))==len(b)
    fixed=boundary(outer,b['mask'],face)
    mark=np.zeros(len(p),dtype=bool)
    mark[skin]=True
    assert np.array_equal(np.unique(outer),np.arange(len(p)))
    digest=sha256(p[skin].tobytes()+front.tobytes())
    bound=[]
    for k in range(4):
        keep=np.flatnonzero(b['mask']&(1<<k))
        sides=np.sort(np.delete(b['v'][keep],k,axis=1),axis=1)
        # Facet bindings are checked below with a canonical order across all slots.
        bound.append(np.column_stack((sides,b['facets'][keep,k])))
    bound=np.concatenate(bound)
    assert len(bound)==fixed
    digest.update(bound[np.lexsort(bound.T[::-1])].tobytes())
    bound_nodes=local(p['id'],np.unique(bound[:,:3]))
    digest.update(p[bound_nodes].tobytes())
    totals=np.zeros((2,8),dtype=np.int64)
    vol=np.longdouble(0.)
    for a in range(0,len(outer),40000):
        ids=outer[a:a+40000]
        hit=mark[ids].any(axis=1)
        for group,keep in enumerate((hit,~hit)):
            x=p['xyz'][ids[keep]]
            totals[group]+=score(x,p['metric'][ids[keep]])
            vol+=np.linalg.det(x[:,1:]-x[:,:1]).sum(dtype=np.longdouble)
    if initial:
        with (folder/'population.csv').open() as src:
            expected={int(r['k']):[int(r[f]) for f in ('cells','q','J','L','shape','any')] for r in csv.DictReader(src)}
        assert np.array_equal(totals[:,:6],[expected[256],expected[257]]),totals
    records=[]
    fringe_score=np.zeros(8,dtype=np.int64)
    common=p['id'][skin]
    for path in sorted(folder.glob('fringe-*.bin')):
        assert path.stat().st_size%cell.itemsize==0
        record=np.fromfile(path,dtype=cell)
        assert np.all((record['level']>0)&(record['skin']>0)&(record['skin']<=15))
        mask=(record['skin'][:,None]&(1<<np.arange(4)))!=0
        assert np.array_equal(mask,np.isin(record['v'],p['id']))
        pos=local(p['id'],record['v'][mask])
        assert mark[pos].all() and np.array_equal(p['xyz'][pos],record['p'][mask])
        for a in range(0,len(record),40000):
            r=record[a:a+40000]
            fringe_score+=score(r['p'],r['metric'])
        records.append((record['id'].copy(),np.where(mask,np.searchsorted(common,record['v']),0).astype('<u8'),
                        record['physical'].copy(),record['skin'].copy()))
    assert len(records)==6
    ids,v,physical,mask=(np.concatenate(block) for block in zip(*records))
    assert len(np.unique(ids))==len(ids) and not np.isin(ids,b['id']).any()
    boundary(v,physical,local(common,front),mask)
    print('verified',volume,'points',len(p),'triangles',len(front),'physical',fixed,'skin',len(skin),'boundary',digest.hexdigest())
    print('cells q J L shape strict severe_shape L>4')
    for label,row in zip(('fringe','transition','outer_bulk','outer'),[fringe_score,*totals,totals.sum(axis=0)]):
        print(label,*row)
    print('volume',vol/6)
    return digest.digest(),vol

def test():
    # Upward front, positive tets on opposite sides, three labelled faces each.
    f=np.array([[0,1,2]],dtype='<u8')
    v=np.array([[0,1,2,3]],dtype='<u8')
    fixed=np.array([7],dtype='u1')
    skin=np.array([7],dtype='u1')
    assert boundary(v,fixed,f)==3
    assert boundary(v[:,[1,0,2,3]],fixed,f,skin)==0
    for t,b,m in [(f[:,::-1],v,fixed),(f,np.vstack([v,v]),np.tile(fixed,2)),(f,v,fixed-1)]:
        try:boundary(b,m,t)
        except AssertionError:continue
        raise AssertionError('bad interface accepted')
    print('self-check passed')

if __name__=='__main__':
    test()
    if len(sys.argv)>1:
        folder=Path(sys.argv[1])
        signature,volume=check(folder,folder/'after.bin',True)
        for trial in map(Path,sys.argv[2:]):
            result,v=check(folder,trial,False)
            assert result==signature and abs(v-volume)<1.e-12*volume
