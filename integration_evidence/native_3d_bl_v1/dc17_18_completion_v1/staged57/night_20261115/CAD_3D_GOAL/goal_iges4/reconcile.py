"""Audit each paired execution even when the mesh is rejected by a later physical gate."""
from pathlib import Path
import sys
import csv
import numpy as np
import filecmp
import check
import compare

assert __debug__ and sys.argv[1] in ('continuous','disk')
isolated=sys.argv[1]=='disk'
source=Path('run.log').read_text(errors='replace')
bl=check.rows(source,'NATIVE3D_LOCAL_BL stage=')
assert len(bl)==(1 if isolated else 2)
ranks=check.rows(source.replace("NATIVE3D rank=","\nNATIVE3D rank="),"NATIVE3D rank=")
assert len(ranks)==6*len(bl)
issues=[]
for event,b in enumerate(bl,1):
    trial=compare.event('.',event)
    base=Path('adapted_mesh_adap_%05d.su2.native_bl_base'%event)
    assert filecmp.cmp('prebl-%d.bin'%event,base,shallow=False)
    columns=np.loadtxt(f'columns-{event}.csv',skiprows=1,delimiter=',',ndmin=2)
    panels=np.loadtxt(f'triangles-{event}.csv',delimiter=',',dtype=np.int64,ndmin=2)
    assert panels.shape==(int(b['h9_faces']),3) and np.array_equal(np.unique(panels),np.arange(len(columns)))
    assert columns.shape[1]==22 and np.isfinite(columns).all() and (columns[:,10]>0).all()
    assert (columns[:,13]>=1).all() and columns[:,13].max()==int(b['layers'])
    equivalent=check.rows(source.replace("WALL_PLANS event=","\nWALL_PLANS event="),"WALL_PLANS event=")
    pairs=[p for p in equivalent if int(p["event"])==event]
    if len(pairs)!=1 or int(pairs[0]["sites"])!=len(columns) or pairs[0]["equal"]!="1":
        issues.append(("fixed versus equivalent",event,pairs))
    print("equal plans",pairs)
    print('columns',len(columns),'mean predicted fixed, sampled, actual, built',columns[:,[6,7,8,13]].mean(axis=0))
    progress=check.rows(source.replace("BL_PROGRESSION stage=","\nBL_PROGRESSION stage="),"BL_PROGRESSION stage=")
    probes=[r for r in progress if int(r["stage"])==event]
    assert [int(r["final"]) for r in probes]==[0,1]
    if any(r["ok"]!="1" for r in probes):issues.append(("station",event,probes))
    bad,size=check.totals(event,b)
    group=ranks[6*(event-1):6*event]
    assert sorted(int(row['rank']) for row in group)==list(range(6))
    assert {int(row['final']) for row in group}=={size}
    print('quality',event,bad,'of',size,'rejected')
    if bad:issues.append('q/J/L event %d'%event)
    assert b['h9_passed']=='1' and b['h9_failed']=='0'
    if isolated:
        earlier=compare.event('..',2)
        first=compare.first_diff(earlier,trial)
        print('growth divergence',first)
        if first:issues.append('growth')
        for pattern in ['input-{}.bin','prebl-{}.bin','columns-{}.csv','triangles-{}.csv','markers-{}.csv','panels-{}.csv','front-{}.csv','stopping-{}.csv']+['height-{}-%d.bin'%i for i in range(6)]:
            if not filecmp.cmp(pattern.format(1),'../'+pattern.format(2),shallow=False):issues.append(pattern)
        for r in range(6):
            if not filecmp.cmp(f'failed-1-{r}.bin',f'../failed-2-{r}.bin',shallow=False):
                issues.append(('failed',r))
        for tag in ['layers','outer-before','outer-pass','outer-after','census']:
            for r in range(6):
                if not filecmp.cmp(f'{tag}-1-{r}.csv',f'../{tag}-2-{r}.csv',shallow=False):
                    issues.append((tag,r))
def physical(name,cycle):
    with open(name) as stream:
        header,*data=csv.reader(stream,skipinitialspace=True)
    table=np.array(data,dtype=float)
    start=header.index('Adap_Iter')+1
    values=table[table[:,header.index('Adap_Cycle')]==cycle,start:]
    assert values.size and np.isfinite(values).all()
    return header[start:],values

if isolated:
    fields,old=physical('../history.csv',2)
    extra,new=physical('history.csv',1)
    assert fields==extra and old.shape==new.shape
    print('CFD comparison',old.shape,'different entries',np.count_nonzero(old!=new))
    if not np.array_equal(old,new):issues.append('CFD')
    from restored import check_target
    assert check_target()==len(check.state('restart.dat' if Path('restart.dat').exists() else 'restart_flow.dat'))
print('unmet checks',issues)
assert not issues
