"""Join by supported vertex and cell incidence across boundary parameter refresh."""
import numpy as np
from scipy.spatial import cKDTree

def keys(cells):
    a=np.sort(np.asarray(cells,dtype='<u4'),axis=1)
    return np.ascontiguousarray(a).view('V16').ravel()

def support(d,xyz,cells,mesh,volumes):
    assert np.array_equal(xyz,mesh.P)
    assert len(mesh.E)==len(cells)
    ids,first,where=np.unique(d['v'].ravel(),return_index=True,return_inverse=True)
    pos=d['p'].reshape(-1,3)
    assert np.array_equal(pos[first][where.ravel()],pos)
    distance,indices=cKDTree(xyz).query(pos[first],k=2)
    shift,nodes=distance[:,0],indices[:,0]
    assert len(np.unique(nodes))==len(ids)
    assert (2*shift<distance[:,1]).all()
    assert np.array_equal(cKDTree(pos[first]).query(xyz[nodes])[1],np.arange(len(ids)))
    mapped=nodes[where.ravel()].reshape(-1,4)
    changed=shift>0
    affected=changed[where.ravel()].reshape(-1,4).any(axis=1)
    marker=np.zeros(len(ids),bool)
    for name,faces in mesh.M.items():
        on=np.isin(nodes,np.unique(faces))
        marker|=on
        print(name,'vertices',sum(on),'adjusted',sum(on&changed),'maximum',shift[on].max(initial=0.))
    print('node ids',len(ids),'exact positions',sum(~changed),'non-identical',sum(changed),
          'affected cells',sum(affected),'adjusted interior',sum(changed&~marker),
          'largest',shift.max(),'max shift/next',np.max(shift/distance[:,1]))
    i=np.argmax(shift)
    print('largest ID node xyz before after',ids[i],nodes[i],pos[first[i]],xyz[nodes[i]])
    raw=volumes(pos[first],where.ravel().reshape(-1,4),3)
    current=volumes(xyz,mapped,3)
    assert np.allclose(np.abs(raw),d['vol'],atol=0,rtol=1.e-7)
    assert np.all(current*raw>0)
    print('relative volume changes',np.percentile(np.abs(current/raw-1),[0,50,99,100]),
          'affected shape',sum(affected&((d['q']<.2)|(d['J']<.05))),'affected L',sum(affected&(d['L'].max(axis=1)>1.8)))
    needle=keys(mapped)
    assert np.unique(needle).size==len(d)
    for name,source in (('VTU',cells),('SU2',mesh.E)):
        table=np.sort(keys(source))
        hits=np.searchsorted(table,needle,side='right')-np.searchsorted(table,needle)
        print(name,'unique matches',sum(hits==1),'expected',len(d))
        assert np.all(hits==1)
    assert not (changed&~marker).any()
    return mapped
