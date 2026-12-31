"""Decompose the skin increment on signed BL stars without changing the construction."""
import csv
import sys
from pathlib import Path
import numpy as np
from stars import sidecar
from stars_at_end import bit, dtype, neighbour
from volume import measures

assert __debug__
upper = np.triu_indices(3)


def matrix(values):
    return values[..., [0,1,2,1,3,4,2,4,5]].reshape(*values.shape[:-1],3,3)


def dual(m, n):
    return 1. / np.einsum('...i,...ij,...j->...', n, np.linalg.inv(m), n)


def constrained(m, n, requested):
    gain = np.maximum(0., requested - dual(m,n))
    return m + np.einsum('...,...i,...j->...ij',gain,n,n)


def assess(sample,wall,tri):
    inside = (sample['skin'][:,None] & bit) != 0
    steps = sample['step']
    panels = tri[sample['panel']]
    source = panels[np.arange(len(panels))[:,None],sample['corner']]
    m = matrix(wall[source])
    n = sample['normal'][:,None,:]
    assert np.allclose((n*n).sum(axis=-1),1.,atol=2.e-12,rtol=0.)
    field = constrained(m,n,steps**-2)
    used = matrix(sample['tensor'])
    delta = used-field
    scale = np.linalg.norm(used,axis=(-1,-2))
    eig,r = np.linalg.eigh(delta)
    residual = np.where(inside, np.maximum(abs(eig[:,:,0]),abs(eig[:,:,1])),np.max(abs(eig),axis=-1))/scale
    axis = r[:,:,:,-1]
    measured = dual(m,axis)+np.where(inside,np.maximum(0.,eig[:,:,2]),0.)
    union = constrained(field,axis,measured)
    admissible = (residual.max(axis=-1) < 1.e-9)
    assert np.all(dual(union,n) >= dual(field,n)*(1.-1.e-7))
    assert np.all(dual(union,axis) >= measured*(1.-1.e-7))
    angle = np.degrees(np.arccos(np.clip(np.abs((axis*n).sum(axis=-1)),0.,1.)))
    theta = np.where(inside & (eig[:,:,2] > 1.e-9 * scale),angle,0.).max(axis=1)
    def quality(m):
        return measures(sample['p'],m[:,:,upper[0],upper[1]])
    return np.column_stack((admissible,residual.max(axis=1),theta,quality(field),quality(union)))


def flags(q):
    shape = (q[:,0]<.2)|(q[:,1]<.05)
    return (shape|(q[:,2]>1.8),shape,(q[:,0]<.05)|(q[:,1]<.0125),q[:,2]>1.8,q[:,2]>4.)


def read(folder,event):
    _,v,_ = sidecar(folder/f'prebl-{event}.bin')
    tri = np.loadtxt(folder/f'triangles-{event}.csv',dtype=int,delimiter=',')
    c = np.loadtxt(folder/f'columns-{event}.csv',delimiter=',',skiprows=1)
    idx = np.searchsorted(v['id'],c[:,0].astype('u8'))
    assert np.array_equal(v['id'][idx],c[:,0]) and np.array_equal(v['xyz'][idx],c[:,2:5])
    def records(key,kind):
        return np.concatenate([np.fromfile(folder/f'{key}-{event}-{i}.bin',kind) for i in range(6)])
    bad = records('failed',dtype)
    stars = records('neighbours',neighbour)
    included,i,j = np.intersect1d(bad['id'],stars['id'],return_indices=True)
    assert len(np.unique(bad['id'])) == len(bad) and len(np.unique(stars['id'])) == len(stars)
    for k in ('v','p','k','skin','panel','station'):
        assert np.array_equal(bad[k][i],stars[k][j]),k
    # Strips use bit 7, H9 interior sites use 3 and subdivided faces use 6+.
    selected = (stars['k']>0)&(stars['skin']!=0)&(stars['corner']<3).all(axis=1)
    block = stars[selected]
    expected = np.isin(block['id'],included)
    print(folder,event,'rejections',len(bad),'matched',len(i),'junction',len(block),'strict',expected.sum())
    source = tri[block['panel'][:,None],block['corner']]
    partial = (c[source,13] < block['k'][:,None]).any(axis=1)
    requested = c[source,10]*c[source,21]**(block['k'].astype(int)[:,None]-1)
    assert np.allclose(block['step'],requested,rtol=5.e-14,atol=0.)
    return expected,partial,block,v['metric'][idx],tri,c


