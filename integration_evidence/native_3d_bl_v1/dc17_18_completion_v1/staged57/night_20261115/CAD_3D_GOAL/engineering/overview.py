"""Cross-check each replay against the solver totals before pooling severity and topology."""
from pathlib import Path
from hashlib import sha256
import csv
import sys
assert __debug__
here=Path(__file__).resolve().parent
origin={'goal_iges2':690113,'goal_crm2':690127,'goal_crm1':690061}
def read(p):
    with p.open(newline='') as inp:return list(csv.DictReader(inp))
def verify(root,items,name):
    f=root/name
    assert sha256(f.read_bytes()).hexdigest()+'  '+name in items, f
    return f

def totals(rows):
    return [sum(int(r[field]) for r in rows) for field in ('cells','q','J','L','shape','any')]

def combine(base,d,solver):
    receipt=(base/'receipt.list').read_text().splitlines()
    manifest=verify(base,receipt,d.name+'/verified.sha256').read_text().splitlines()
    def data(name):
        return read(verify(d,manifest,name+'.csv'))
    comparison=data('comparison')
    for r in comparison:assert (r['reference']==r['obtained'])==bool(int(r['equal']))
    different=sum(r['equal']=='0' for r in comparison)
    assert len(comparison)>0
    yield from summarize(data,solver,not different)
    print(d.name,len(comparison),'digests, different',different)

def summarize(data,solver,matched):
    population=data('population')
    histogram=data('histogram')
    byrole=data('by_role')
    groups=data('regions')
    edges=data('edges')
    unique=data('edge_totals')
    assert all(1<=int(r['k'])<=257 for r in population)
    part=[[],[],[]]
    for r in population: part[max(0,int(r['k'])-255)].append(r)
    zones={'all':population,'BL':part[0],'outer':part[1]+part[2],'transfer':part[1],'exterior':part[2]}
    delta=[]
    for key in ('bl','outer'):
        reference=[int(solver[key+suffix]) for suffix in ('','_q','_J','_L','_shape','_bad')]
        delta.extend(a-b for a,b in zip(totals(zones[key.upper() if key=='bl' else key]),reference))
    matching=matched and not any(delta)
    print(solver['job'],solver['event'],'BL and outer deltas',*delta,'same',int(matching))
    for label,rows in zones.items():
        n,q,j,l,shape,rejected=totals(rows)
        if not rejected:continue
        row,=(r for r in byrole if r['zone']==label and r['longest_role']=='all')
        assert [int(row[k]) for k in ('cells','q','J','L','shape')]==[rejected,q,j,l,shape]
        counts=[]
        for field,size,errors in [('q',7,q),('J',7,j),('L',6,l)]:
            hist=[int(r['cells']) for r in histogram if r['zone']==label and r['metric']==field]
            assert len(hist)==size and sum(hist)==rejected
            rejected_bins=hist[1:] if field=='L' else hist[:-1]
            assert sum(rejected_bins)==errors
            counts.extend(rejected_bins)
        edge,=(r for r in unique if r['zone']==label)
        bands=[int(r['distinct']) for r in edges if r['zone']==label and r['role']=='all']
        assert len(bands)==5 and sum(bands)==int(edge['long'])
        assert sum(bands)<=int(edge['incidences']) and l<=int(edge['incidences'])
        components={r['metric']:int(r['regions']) for r in groups if r['zone']==label}
        assert components['any']<=rejected
        yield [solver['job'],solver['event'],int(matching),label,n,rejected,shape,l,*counts,*bands,
               edge['incidences'],edge['long'],edge['regions'],edge['largest'],
               *[components.get(k,0) for k in ['any','shape','L','L_over_4']],row['q_min'],row['J_min'],row['L_max']]

def headings():
    labels='job event matched zone total rejected shape L'.split()
    labels+=[m+p for m in ['q','J'] for p in ['_0_25','_25_50','_50_75','_75_90','_90_95','_95_100']]
    labels+=[m+p for m in ['L','edge'] for p in ['_18_19','_19_20','_20_25','_25_40','_40_inf']]
    labels+='incidences distinct edge_groups largest_group cell_groups shape_groups L_groups L_4_groups min_q min_J max_L'.split()
    return labels

def main():
    dataset={(int(r['job']),int(r['event'])):r for r in read(here.parent/'paired/current.csv')}
    base=Path(sys.argv[1]).resolve()
    labels=headings()
    output=[]
    records=sorted(base.glob('goal_*-*/verified.sha256'))
    assert {p.parent.name for p in records}=={f'{name}-{k}' for name in origin for k in (1,2)}
    for directory in records:
        d=directory.parent
        name,event=d.name.rsplit('-',1)
        output.extend(combine(base,d,dataset[origin[name],int(event)]))
    assert output and all(len(r)==len(labels) for r in output)
    with (base/'severity.csv').open('w',newline='') as dst:
        writer=csv.writer(dst,lineterminator='\n')
        writer.writerows([labels,*output])

if __name__=='__main__':main()
