"""Cross-check each event of the live solver against its own final quality census."""
import csv
from pathlib import Path
import sys
import re
assert __debug__
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from hashlib import sha256
from engineering.overview import combine as compare_counts,verify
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
reference=Path(__file__).resolve().parents[2]/'goal_sections1'
schema=verify(reference.parent,(reference/'checked.sha256').read_text().splitlines(),'goal_sections1/severity.csv')
measurements=[schema.read_text().splitlines()[0].split(',')]
proof=root/'counts'
proof.mkdir(exist_ok=True)
evidence=[]
fronts=[['event','columns','extra_sites','skin','facets','merged','cavities','old','new','h8_bad','final_outer_bad','join_s','audit_s','audit_peak_MiB']]
edits=tagged('NATIVE3D_BL_EXTERIOR')
assert len(edits)==12
for i,r in enumerate(totals,1):
    assert r['returned'] and r['event']==i and r['wall']==r['H9']
    d=root/f'quality-{i}'
    def lines(name):
        return list(csv.reader(verify(root,items,name).read_text().splitlines()))
    compared=[['solver','stage','equal','reference','obtained']]
    for rank in range(6):
        census=f'census-{i}-{rank}.csv'
        totals={int(x[0]):list(map(int,x[1:7])) for x in lines(census)}
        layers=f'layers-{i}-{rank}.csv'
        outer=f'outer-after-{i}-{rank}.csv'
        changes={int(k):list(map(int,row)) for k,*row in lines(layers)}
        expected={k:[a[j]-a[6+j]+a[12+j] for j in range(6)] for k,a in changes.items()}
        measured={k:v for k,v in totals.items() if k<256}
        exterior=lines(outer)[-1]
        assert exterior[0]=='total'
        for name,x,y in [(layers,sorted(expected.items()),sorted(measured.items())),
                          (outer,list(map(int,exterior[1:7])),[sum(v[j] for k,v in totals.items() if k>=256) for j in range(6)])]:
            a,b=(sha256(str(v).encode('ascii')).hexdigest() for v in (x,y))
            compared.append([name,census,int(a==b),a,b])
    table(d.name+'/comparison.csv',compared)
    audit=verify(root,items,d.name+'/analysis.sha256').read_text().splitlines()
    audit.append(sha256((d/'comparison.csv').read_bytes()).hexdigest()+'  comparison.csv')
    (d/'verified.sha256').write_text('\n'.join(audit)+'\n')
    evidence.append(sha256((d/'verified.sha256').read_bytes()).hexdigest()+'  '+d.name+'/verified.sha256')
    (proof/'receipt.list').write_text('\n'.join(evidence)+'\n')
    event=list(compare_counts(proof,d,r))
    assert event and all(m[2] and len(m)==len(measurements[0]) for m in event)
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
