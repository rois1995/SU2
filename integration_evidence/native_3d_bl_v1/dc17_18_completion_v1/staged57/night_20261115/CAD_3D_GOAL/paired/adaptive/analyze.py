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
fronts=[['event','columns','extra_sites','skin','facets','merged','cavities','old','new','h8_bad','final_outer_bad',
         'reconnection_s','audit_s','audit_peak_MiB','actual_bl_pts','actual_outer_pts','estimated_bl_pts','stellar_points']]
edits=tagged('NATIVE3D_BL_EXTERIOR')
points=tagged('BL15C_C3_REAL')
layer=[m for m in tagged('NATIVE3D_LOCAL_BL') if 'stage' in m]
assert len(edits)==12 and len(points)==len(layer)==2
for i,r in enumerate(totals,1):
    assert r['returned'] and r['event']==i and r['wall']==r['H9']
    d=root/f'quality-{i}'
    def lines(name):
        return list(csv.reader(verify(root,items,name).read_text().splitlines()))
    compared=[['solver','stage','equal','reference','obtained']]
    first=0
    for rank in range(6):
        census=f'census-{i}-{rank}.csv'
        counts={int(x[0]):list(map(int,x[1:7])) for x in lines(census)}
        layers=f'layers-{i}-{rank}.csv'
        outer=f'outer-after-{i}-{rank}.csv'
        changes={int(k):list(map(int,row)) for k,*row in lines(layers)}
        if 1 in changes:first+=changes[1][0]
        expected={k:[a[j]-a[6+j]+a[12+j] for j in range(6)] for k,a in changes.items()}
        measured={k:v for k,v in counts.items() if k<256}
        if 'final_cells' in layer[i-1]:
            # Match prebinding ledgers exactly and verify the row population again after motion.
            unbound=f'unbound-{i}-{rank}.csv'
            pre={int(k):list(map(int,row)) for k,*row in lines(unbound)}
            assert pre==expected and {k:v[0] for k,v in pre.items()}=={k:v[0] for k,v in measured.items()}
            census=unbound
            measured=pre
        exterior=lines(outer)[-1]
        assert exterior[0]=='total'
        for name,x,y in [(layers,sorted(expected.items()),sorted(measured.items())),
                          (outer,list(map(int,exterior[1:7])),[sum(v[j] for k,v in counts.items() if k>=256) for j in range(6)])]:
            a,b=(sha256(str(v).encode('ascii')).hexdigest() for v in (x,y))
            compared.append([name,census if name==layers else f'census-{i}-{rank}.csv',int(a==b),a,b])
    table(d.name+'/comparison.csv',compared)
    audit=verify(root,items,d.name+'/analysis.sha256').read_text().splitlines()
    audit.append(sha256((d/'comparison.csv').read_bytes()).hexdigest()+'  comparison.csv')
    manifest=proof/d.name/'verified.sha256'
    manifest.parent.mkdir(exist_ok=True)
    manifest.write_text('\n'.join(audit)+'\n')
    evidence.append(sha256(manifest.read_bytes()).hexdigest()+'  '+d.name+'/verified.sha256')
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
    actual=int(points[i-1]['glob_bl'])
    estimate=int(layer[i-1]['exact_bl_pts'])
    # Each first-row interior apex replaces one tetrahedron by four.
    stellar=int(result['stars']) if 'stars' in result else actual-estimate
    assert first==3*(r['wall']+stellar) and stellar>=0, (first,r['wall'],stellar)
    if 'stars' in result:
        assert actual==estimate, (actual,estimate)
        start=tagged('NATIVE3D_BL_BOUND')[i-1]
        motion=tagged('NATIVE3D_BL_QUALITY')[i-1]
        assert int(start['cells'])==r['tets'] and int(start['layers'])==r['bl']
        for before,after in [('rejected','strict_rejected'),('shape','strict_shape'),('large','strict_large'),
                             ('severe','severe_shape'),('over4','over4'),('layer_rejected','final_layer_rejected')]:
            r['bound_'+before]=int(start[before])
            r['final_'+before]=int(layer[i-1][after])
            assert r['bound_'+before]>=r['final_'+before]
        assert int(event[0][measurements[0].index('L_40_inf')])==r['final_over4']
        r.update(moved=int(motion['moved']),quality_s=motion['seconds'])
    fronts.append([i,r['columns'],result['points'],result['skin'],result['facets'],result['merged'],
                   n,removed,inserted,sum(int(c[6]) for c in cells),r['outer_bad'],
                   max(float(m['seconds']) for m in current),result['seconds'],int(result['peak'])/2**20,
                   actual,points[i-1]['glob_outer'],estimate,stellar])
    print(i,r['case'],r['rejected'],'of',r['tets'],'H9',r['H9'],'CFD',r['steps'],'strict',r['strict'])
table('fronts.csv',fronts)
table('severity.csv',measurements)
table('cycle.csv',[list(totals[0])]+[list(r.values()) for r in totals])
