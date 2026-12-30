"""Reevaluate the fixed-wall shape bound for a signed control and wall repair trial."""
from pathlib import Path
import numpy as np
from hashlib import sha256
from regions import dtype
from foot import study
import sys
assert __debug__
control=Path('../../goal_relax2')
changed=Path('../../goal_wall5')
case=sys.argv[1]
donor,no=case.split('-')
assert case in ('goal_crm3-1','goal_iges3-2')

def signature(p,record):
    with p.open('rb') as src:
        h=sha256()
        for data in iter(lambda: src.read(1048576),b''):h.update(data)
    assert h.hexdigest()+'  '+record in Path('../check.sha256').read_text().splitlines(),p
    return p

for version,folder in [('control',control),('wall',changed)]:
    path=folder/case
    top=path/'quality-2'
    signature(top/'analysis.sha256',str(top/'analysis.sha256')[3:])
    def signed(name,manifest=None):
        if name=='stars.py':return signature(Path('../stars.py'),'stars.py')
        if name=='run.cfg':return signature(Path('../..')/donor/name,'../'+donor+'/'+name)
        if name.startswith('prebl-'):
            if version=='control':
                base=Path('../..')/donor/f'prebl-{no}.bin'
                listing=path/'inputs.sha256'
                record=str(base)
            else:
                base=path/'result.bin'
                listing=path/'raw.sha256'
                record='result.bin'
            signature(listing,str(listing)[3:])
            assert sha256(base.read_bytes()).hexdigest()+'  '+record in listing.read_text().splitlines()
            return base
        return top/name.replace('-2.csv','.csv')
    cells=np.concatenate([np.fromfile(top/f'failed-{r}.bin',dtype) for r in range(6)])
    print(case,version)
    study(2,cells,signed,Path(f'{version}.csv'))
    # Integrate the lost extrusion depth against one third of each incident wall panel.
    # This is an offset integral. The physical volume also depends on curvature and miters.
    v=np.loadtxt(top/'columns.csv',skiprows=1,delimiter=',')
    stop=np.loadtxt(top/'stopping.csv',skiprows=1,delimiter=',')
    faces=np.loadtxt(top/'triangles.csv',delimiter=',',dtype=int)
    patch=np.loadtxt(top/'panels.csv',dtype=int)
    names=[s.split(',')[0] for s in (top/'markers.csv').read_text().splitlines()]
    x=v[faces,2:5]
    area=.5*np.linalg.norm(np.cross(x[:,1]-x[:,0],x[:,2]-x[:,0]),axis=1)
    h,cap,g=v[:,10],v[:,12],v[:,21]
    depth=stop[:,1]
    normal=np.zeros(len(v))
    step=h.copy()
    for _ in range(48):
        residual=cap-normal
        normal+=np.where((residual>1.e-15)&(residual>=.25*step),np.minimum(residual,step),0.)
        step*=g
    assert (depth>0.).all() and (depth<=normal+1.e-12*normal).all()
    loss=np.maximum(0.,normal-depth)
    early=stop[:,0]>=2
    assert np.allclose(loss[~early],0.,atol=1.e-12*np.max(cap),rtol=0.)
    with Path(f'{version}-depth.csv').open('w') as stream:
        print('marker,cause,sites,area,area_share,area_below50,commanded_integral,lost_integral,fraction,max_share_id,x,y,z,layers,depth,cap',file=stream)
        for tag in [-1,*range(len(names))]:
            sel=(patch==tag) if tag>=0 else np.ones(len(faces),bool)
            weight=np.bincount(faces[sel].ravel(),np.repeat(area[sel]/3.,3),minlength=len(v))
            target=weight@normal
            for why,label in enumerate(['last','depth','collision','layer','volume','early']):
                selected=((stop[:,0]==why) if why<5 else early)&(weight>0.)
                if not selected.any():continue
                w=weight*selected
                peak=np.where(selected,w*loss,-1.).argmax()
                print(names[tag] if tag>=0 else 'all',label,selected.sum(),weight.sum(),w.sum(),w[depth<.5*cap].sum(),target,
                      w@loss,(w@loss)/target,int(v[peak,0]),*v[peak,2:5],int(v[peak,13]),depth[peak],cap[peak],sep=',',file=stream)
