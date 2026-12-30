"""Reconcile per-owner decisions and integrate the layer thickness against incident panel area."""
import csv
from pathlib import Path
import numpy as np
import sys
import re
assert __debug__
case=sys.argv[1]
assert case in ('m6','crm')
m6=case=='m6'
base=Path('../goal_iges5') if m6 else Path('../goal_wall5/goal_crm3-1')
columns=np.loadtxt(base/('columns-1.csv' if m6 else 'columns.csv'),delimiter=',',skiprows=1)
old=np.loadtxt(base/('stopping-1.csv' if m6 else 'quality-2/stopping.csv'),delimiter=',',skiprows=1)
def growth(path,r):
    return list(csv.reader((path/f'growth-1-{r}.csv').open()))
def compare(path,ref,reference):
    same=0
    for rank in range(6):
        a,b=growth(ref,rank),growth(path,rank)
        before=[row for row in a if row[0]=='0' and row[2]!='normal']
        after=[row for row in b if row[0]=='0' and row[2]!='normal']
        assert len(before)>=10
        if not reference: assert before==after
        if a==b:same+=1
        else:
            diff=next(((x,y) for x,y in zip(a,b) if x!=y and x[2]!='normal'),None)
            if diff:print('first difference other than normal',ref,path,rank,diff)
    print('growth identical by rank',same,'of 6')
def run(mode,compare_to):
    folder=Path(case+'-'+mode)
    log=(folder/'run.log').read_text()
    assert re.search(r'LAYER_H9 pass=1 .*failed=0',log)
    stopped=np.loadtxt(folder/'stopping-1.csv',delimiter=',',skiprows=1)
    assert stopped.shape==compare_to.shape and np.isfinite(stopped).all() and (stopped[:,1]>0.).all()
    loss=stopped[:,1]-compare_to[:,1]
    print(mode,'old to new stopping reasons',dict(zip(*np.unique(10*compare_to[:,0]+stopped[:,0],return_counts=True))))
    print('depth more,less',np.sum(loss>0.),np.sum(loss<0.),'max abs',abs(loss).max())
    triangles=np.loadtxt(folder/'triangles.csv',delimiter=',',dtype=int)
    sites=columns[triangles,2:5]
    area=.5*np.linalg.norm(np.cross(sites[:,1]-sites[:,0],sites[:,2]-sites[:,0]),axis=1)
    weight=np.bincount(triangles.ravel(),np.repeat(area/3.,3),minlength=len(stopped))
    assert (weight>0.).all()
    depth,cap=stopped[:,1],columns[:,12]
    ideal=np.zeros_like(depth)
    step=columns[:,10].copy()
    for _ in range(48):
        rem=cap-ideal
        ideal+=np.where((rem>1.e-15)&(rem>=.25*step),np.minimum(rem,step),0.)
        step*=columns[:,21]
    assert (depth<=ideal+cap*1.e-12).all()
    early=stopped[:,0]>=2
    assert np.allclose(depth[~early],ideal[~early],rtol=1.e-12,atol=0.)
    print('below50',np.sum(depth<.5*cap),'min depth',np.min(depth/cap),'early',early.sum(),'area',weight[early].sum(),
          'below50 area',weight[depth<.5*cap].sum(),'loss',weight@(ideal-depth),'share',(weight@(ideal-depth))/(weight@ideal))
    if mode=='trial':
        compare(folder,Path(case+'-control'),False)
        votes=[line for line in log.splitlines() if line.startswith('BL_VOTE ')]
        print('votes',len(votes),'unresolved',sum(' left=0 ' not in line for line in votes))
    elif m6:compare(folder,base,True)
    return stopped
control=run('control',old)
run('trial',control)
