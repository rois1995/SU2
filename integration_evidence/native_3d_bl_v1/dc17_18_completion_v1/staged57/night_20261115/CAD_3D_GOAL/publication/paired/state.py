"""Measure both actual CRM-HL restarts independently of the history and quality gates."""
import csv
import hashlib
import os
from pathlib import Path
import sys
import numpy as np

assert __debug__
root=Path('../goal_crm2').resolve()
sys.path.insert(0,str(root))
os.chdir(root)

def signed(name,manifest):
    h=hashlib.sha256()
    with Path(name).open('rb') as stream:
        for buf in iter(lambda:stream.read(2**20),b''):
            h.update(buf)
    assert h.hexdigest()+'  '+name in Path(manifest).read_text().splitlines(), name

for name in ('check.py','capcheck.py','supports.py','stars.py','results.sha256','check.log','check.time'):
    signed(name,'receipt.list')
from check import rows,checkpoint,grid,state
for name in ('run.log','history.csv'):
    signed(name,'results.sha256')
with open('history.csv') as f:
    labels,*history=csv.reader(f,skipinitialspace=True)
values=np.array(history,float)
assert values.shape==(3,len(labels))
assert np.array_equal(values[:,labels.index('Adap_Cycle')],[0,1,2])
assert np.array_equal(values[:,labels.index('Inner_Iter')],np.zeros(3))
bad=[(i,labels[j].strip()) for i,j in zip(*np.where(~np.isfinite(values)))]
print('nonfinite history entries',bad,'history gate', 'FAILED' if bad else 'passed')
assert not bad or bad==[(0,'Buffet')]
text=Path('run.log').read_text(errors='replace')
native=rows(text.replace('NATIVE3D rank=','\nNATIVE3D rank='),'NATIVE3D rank=')
layers=rows(text,'NATIVE3D_LOCAL_BL stage=')
timers=rows(text.replace('NATIVE3D_TIMER_SUMMARY root=remesh','\nNATIVE3D_TIMER_SUMMARY root=remesh'),
            'NATIVE3D_TIMER_SUMMARY root=remesh boundary=final ')
assert len(native)==len(timers)==12 and len(layers)==2
assert text.count('States not admissible after the projection (stage 1 predicate, k_lo floor with SST): 0;')==2
assert text.count('NATIVE3D_LOCAL_BL param_refresh_ok')==2 and 'param_refresh_warning' not in text
for i,b in enumerate(layers,1):
    ranks,clocks=(x[6*i-6:6*i] for x in (native,timers))
    assert all(sorted(int(t['rank']) for t in items)==list(range(6)) for items in (ranks,clocks))
    peak=sum(int(r['process_peak_rss']) for r in ranks)
    assert all(r['complete']=='1' and int(r['job_peak_rss'])==peak for r in ranks)
    coverage=min(float(t['coverage']) for t in clocks)
    assert coverage>=.95 and all(t['fixedstorage']=='4120' for t in clocks)
    assert max(float(t['total']) for t in ranks)<=5400 and peak<=196608*2**20
    size,={int(r['final']) for r in ranks}
    name=f'adapted_mesh_adap_{i:05}.su2'
    restart=f'restart_flow_adap_{i:05}.dat'
    print('event',i,'cells',size,'coverage',coverage,'summed process peaks',peak)
    for path in (restart,name,name+'.native_ref',name+'.native_bl_base'):
        signed(path,'results.sha256')
    checkpoint(name,b)
    data=state(restart)
    tags=grid(name,data[:,:3],size)
    assert sum(tags.values())-tags['Farfield']-tags['Symmetry']==int(b['h9_faces'])
    del data
print('published states and coordinates verified',len(layers))
