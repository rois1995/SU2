"""Audit ordinary wall stations at the boundary, before and after the affine binding."""
import sys
from pathlib import Path
import numpy as np
from scipy.spatial import cKDTree
from contour import offset
from itertools import islice
assert __debug__

def compare(path,event):
    col=np.loadtxt(path/f'columns-{event}.csv',delimiter=',',skiprows=1)
    panels=np.loadtxt(path/f'triangles-{event}.csv',delimiter=',',dtype=int)
    e=np.sort(np.stack((panels,np.roll(panels,1,axis=1)),axis=2).reshape(-1,2),axis=1)
    edge,count=np.unique(e,axis=0,return_counts=True)
    assert count.max()==2
    border=np.unique(edge[count==1])
    with (path/f'adapted_mesh_adap_{event:05d}.su2.native_ref').open() as stream:
        assert stream.readline().strip()=='SU2_NATIVE_REFERENCE_3D 9'
        nm,nf,na,npl,ng,nv,ns,version,rev,nc,size=map(int,stream.readline().split()[:-1])
        for line in islice(stream,nm+nf+na):pass
        planes={int(row[0]):row for row in (s.split() for s in islice(stream,npl))}
        for line in islice(stream,ng+nc):pass
        nodes=np.loadtxt(islice(stream,nv))
        faces=np.loadtxt(islice(stream,ns),dtype=int)
    present=faces[np.isin(faces[:,3],list(planes))]
    active=np.unique(present[:,:3])
    aff=nodes[np.isin(nodes[:,0],active)]
    assert len(aff)==len(active)
    i=np.repeat(border,col[border,13].astype(int))
    k=np.concatenate([np.arange(1,int(col[j,13])+1) for j in border])
    wall=col[i]
    depth=wall[:,10]*np.expm1(k*np.log(wall[:,21]))/(wall[:,21]-1.)
    depth[k==1]=wall[k==1,10]
    final=np.minimum(depth,wall[:,12])
    normal=wall[:,17:20]
    target=offset(wall,final)
    origin=wall[:,2:5]
    proposed=origin+target[:,None]*normal
    search=cKDTree(aff[:,1:4])
    distance,ind=search.query(proposed,k=2,workers=1)
    record=aff[ind[:,0]]
    # Identification only. The original residual test is applied below on matched stations.
    match=(distance[:,0]*1000<distance[:,1])&(distance[:,0]<wall[:,10]*.001)
    assert len(np.unique(ind[match,0]))==match.sum()
    print('boundary columns',len(border),'stations',len(i),'matched',match.sum(),'by version',
          {v:int(np.sum(match&(record[:,5]==v))) for v in np.unique(record[match,5].astype(int))})
    assert match.any()
    plane=np.array([list(map(float,planes[int(f)][4:])) for f in record[match,4]])
    p=proposed[match]
    pn=plane[:,3:6]
    print('max normal component of growth',abs((normal[match]*pn).sum(axis=1)).max())
    r=((p-plane[:,0:3])*pn).sum(axis=1)
    need=abs(r)>plane[:,6]
    foot=p-r[:,None]*pn/(pn*pn).sum(axis=1)[:,None]
    print('plane correction necessary',need.sum(),'largest plane residual',abs(r).max(),
          'largest actual shift',distance[match,0].max())
    for name,x in [('predicted',p),('triangle',record[match,1:4]),('affine',np.where(need[:,None],foot,p)),('exact_plane',foot)]:
        diff=abs(((x-origin[match])*normal[match]).sum(axis=1)-target[match])
        unit=(np.linalg.norm(x,axis=1)+np.linalg.norm(origin[match],axis=1)+target[match])*(
              k[match]+1)*np.finfo(float).eps
        eps=diff/unit
        j=np.argmax(eps)
        print(name,'out',np.sum(eps>128),'max_eps',eps[j],'abs',diff.max(),'worst',int(record[match,0][j]),
              i[match][j],k[match][j],int(record[match,4][j]),int(record[match,5][j]))
if __name__=='__main__':compare(Path(sys.argv[1]),int(sys.argv[2]))
