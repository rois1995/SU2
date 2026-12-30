"""Reconcile before and after the constrained motion, without relaxing a strict threshold."""
import csv
from hashlib import sha256
from pathlib import Path
import math
import numpy as np
from regions import dtype
import sys
import re
assert __debug__

def event(a):
    path=Path(f'quality-{a}')
    signed=set((path/'analysis.sha256').read_text().splitlines())
    def read(name):
        p=path/(name+'.csv')
        assert sha256(p.read_bytes()).hexdigest()+'  '+p.name in signed
        with p.open() as f:return list(csv.DictReader(f))
    populations=read('population')
    quality=read('by_role')
    physical=read('physical')
    edges=read('edge_totals')
    groups=read('regions')
    result={}
    for zone in ('all','BL','outer','transfer','exterior','BL1','BL1-10','BL11-20','BL21+','end','pinched','strip','end_early'):
        row=next((x for x in quality if x['zone']==zone and x['longest_role']=='all'),None)
        r={k:int(row[k]) if row else 0 for k in ('q','J','shape','L','only_L','both','cells')}
        r.update(qmin=float(row['q_min']) if row else .2,Jmin=float(row['J_min']) if row else .05,
                 Lmax=float(row['L_max']) if row else 1.8)
        since={x['group']:int(x['cells']) for x in physical if x['zone']==zone}
        assert since.get('strict',0)==r['cells']
        r.update(severe=since.get('shape_below_quarter',0),over4=since.get('L_over_4',0))
        assert r['shape']+r['only_L']==r['cells'] and r['only_L']+r['both']==r['L']
        edge=next((x for x in edges if x['zone']==zone),None)
        r['distinct']=int(edge['long']) if edge else 0
        if zone in ('all','BL','outer','transfer','exterior'):
            r['components']=sum(int(x['regions']) for x in groups if x['zone']==zone and x['metric']=='any')
        result[zone]=r
    for name in ('q','J','shape','L','any'):
        assert sum(int(x[name]) for x in populations)==result['all']['cells' if name=='any' else name]
    return ({int(x['k']):int(x['cells']) for x in populations},math.fsum(float(x['volume']) for x in populations),result)

def compare(old,new):
    a,x,before=old
    b,y,after=new
    assert a==b
    n=sum(a.values())
    assert x>0 and y>0 and abs(x-y)<=sys.float_info.epsilon*n*(x+y)
    print('cells',n,'repeat incidence by layer',len(a),'volumes',x,y)
    yield ['zone','quantity','before','after','change']
    for zone,base in before.items():
        final=after[zone]
        if zone in ('all','BL','outer'):
            for key in ('q','J','L','shape','cells','severe','over4'):
                assert final[key]<=base[key],(zone,key,base[key],final[key])
            for key,sign,threshold in [('qmin',-1,.2),('Jmin',-1,.05),('Lmax',1,1.8)]:
                assert sign*final[key]<=max(sign*threshold,sign*base[key])
            print(zone,'strict',base['cells'],final['cells'],'shape',base['shape'],final['shape'],
                  'severe',base['severe'],final['severe'],'L above four',base['over4'],final['over4'])
        for key in base:
            yield [zone,key,base[key],final[key],final[key]-base[key]]

if __name__=='__main__':
    total=0
    for rank in range(6):
        def first(event):
            path=Path(f'failed-{event}-{rank}.bin')
            assert path.stat().st_size%dtype.itemsize==0
            d=np.fromfile(path,dtype)
            k=d[d['k']==1]
            return np.sort(k,order='id')
        initial=first(1)
        assert initial.tobytes()==first(2).tobytes(),rank
        total+=len(initial)
    before,after=event(1),event(2)
    assert total==before[2]['BL1']['cells'] and before[2]['BL1']==after[2]['BL1']
    print('first-layer strict cells unchanged',total)
    source=Path('run.log').read_text()
    assert re.search(r'LAYER_H9 pass=1 n=[1-9][0-9]* failed=0',source)
    assert 'BL_MOVED seconds=' in source and 'LAYER_ERROR' not in source
    with open('changes.csv','w',newline='') as f:
        csv.writer(f,lineterminator='\n').writerows(compare(before,after))
