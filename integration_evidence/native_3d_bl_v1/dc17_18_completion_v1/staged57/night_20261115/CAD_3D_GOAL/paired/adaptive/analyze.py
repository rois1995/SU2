"""Cross-check each event of the live solver against its own final quality census."""
import csv
from pathlib import Path
import sys
import re
assert __debug__
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from engineering.overview import headings,read,summarize,verify
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from summary import combine,fields
root=Path(sys.argv[1])
job=int(sys.argv[2])
items=set((root/'receipt.list').read_text().splitlines())
account=verify(root,items,'account.log').read_text()
assert re.search(r'^jobnumber\s+'+str(job)+r'\s*$',account,flags=re.M)
source=verify(root,items,'run.log').read_text(errors='replace')
def tagged(tag):
    return [fields(x) for x in source.replace(tag,'\n'+tag).splitlines() if x.startswith(tag+' ')]
def table(name,rows):
    with (root/name).open('w',newline='') as f:
        csv.writer(f,lineterminator='\n').writerows(rows)
totals=list(combine(root,job))
assert len(totals)==2 and not any(r['initial_nonfinite'] for r in totals)
measurements=[headings()]
fronts=[['event','columns','extra_sites','skin','facets','merged','cavities','old','new','h8_bad','final_outer_bad','join_s','audit_s','audit_peak_MiB']]
edits=tagged('NATIVE3D_BL_EXTERIOR')
assert len(edits)==12
for i,r in enumerate(totals,1):
    assert r['returned'] and r['event']==i and r['wall']==r['H9']
    def data(name):
        return read(verify(root,items,f'quality-{i}/{name}.csv'))
    event=list(summarize(data,r,True))
    assert event and all(m[2] and len(m)==len(headings()) for m in event)
    assert event[0][3:6]==['all',r['tets'],r['rejected']]
    measurements.extend(event)
    r['strict']='fail' if r['rejected'] else 'pass'
    result,=[m for m in tagged('BL_CENSUS') if int(m['event'])==i]
    plan,=[m for m in tagged('WALL_PLANS') if int(m['event'])==i]
    assert plan['equal']=='1' and int(plan['sites'])==int(r['columns'])
    current=edits[6*i-6:6*i]
    assert sorted(int(m['rank']) for m in current)==list(range(6))
    assert {m['fusions'] for m in current}=={result['merged']}
    cells=[verify(root,items,f'outer-pass-{i}-{k}.csv').read_text().splitlines()[-1].split(',') for k in range(6)]
    assert all(c[0]=='total' for c in cells)
    n,removed,inserted=[sum(int(m[key]) for m in current) for key in ('cavities','removed','inserted')]
    assert sum(int(c[1]) for c in cells)+inserted-removed==r['outer']
    fronts.append([i,r['columns'],result['points'],result['skin'],result['facets'],result['merged'],
                   n,removed,inserted,sum(int(c[6]) for c in cells),r['outer_bad'],
                   max(float(m['seconds']) for m in current),result['seconds'],int(result['peak'])/2**20])
    print(i,r['case'],r['rejected'],'of',r['tets'],'H9',r['H9'],'CFD',r['steps'],'strict',r['strict'])
table('fronts.csv',fronts)
table('severity.csv',measurements)
table('cycle.csv',[list(totals[0])]+[list(r.values()) for r in totals])
