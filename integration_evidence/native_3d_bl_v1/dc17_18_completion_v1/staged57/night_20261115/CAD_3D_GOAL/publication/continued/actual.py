"""Measure the published continuation even if the historical cell count or decisions differ."""
from pathlib import Path
import os
import sys
import hashlib

assert __debug__
root=Path('../goal_resume1').resolve()
sys.path.insert(0,str(root))
from disk_check import state, grid, checkpoint, check_history, rows, physical

os.chdir(root/'replay')
for path in ('run.log','history.csv','restart_flow_adap_00001.dat','adapted_mesh_adap_00001.su2','adapted_mesh_adap_00001.su2.native_bl_base'):
    digest=hashlib.sha256()
    with open(path,'rb') as f:
        for buf in iter(lambda:f.read(2**20),b''):digest.update(buf)
    assert digest.hexdigest()+'  '+path in Path('results.sha256').read_text().splitlines()
text=Path('run.log').read_text(errors='replace')
native=rows(text.replace('NATIVE3D rank=','\nNATIVE3D rank='),'NATIVE3D rank=')
assert sorted(int(r['rank']) for r in native)==list(range(6))
assert all(int(r['complete'])==1 and int(r['initial'])==22422750 for r in native)
size,={int(r['final']) for r in native}
b,=rows(text,'NATIVE3D_LOCAL_BL stage=')
print('published cells',size,'control cells',31153885,'equal',size==31153885)
assert int(b['row_unmeasured'])==0 and b['h9_passed']=='1' and b['h9_failed']=='0'
name='adapted_mesh_adap_00001.su2'
checkpoint(name,b)
data=state('restart_flow_adap_00001.dat')
tags=grid(name,data[:,:3],size)
assert sum(tags.values())-tags['Farfield']-tags['Symmetry']==int(b['h9_faces'])
check_history([1])
fields,values=physical(Path('history.csv'),1)
print('one CFD step',list(zip(fields,values[0])))
print('quality rejections',b['row_bad_after'],'control 460882')
