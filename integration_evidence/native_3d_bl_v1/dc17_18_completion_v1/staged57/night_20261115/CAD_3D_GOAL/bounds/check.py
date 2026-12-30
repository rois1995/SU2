"""Reconcile total and per-chart timings on both STEP walls."""
import csv
from pathlib import Path
import math
import re
import sys

assert __debug__
case=Path(sys.argv[1])
text=(case/'run.log').read_text()
assert 'box tests=4500' in text
peaks={i:int((case/f'peak-{i}.kib').read_text()) for i in range(6)}
print("sum of process peaks KiB",sum(peaks.values()))

def read(name,event,rank):
    with (case/f'{name}-{event}-{rank}.txt').open() as stream:
        rows=[{k:float(v) for k,v in row.items()} for row in csv.DictReader(stream,delimiter=' ')]
    assert rows and all(r['rank']==rank and r['event']==event for r in rows)
    return rows

for event in (2,1):
    record,=re.findall(rf"^event={event} (.*)",text,re.M)
    cert=dict(re.findall(r"(\w+)=(\S+)",record))
    assert cert['covered']=='27' and cert['passed']=='1'
    assert all(int(cert[k])==0 for k in ('m2s_failed','s2m_failed','unproved_forward','unproved_reverse','projection_failed'))
    print(event,record)
    costs=[]
    worst=None
    for rank in range(6):
        cost,=read('cost',event,rank)
        faces=read('face',event,rank)
        costs.append(cost)
        assert len({r['face'] for r in faces})==len(faces)
        for k in ('queries','old_fallback','new_fallback','recovered','introduced'):
            assert sum(r[k] for r in faces)==cost[k]
        assert cost['KiB']<=peaks[rank] and cost['elapsed']<=5400
        assert math.isclose(sum(r['time_value'] for r in faces),cost['time_fallback'],rel_tol=1.e-6)
        for f in faces:
            assert f['old_fallback']+f['introduced']==f['new_fallback']+f['recovered']
            assert math.ceil(f['recovered']/64)==f['nprobe']
            if f['nprobe'] and (not worst or f['d_boxed']-f['d_value']>worst['d_boxed']-worst['d_value']):
                worst=f
    for k in ('queries','old_fallback','new_fallback','recovered','introduced','over_microinch','skipped','KiB'):
        print(k,int(sum(r[k] for r in costs)))
    for k in ('worst_difference','time_old','time_fallback','forward','reverse','proof_rest','elapsed'):
        print(k,'max',max(r[k] for r in costs))
    print('sampled candidate farthest above raw ValueOfUV',worst)
