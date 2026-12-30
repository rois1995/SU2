"""Summarize paired motion, checks and independent local recovery experiments."""
from pathlib import Path
from hashlib import sha256
import csv
import re
import sys
assert __debug__
d=Path(sys.argv[1])
signed=set((d/'receipt.list').read_text().splitlines())
def check(p):
    assert sha256(p.read_bytes()).hexdigest()+'  '+str(p.relative_to(d)) in signed,p
    return p.read_text()
def rows(folder,name):
    return list(csv.DictReader(check(folder/(name+'.csv')).splitlines()))
def same(name):
    for line in run.splitlines():
        if line.startswith(name):
            yield dict(re.findall(r'(\w+)=(\S+)',line))
def one(name):
    item,=same(name)
    return item
for case in ('goal_iges3','goal_crm3'):
    for k in (1,2):
        f=d/f'{case}-{k}'
        check(f/'verified.sha256')
        run=check(f/'run.log')
        assert one('LAYER_H9')['pass']=='1'
        assert [x['ok'] for x in same('BL_PROGRESSION')]==['1','1']
        combined=sum(int(check(f/f'peak-{r}.kib')) for r in range(6))
        phase={x['stage']:float(x['elapsed']) for x in same('LAYER_COST') if x['rank']=='0'}
        print(f.name,'equal',sum(int(r['equal']) for r in rows(f,'comparison')),'of 48',
              'seconds, motion, sum MiB',round(phase['heights'],2),one('BL_MOVED')['seconds'],round(combined/1024,2))
        print(check(f/'changes.log').strip())
        for z in ('all','BL','outer','end','transfer','strip'):
            v={x['quantity']:x['before']+'>'+x['after'] for x in rows(f,'changes') if x['zone']==z}
            print(z,*[key+'='+v[key] for key in ('cells','qmin','Jmin','Lmax','distinct','components') if key in v])
        for group in ('actual','historical'):
            if not (f/(group+'.csv')).exists():continue
            links=rows(f,group)
            matched=[x for x in links if x['status']=='matched']
            print(group,'all, matched, tensor',len(links),len(matched),sum(x['identical_tensor']=='1' for x in matched))
            for key in ('single_current_L','reference_tensor_L_1','reference_tensor_L_2','current_tensor_L_1','current_tensor_L_2','strict_over_L_1','strict_over_L_2'):
                values=[float(x[key] or 0.) for x in matched]
                print(key,sum(x>1.8 for x in values),max(values,default=0.))
        stops=rows(f,'schedules')
        print('slab',len(stops),'arrests',sum(len(x['stopped'].split()) for x in stops),
              'alternate',sum(max(0,int(x['kept'])) for x in stops))
        ob=rows(f,'obstructions')
        print('exterior witnesses, nonpositive, with interior, viable, local',len(ob),sum(int(x['positive'])==0 for x in ob),
              *(sum(int(x[key])!=0 for x in ob) for key in ('interior','viable','local')))
