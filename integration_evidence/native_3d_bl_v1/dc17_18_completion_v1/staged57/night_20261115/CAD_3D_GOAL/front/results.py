"""Reconcile the adaptive sections with the conventional reconstruction from the identical base."""
import csv
import re
import sys
from pathlib import Path
assert __debug__
g=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(g/'engineering'))
from overview import origin, verify, read, combine

def manifest(parent,event):
    receipt=(parent/'receipt.list').read_text().splitlines()
    proof=verify(parent,receipt,event+'/verified.sha256').read_text().splitlines()
    inputs=verify(parent/event,proof,'inputs.sha256').read_text().splitlines()
    return dict(line.split('  ',1)[::-1] for line in proof),set(inputs)

def one(folder,saved,event):
    base,old=manifest(saved,event)
    now,inputs=manifest(folder,event)
    # The conventional arm also compared live column, layer and exterior ledgers.
    assert inputs<=old and all(re.search(r'/((layers|outer-(before|after))-\d+-\d+|columns-\d+)\.csv$',s) for s in old-inputs)
    assert any('/prebl-' in f for f in inputs) and now['triangles.csv']==base['triangles.csv']
    identity=[]
    for stem in ('growth-','stops-'):
        names=sorted(f for f in now if f.startswith(stem))
        assert len(names)==6
        identity.append(sum(now[f]==base[f] for f in names))
    path=folder/event
    proof=(path/'verified.sha256').read_text().splitlines()
    log=verify(path,proof,'run.log').read_text()
    def fields(key):
        row,=re.findall('^'+key+' (.*)$',log,re.M)
        return dict(re.findall(r'(\w+)=(\S+)',row))
    fans=fields('BL_FANS')
    fused=fields('BL_MERGE')
    heights=fields('LAYER_H9')
    assert heights['pass']=='1' and heights['failed']=='0'
    assert fields('BL_FINAL')['unmeasured']=='0'
    rays=read(verify(path,proof,'rays.csv'))
    born=sum(int(r['lines_born']) for r in rays)
    assert all(int(r['reversed'])==0 and int(r['k'])>1 and float(r['min_chord_ratio'])>=.5 for r in rays)
    error=max((float(r['max_axial_error_h']) for r in rays),default=0.)
    coverage=read(verify(path,proof,'coverage.csv'))
    wall,=(r for r in coverage if r['cause']==r['patch']=='all')
    n=int(wall['vertices'])
    assert int(heights['n'])==int(wall['faces'])
    assert n+born==int(fans['front'])==int(fused['points'])+int(fused['skin'])
    assert int(fans['facets'])==2*int(fused['points'])+int(fused['facets'])
    timing={}
    for stage,total,value in re.findall(r'^LAYER_COST stage=(\w+) rank=0 peak_kib=\d+ sum_kib=(\d+) elapsed=(\S+)',log,re.M):
        assert stage not in timing
        timing[stage]=float(value)
    costs=[round(timing[b]-timing[a],3) for a,b in [('frame','growth'),('growth','transition'),
           ('transition','H8_pass'),('H8_pass','ends'),('ends','H8'),('H8','rows')]]
    peak=sum(int(verify(path,proof,f'peak-{r}.kib').read_text()) for r in range(6))
    assert min(costs)>=0 and peak>=int(total)
    print(event,'same motion and votes',*identity,'of 6, stations unchanged',now['stopping.csv']==base['stopping.csv'])
    return [event,*identity,int(now['stopping.csv']==base['stopping.csv']),n,heights['n'],born,fans['strips'],
            fans['caps'],fused['points'],fused['skin'],fused['facets'],error,wall['min'],wall['below50'],
            *costs,round(peak/1024,3)]

def main(folder):
    saved=g/'goal_sections1'
    pinned=(saved/'checked.sha256').read_text().splitlines()
    verify(g,pinned,'engineering/overview.py')
    verify(g,pinned,'goal_sections1/receipt.list')
    fields=verify(g,pinned,'goal_sections1/severity.csv').read_text().splitlines()[0].split(',')
    dataset={(int(r['job']),int(r['event'])):r for r in read(verify(g,pinned,'paired/current.csv'))}
    events=sorted(d.parent.name for d in folder.glob('goal_*-*/verified.sha256'))
    failed=sorted(d.parent.name for d in folder.glob('goal_*-*/failed.sha256'))
    expected={f'{name}-{k}' for name in ('goal_crm2','goal_iges2') for k in (1,2)}
    assert set(events).isdisjoint(failed) and set(events+failed)<=expected and events
    print('failures',failed,'missing',sorted(expected-set(events+failed)))
    fronts=['case growth_equal stops_equal same_counts_and_depth wall faces born strips caps merged skin facets axial_error_over_h min_depth below_half growth_s transition_s H8_pass_s merge_s rest_H8_s rows_s peak_MiB'.split()]
    results=[fields]
    for event in events:
        name,k=event.rsplit('-',1)
        fronts.append(one(folder,saved,event))
        results.extend(combine(folder,folder/event,dataset[origin[name],int(k)]))
    for name,rows in [('severity',results),('fronts',fronts)]:
        assert all(len(r)==len(rows[0]) for r in rows)
        with (folder/(name+'.csv')).open('w',newline='') as dest:
            csv.writer(dest,lineterminator='\n').writerows(rows)
    return 0 if set(events)==expected else 1

if __name__=='__main__':sys.exit(main(Path(sys.argv[1]).resolve()))
