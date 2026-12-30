"""Rejoin incident cells from all ranks, checking selected stars against the signed failures."""
from pathlib import Path
import numpy as np
from regions import a,b,dtype
from volume import measures
assert __debug__

neighbour=np.dtype([('id','<u8'),('v','<u8',4),('p','<f8',(4,3)),('tensor','<f8',(4,6)),
                    ('normal','<f8',3),('step','<f8',4),('panel','<u4'),('k','u1'),('trace','u1'),
                    ('skin','u1'),('keep','u1'),('corner','u1',4),('station','u1',4)])
assert neighbour.itemsize==400
bit=np.uint8([1,2,4,8])

def load(folder,event):
    def records(name,kind):
        files=[folder/f'{name}-{event}-{i}.bin' for i in range(6)]
        assert all(f.stat().st_size%kind.itemsize==0 for f in files)
        data=np.concatenate([np.fromfile(path,kind) for path in files])
        assert len(np.unique(data['id']))==len(data)
        return data
    bad=records('failed',dtype)
    stars=records('neighbours',neighbour)
    low=(bad['role']==4)&(bad['L']>1.8)
    i,j=np.where(low)
    lower=bad['v'][i,np.where(bad['station'][i,a[j]]<bad['station'][i,b[j]],a[j],b[j])]
    severe=(bad['q']<.05)|(bad['J']<.0125)
    required=np.union1d(lower,bad['v'][severe].ravel())
    on=(stars['keep'][:,None]&bit)!=0
    assert np.array_equal(np.unique(stars['v'][on]),required)
    assert np.array_equal(on,np.isin(stars['v'],required))
    assert np.all(on.any(axis=1))
    # Every face touching a selected vertex occurs twice or carries a physical tag.
    for index in range(4):
        assert np.all(stars['v'][:,index]<=np.iinfo(np.uint32).max)
    faces=[]
    for j in range(4):
        sel=np.any(on[:,bit!=bit[j]],axis=1)
        ids=np.sort(stars['v'][sel][:,bit!=bit[j]],axis=1).astype(np.uint32)
        outer=(stars['trace'][sel]&bit[j])!=0
        faces.append(np.column_stack((ids,outer.astype(np.uint32))))
    f=np.concatenate(faces)
    del faces
    f=f[np.lexsort(f[:,2::-1].T)]
    first=np.flatnonzero(np.r_[True,np.any(f[1:,:3]!=f[:-1,:3],axis=1)])
    count=np.diff(np.r_[first,len(f)])
    assert count.max()<=2 and np.all(np.repeat(count,count)+f[:,3]==2)
    print('stars',len(required),'cells',len(stars),'faces',len(first),'physical',int(f[:,3].sum()))
    del f,first,count
    included,ib,ic=np.intersect1d(bad['id'],stars['id'],assume_unique=True,return_indices=True)
    assert np.all(np.isin(bad['id'][severe|low.any(axis=1)],included))
    for k in ('v','p','k','skin','panel','station'):
        assert np.array_equal(bad[k][ib],stars[k][ic]),k
    # Compare independently recomputed mean-tensor and edge metrics to the original decisions.
    measure=np.concatenate([measures(z['p'],z['tensor']) for z in np.array_split(stars,len(stars)//50000+1)])
    signed=np.column_stack((bad['q'][ib],bad['J'][ib],bad['L'][ib].max(axis=1)))
    discrepancy=np.abs(measure[ic]-signed)
    rejected=(measure[:,0]<.2)|(measure[:,1]<.05)|(measure[:,2]>1.8)
    print('independently repeated',len(ic),'max absolute difference',discrepancy.max(axis=0),
          'different decisions',np.count_nonzero(rejected!=np.isin(stars['id'],included)))
    assert np.array_equal(np.sort(stars['id'][rejected]),included)
    return stars,bad
