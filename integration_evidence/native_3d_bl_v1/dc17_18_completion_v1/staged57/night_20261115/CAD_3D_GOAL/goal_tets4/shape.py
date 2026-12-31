"""Diagnostic change of units, applied only to ordinary three-column BL sections."""
from pathlib import Path
import numpy as np
from stars_at_end import dtype,neighbour
from volume import measures
import csv,sys
assert __debug__

def units(r):
    n=r['normal']
    assert np.allclose((n*n).sum(axis=1),1.,atol=2.e-12,rtol=0.)
    d=r['p']-r['p'][:,:1]
    normal=(d*n[:,None,:]).sum(axis=2)
    plane=d-normal[:,:,None]*n[:,None,:]
    corners=r['corner'][:,None,:]==np.arange(3)[None,:,None]
    count=corners.sum(axis=2)
    assert np.array_equal(np.sort(count,axis=1),np.broadcast_to([1,1,2],count.shape))
    center=(corners@plane)/count[:,:,None]
    edge=center-np.roll(center,1,axis=1)
    delta=(edge*edge).sum(axis=2)
    width=np.sqrt(delta.mean(axis=1))
    row=np.arange(len(r))
    col=corners[row,count.argmax(axis=1)]
    a,b=np.nonzero(col)[1].reshape(-1,2).T
    step=r['step'][row,a]
    assert np.array_equal(step,r['step'][row,b]) and step.min()>0 and width.min()>0
    dz=abs(normal[row,b]-normal[row,a])
    shear=np.linalg.norm(plane[row,b]-plane[row,a],axis=1)
    x=plane/width[:,None,None]+(normal/step[:,None])[:,:,None]*n[:,None,:]
    identity=np.broadcast_to([1.,0,0,1,0,1],(len(r),4,6))
    shape=measures(x,identity)
    return np.column_stack((width,step,dz/step,np.rad2deg(np.arctan2(shear,dz)),shape))

def align(block,col,tri):
    n=block['normal']
    c=block['corner']
    row=np.arange(len(c))
    count=(c[:,None,:]==np.arange(3)[None,:,None]).sum(axis=2)
    a,b=np.nonzero(c==count.argmax(axis=1)[:,None])[1].reshape(-1,2).T
    pick=block['station'][row,a]<block['station'][row,b]
    a,b=np.where(pick,a,b),np.where(pick,b,a)
    v=tri[block['panel'],c[row,a]]
    w=col[v]
    k=block['k'].astype(int)
    step=block['step'][row,a]
    assert np.allclose(step,w[:,10]*w[:,21]**(k-1),rtol=5.e-14,atol=0.)
    def target(z):
        d=w[:,10]*np.expm1(z*np.log(w[:,21]))/(w[:,21]-1)
        first=np.minimum(w[:,10],d)
        return w[:,20]*first+np.minimum(2.85,w[:,20])*(np.minimum(d,w[:,12])-first)
    directed=w[:,17:20]
    lower,upper=block['p'][row,a],block['p'][row,b]
    x=upper-lower
    dz=(x*directed).sum(axis=1)
    tilt=np.rad2deg(np.arctan2(np.linalg.norm(x-directed*dz[:,None],axis=1),dz))
    scheduled=target(k)-target(k-1)
    assert np.all(scheduled>0.)
    ratio=dz/scheduled
    alignment=np.rad2deg(np.arccos(np.clip(abs((directed*n).sum(axis=1)),0.,1.)))
    p=block['p']
    edges=p[:,1:]-p[:,:1]
    volume=np.linalg.det(edges)
    altitude=np.zeros(len(block))+np.inf
    diameter=np.zeros(len(block))
    for j in range(4):
        y=p[:,np.arange(4)!=j,:]
        area=np.linalg.norm(np.cross(y[:,1]-y[:,0],y[:,2]-y[:,0]),axis=1)
        altitude=np.minimum(altitude,volume/area)
        diameter=np.maximum(diameter,np.linalg.norm(p-p[:,j:j+1],axis=2).max(axis=1))
    assert np.all(altitude>0.)
    return np.column_stack((v,scheduled,ratio,tilt,alignment,altitude,diameter))

def check():
    r=np.zeros(4,dtype=neighbour)
    r['normal']=[0,0,1]
    r['step']=.001
    r['corner']=[0,1,2,0]
    r['p']=[(0,0,0),(1,0,0),(.5,.8,0),(0,0,.001)]
    r['p'][1,:,:2]*=.001
    r['p'][2,2,1]=1.e-6
    r['p'][3,3,2]=.0001
    out=units(r)
    assert np.allclose(out[0,2:],out[1,2:]) and out[2,4]<.05 and out[2,5]<.0125
    assert np.isclose(out[3,2],.1) and out[3,5]<out[0,5]
    print('invariance, collapse and wrong height detected')

def report(folder,event,dest):
    def read(base,dt):
        return np.concatenate([np.fromfile(folder/f'{base}-{event}-{i}.bin',dt) for i in range(6)])
    bad=read('failed',dtype)
    bad=bad[(bad['q']<.05)|(bad['J']<.0125)]
    stars=read('neighbours',neighbour)
    ids,i,j=np.intersect1d(bad['id'],stars['id'],return_indices=True)
    assert len(set(ids))==len(bad)
    orig,r=bad[i],stars[j]
    assert np.array_equal(orig['v'],r['v'])
    k=r['k'].astype(int)
    eligible=(k>0)&(r['corner']<3).all(axis=1)&(orig['partial']==0)
    eligible&=(r['station'].min(axis=1)==k-1)&(r['station'].max(axis=1)==k)
    print('severe',len(r),'exterior',np.sum(k==0),'eligible',eligible.sum(),'other BL',np.sum((k>0)&~eligible))
    if not eligible.any():return
    s=r[eligible]
    old=orig[eligible]
    stats=units(s)
    col=np.loadtxt(folder/f'columns-{event}.csv',delimiter=',',skiprows=1)
    tri=np.loadtxt(folder/f'triangles-{event}.csv',delimiter=',',dtype=int)
    frame=align(s,col,tri)
    normal=stats[:,2]
    angle=stats[:,3]
    q,J,L=stats[:,4:].T
    with open(dest,'x',newline='') as stream:
        writer=csv.writer(stream)
        writer.writerow('id panel k q J L width step ratio tilt_deg local_q local_J local_L column requested_offset axis_ratio axis_tilt_deg plane_delta_deg altitude diameter'.split())
        for a,b in zip(old,np.column_stack((stats,frame))):
            writer.writerow([a['id'],a['panel'],a['k'],a['q'],a['J'],a['L'].max(),*b])
    passed=(q>=.2)&(J>=.05)
    severe=(q<.05)|(J<.0125)
    print('shape above original thresholds in local units',passed.sum(),'severe in local units',severe.sum())
    print('tilt degrees, ratio at 0/50/100%',np.quantile(angle,[0,.5,1.]),np.quantile(normal,[0,.5,1.]))
    panels,n=np.unique(old['panel'],return_counts=True)
    for count,panel in sorted(zip(n,panels),reverse=True)[:5]:
        use=s['panel']==panel
        print('panel',panel,'n',count,'pass',passed[use].sum(),'min q/J',q[use].min(),J[use].min(),
              'tilt max',angle[use].max(),'ratio',normal[use].min(),normal[use].max())
if __name__=='__main__':
    check()
    if sys.argv[1:]:report(Path(sys.argv[1]),int(sys.argv[2]),sys.argv[3])