def test():
    # Parallel and orthogonal constraints on an initially isotropic tetrahedron.
    n = np.eye(3)
    m = np.broadcast_to(np.eye(3),(3,3,3))
    row = constrained(m,n,16.)
    closed = constrained(row,n,4.)
    assert np.array_equal(row,closed)
    assert np.array_equal(dual(closed,n),np.full(3,16.))
    tilted = np.roll(n,1,axis=0)
    other = constrained(row,tilted,4.)
    assert np.array_equal(dual(other,n),np.full(3,16.))
    assert np.array_equal(dual(other,tilted),np.full(3,4.))
    tet = np.zeros(2,dtype=neighbour)
    tet['normal'] = [0.,0.,1.]
    tet['step'] = .25
    tet['skin'] = 1
    tet['corner'] = [0,1,2,0]
    tet['p'] = np.array([[0,0,0],[1,0,0],[0,1,0],[0,0,.25]])
    tet['tensor'] = [1.,0.,0.,1.,0.,16.]
    tet['tensor'][:,0,5] = 19.
    tet['tensor'][1,0,3] = 3.
    result = assess(tet,m[:,upper[0],upper[1]],np.array([[0,1,2]]))
    assert np.array_equal(result[:,0],[1,0])
    assert np.array_equal(result[0,3:6],result[0,6:9])


def main(folder,event):
    expected,partial,stars,wall,tri,col = read(folder,event)
    stats = np.concatenate([assess(part,wall,tri) for part in np.array_split(stars,len(stars)//20000+1)])
    old = measures(stars['p'],stars['tensor'])
    assert np.array_equal(expected,flags(old)[0])
    ok = stats[:,0]>0
    print('rank one, maximum relative residual',stats[ok,1].max(),'excluded',np.count_nonzero(~ok))
    if not ok.all():
        final = np.unique(np.loadtxt(folder/f'front-{event}.csv',dtype='u8',delimiter=','))
        # A fusion changes the metric on both owners, even where the retained ID is unchanged.
        observed = set()
        shared = []
        for r in stars[~ok]:
            skin = (r['skin']&bit)!=0
            nominal = col[tri[r['panel'],r['corner'][skin]],1].astype('u8')
            actual = r['v'][skin]
            print('distinct sources or merged metrics',r['id'],nominal,actual)
            assert np.all(np.isin(actual,final))
            merged = ~np.isin(nominal,final)
            assert np.all((nominal!=actual)[merged])
            observed.update(actual[merged])
            shared.append(set(actual))
        assert all(row & observed for row in shared)
    title = f'{folder.name}-{event}'
    with open(title+'.csv','x',newline='') as f:
        out = csv.writer(f,lineterminator='\n')
        out.writerow('group field sample any shape severe long over4 new_any new_shape new_severe q_min J_min L_max'.split())
        for group,which in [('all',ok),('partial',ok&partial),('full',ok&~partial)]:
            if not which.any():
                continue
            original = flags(old[which])
            for label,s in [('strict',old),('row',stats[:,3:6]),('dual',stats[:,6:9])]:
                p = s[which]
                hits = flags(p)
                new = [np.count_nonzero(a & ~b) for a,b in zip(hits[:3],original)]
                out.writerow([group,label,len(p),*map(np.count_nonzero,hits),*new,
                              p[:,0].min(),p[:,1].min(),p[:,2].max()])
    with open(title+'-worst.csv','x',newline='') as f:
        out = csv.writer(f,lineterminator='\n')
        out.writerow('id panel k truncated angle_deg q J L row_q row_J row_L dual_q dual_J dual_L'.split())
        chosen = np.flatnonzero(ok)
        for i in chosen[np.argsort(-old[chosen,2])[:10]]:
            r = stars[i]
            out.writerow([r['id'],r['panel'],r['k'],int(partial[i]),stats[i,2],*old[i],*stats[i,3:]])
    print('maximum',title,old[ok,2].max(),stats[ok,5].max(),stats[ok,8].max())


if __name__ == '__main__':
    test()
    main(Path(sys.argv[1]),int(sys.argv[2]))
