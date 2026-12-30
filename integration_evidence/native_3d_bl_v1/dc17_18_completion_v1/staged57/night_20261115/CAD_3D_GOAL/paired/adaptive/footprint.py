"""Measure the wall support of shortened grid lines in a signed continuous run."""
import csv
from hashlib import sha256
from pathlib import Path
import sys
import numpy as np
assert __debug__
here=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(here))
sys.path.insert(0,str(here/'goal_iges3'))
from regions import labels
from engineering.overview import read,verify

def groups(t,subset):
    # A vertex touching several patches still has one global component.
    x,y=t.ravel(),np.roll(t,-1,axis=1).ravel()
    active=subset[x]&subset[y]
    return labels(len(subset),x[active],y[active])[subset]

def reach(root,items,event):
    def load(stem,dtype=float):
        path=verify(root,items,f'{stem}-{event}.csv')
        return np.loadtxt(path,delimiter=',',dtype=dtype,skiprows=int(dtype==float))
    t=load('triangles',int)
    c=load('columns')
    stop=load('stopping')
    patch=load('panels',int)
    with verify(root,items,f'markers-{event}.csv').open() as f:
        names=[row[0] for row in csv.reader(f)]
    assert len(c)==len(stop)==len(np.unique(t))==len(np.unique(c[:,0]))
    assert len(patch)==len(t) and t.min()==0 and t.max()==len(c)-1
    assert set(patch)==set(range(len(names)))
    x,y,z=c[t,2:5].transpose(1,0,2)
    a=.5*np.linalg.norm(np.cross(y-x,z-x),axis=1)
    assert np.min(a)>0
    hit=np.bincount(t.ravel(),np.repeat(a/3,3))
    cap=c[:,12]
    fraction=stop[:,1]/cap
    assert (fraction>0).all() and (fraction<=1.+1.e-12).all()
    early=stop[:,0]>=2
    checks=read(verify(root,items,f'quality-{event}/coverage.csv'))
    by_name={r['cause']:r for r in checks if r['patch']=='all'}
    assert np.isclose(hit.sum(),float(by_name['all']['area']),rtol=1.e-12,atol=0.)
    assert int(by_name.get('early',{}).get('vertices',0))==early.sum()
    assert int(by_name['all']['below50'])==(fraction<.5).sum()
    assert np.all(early[fraction<.5])
    jump=np.ptp(fraction[t],axis=1)
    for name,subset in [('early',early),('below50',fraction<.5)]:
        cluster=groups(t,subset)
        vertices=np.where(subset)[0]
        ids,counts=np.unique(cluster,return_counts=True)
        for label in [None,*ids[np.argsort(-counts,kind='stable')]]:
            use=vertices if label is None else vertices[cluster==label]
            if not len(use):
                print(event,name,'none')
                continue
            worst=use[np.argmin(fraction[use])]
            marked=np.zeros(len(c),bool)
            marked[use]=True
            incidence=marked[t].any(axis=1)
            markers='|'.join(names[i] for i in np.unique(patch[incidence]))
            losses=hit[use]*(cap[use]-stop[use,1])
            row=[event,name,'all' if label is None else label,markers,len(use),
                 len(ids) if label is None else 1,counts.max() if label is None else len(use),
                 *(int(np.sum(stop[use,0]==r)) for r in (2,3,4)),incidence.sum(),a[incidence].sum(),hit[use].sum(),
                 hit[use].sum()/hit.sum(),losses.sum()/(hit@cap),jump[incidence].max(),
                 np.sum(jump[incidence]>.5),int(c[worst,0]),fraction[worst],int(c[worst,13]),*c[worst,2:5]]
            assert sum(row[7:10])==len(use)
            if label is None:
                print(event,name,len(use),'components',len(ids),'largest',counts.max(),
                      'area share %.8g deficit %.8g jump %.6g panels above half %d'%tuple(row[13:17]))
            yield row

def main(folder):
    assert sha256((here/'goal_iges3/regions.py').read_bytes()).hexdigest()=='65ecd6eec511380d14e0052569ab5de16d739eb49ac289175ba32be88fa2352d'
    items=set((folder/'receipt.list').read_text().splitlines())
    with (folder/'footprint.csv').open('w',newline='') as stream:
        out=csv.writer(stream,lineterminator='\n')
        out.writerow(('event set component patches vertices components largest collision layer exterior panels area '
                      'dual_area share depth_deficit jump_max abrupt worst ratio k x y z').split())
        for event in (1,2):out.writerows(reach(folder,items,event))

if __name__=='__main__':
    test=groups(np.array([[0,1,2],[2,3,4],[4,5,6]]),np.array([1,1,0,1,0,1,1],bool))
    assert np.array_equal(np.sort(np.unique(test,return_counts=True)[1]),[1,2,2])
    main(Path(sys.argv[1]))
