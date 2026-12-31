"""Dimensional context for the cells that failed at least one original check."""
import numpy as np
from volume import measures

assert __debug__

def geometry(x,vol):
    # The physical altitude is the distance to the largest face.
    area=np.zeros(len(x))
    for j in range(4):
        a,b,c=x[:,j],x[:,(j+1)%4],x[:,(j+2)%4]
        np.maximum(area,np.linalg.norm(np.cross(b-a,c-a),axis=1),out=area)
    assert (area>0).all() and (vol>0).all()
    eye=np.array([1.,0.,0.,1.,0.,1.])
    q,j,span=measures(x,np.broadcast_to(eye,(len(x),4,6))).T
    return q,j,span,6*vol/area

def report(d,panels,cols,masks,write):
    q,j,span,h=geometry(d['p'],d['vol'])
    relative=h/span
    metric=np.minimum(d['q']/.2,d['J']/.05)
    euclidean=(q<.2)|(j<.05)
    longest=d['L'].max(axis=1)
    # Minimum of the three nominal increments on the parent panel. It is
    # a scale, not a reconstruction of a possibly truncated final step.
    bl=masks['BL']
    corners=panels[d['panel'][bl]]
    increments=cols[corners,10]*cols[corners,21]**(d['k'][bl,None].astype(int)-1)
    scale=np.full(len(h),np.nan)
    scale[bl]=h[bl]/increments.min(axis=1)
    assert np.isfinite(scale[bl]).all() and (scale[bl]>0).all()
    groups={'strict':np.ones(len(h),bool),'shape':metric<1.,'shape_below_quarter':metric<.25,
            'shape_within_5pct':(metric>=.95)&(metric<1.),'only_L':metric>=1.,'L_over_4':longest>4}
    stats=[]
    worst=[]
    for name,zone in masks.items():
        for label,group in groups.items():
            idx=np.flatnonzero(zone&group)
            if not len(idx):continue
            local=scale[idx]
            local=local[np.isfinite(local)]
            def summary(v):
                return np.quantile(v,[0.,.01,.5]) if len(v) else ['']*3
            stats.append([name,label,len(idx),d['vol'][idx].sum(),euclidean[idx].sum(),
                          *summary(q[idx]),*summary(j[idx]),*summary(h[idx]),*summary(relative[idx]),
                          len(local),*summary(local)])
            if label!='strict':continue
            for key,score in [('q',d['q']),('J',d['J']),('L',-longest),('aspect',relative),('altitude',h)]:
                i=idx[score[idx].argmin()]
                r=d[i]
                worst.append([name,key,r['id'],r['k'],r['marker'],r['stop'],r['crease'],r['skin'],r['partial'],
                              r['panel'],r['q'],r['J'],longest[i],q[i],j[i],h[i],span[i],relative[i],
                              scale[i] if bl[i] else '',r['vol'],*r['p'].mean(axis=0),*r['v']])
    def header(names):
        return ' '.join(s+'_'+p for s in names.split() for p in ['min','p01','p50'])
    write('physical','zone group cells volume euclidean_low '+header('q_E J_E height height_span')+
          ' rows_BL '+header('height_min_step'),stats)
    write('witness','zone criterion cell k marker stop crease skin partial panel q J L q_E J_E height span '+
          'height_span height_min_step volume x y z a b c d',worst)

def check():
    x=np.array([[[0.,0,0],[1.,0,0],[0.,1.,0],[0.,0.,1.]]])
    values=np.vstack(geometry(x,np.array([1./6.])))[:,0]
    assert np.allclose(values,[12*(.5**(2./3.))/9,1./np.sqrt(2.),np.sqrt(2.),1./np.sqrt(3.)])
    larger=np.vstack(geometry(4*x,np.array([64./6.])))[:,0]
    assert np.allclose(larger,values*[1,1,4,4])
