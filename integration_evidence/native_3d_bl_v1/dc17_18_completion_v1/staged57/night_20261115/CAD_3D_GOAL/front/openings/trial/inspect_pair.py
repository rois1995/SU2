"""Verify matching wall, stations, retry choices and growth records. Print both strict results."""
import csv
from pathlib import Path
import re
import sys
assert __debug__

def records(path):
    with path.open() as f:return list(csv.DictReader(f))

def report(p):
    text=(p/'run.log').read_text()
    def row(prefix):
        line,=(line for line in text.splitlines() if line.startswith(prefix+' '))
        return {k:int(v) for k,v in re.findall(r'(\w+)=(\d+)(?= |$)',line)}
    h=row('LAYER_H9')
    assert h['pass']==1 and h['failed']==0 and h['n']==sum(1 for _ in (p/'triangles.csv').open())
    opening=row('BL_COUNTS')
    before=row('NATIVE3D_BL_BOUND')
    after=row('BL_FINAL')
    assert before.keys()==after.keys() and before["cells"]==after["cells"] and before["layers"]==after["layers"]
    assert all(after[k]<=v for k,v in before.items())
    runs=records(p/'passes.csv')
    accepted=records(p/'accepted.csv') if (p/'accepted.csv').is_file() else []
    assert len(accepted)==int(runs[-1]['opened'])
    assert len(accepted)==len({a['column'] for a in accepted})
    assert sum(int(a['intervals']) for a in accepted)==opening['extra']
    assert all(int(x['span'])>int(y['span']) and int(x['opened'])>=int(y['opened'])
               and int(x['affected'])>0 for x,y in zip(runs,runs[1:]))
    assert int(runs[-1]['affected'])==0 and int(runs[-1]['can_delay'])==0
    assert (p/'peak-0.kib').is_file()
    peak=sum(int((p/f'peak-{r}.kib').read_text()) for r in range(6))
    print(p,len(runs),len(accepted),opening['extra'],h['n'],peak,after)
    return {int(a['column']):int(a['level']) for a in accepted}

key=sys.argv[1]
assert key in ('m6','crm')
a,b=(Path(f'{key}-{part}') for part in ('control','trial'))
for item in ['stopping-1.csv','triangles.csv','panels.csv','markers.csv']+[f'{stem}-1-{r}.csv' for stem in ('stops','growth') for r in range(6)]:
    assert (a/item).read_bytes()==(b/item).read_bytes(),item
cols=Path('../goal_iges5/columns-1.csv' if key=='m6' else '../goal_wall5/goal_crm3-1/columns.csv')
stopped=records(a/'stopping-1.csv')
lookup=[{int(row['column']):row for row in records(folder/'accepted.csv')} for folder in (a,b) if (folder/'accepted.csv').is_file()]
with cols.open() as f:
    for v,row in enumerate(csv.DictReader(f)):
        for chosen in lookup:
            if v not in chosen:continue
            arc=chosen[v]
            k=int(arc['level'])
            step,depth=float(row['h0']),0.
            for j in range(1,k):
                remaining=float(row['target_T'])-depth
                assert remaining>=.25*step
                depth+=min(step,remaining)
                step*=float(row['growth'])
            assert k>1 and depth==float(arc['cut'])<float(arc['reach'])==float(stopped[v]['depth'])
    assert v+1==len(stopped)
base,trial=map(report,(a,b))
print('gained',len(trial.keys()-base.keys()),'lost',len(base.keys()-trial.keys()),
      'delayed',sum(trial[v]>base[v] for v in trial.keys()&base.keys()))
