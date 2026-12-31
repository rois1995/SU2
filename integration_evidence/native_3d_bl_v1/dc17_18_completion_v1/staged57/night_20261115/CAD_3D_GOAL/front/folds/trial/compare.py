"""Check both replays, mapping each changed point back to the original incidences."""
from collections import Counter
import csv
import math
from pathlib import Path
import re
import sys

assert __debug__

def records(path):
    with path.open() as f:
        yield from csv.DictReader(f)

def line(path,prefix):
    matched,=(t for t in (path/'run.log').read_text().splitlines() if t.startswith(prefix+' '))
    return dict(re.findall(r'(\w+)=(\S+)',matched))

def report(path):
    h=line(path,'LAYER_H9')
    assert h['pass']=='1' and h['failed']=='0' and int(h['n'])==sum(1 for _ in (path/'triangles.csv').open())
    assert .9<=float(h['min'])<=float(h['max'])<=1.1
    assert line(path,'LAYER_WALL')['fixed_equal']=='1'
    before=line(path,'NATIVE3D_BL_BOUND')
    after=line(path,'BL_FINAL')
    assert before.keys()==after.keys() and before["cells"]==after["cells"] and before["layers"]==after["layers"]
    assert all(int(after[k])<=int(v) for k,v in before.items())
    peak=sum(int((path/f'peak-{r}.kib').read_text()) for r in range(6))
    print(path,'H9',h['n'],'full, collision, validity, extra',line(path,'BL_COUNTS'),'peak KiB',peak)
    print(path,'bound',before,'after',after,'strict',int(after['rejected'])==0)

def tables(p,mapping,suffix='',stop='-1'):
    cols=[]
    wall={}
    early=Counter()
    for c in records(p/f'columns{suffix}.csv'):
        node=int(c['wall'])
        old=mapping.get(node,node)
        cols.append(old)
        assert old not in wall
        wall[old]=[tuple(float(c[k]) for k in 'xyz'), float(c['h0']), float(c['target_T']), int(c['layers']), float(c['growth'])]
    stops=list(records(p/f'stopping{stop}.csv'))
    assert len(stops)==len(cols)
    for old,b in zip(cols,stops):
        reason=int(b['reason'])
        assert reason in (1,2,3,4)
        depth=float(b['depth'])
        wall[old].extend([reason,depth])
        assert 0<depth and wall[old][2]>0 and wall[old][1]>0 and wall[old][3]>0
        early[reason]+=1
    panels={}
    area=loss=lostarea=0.
    with (p/f'panels{suffix}.csv').open() as f,(p/f'triangles{suffix}.csv').open() as g:
        marker=list(map(int,f))
        for k,r in enumerate(csv.reader(g)):
            row=tuple(cols[int(i)] for i in r)
            i=row.index(min(row))
            key=row[i:]+row[:i]
            assert key not in panels and len(set(key))==3
            panels[key]=marker[k]
            x,y,z=[wall[node][0] for node in key]
            a,b=[[r-s for r,s in zip(v,x)] for v in (y,z)]
            size=math.sqrt(sum((a[j]*b[(j+1)%3]-a[(j+1)%3]*b[j])**2 for j in range(3)))/2
            assert size>0
            area+=size
            for node in key:
                if wall[node][5]>1:
                    lostarea+=size/3
                    loss+=size/3*max(0.,wall[node][2]-wall[node][6])
        assert len(marker)==len(panels)
    fraction={i:w[6]/w[2] for i,w in wall.items()}
    at=min(fraction,key=fraction.get)
    print(p,'points',len(wall),'stops',sorted(early.items()),'under_half',sum(f<.5 for f in fraction.values()),
          'minimum',at,fraction[at],'area',area,'early area',lostarea,'integral',loss)
    return panels,wall

def check(name):
    origin={'m6':'goal_iges6','crm':'goal_crm6'}[name[:-1]]
    e=int(name[-1])
    assert e in (1,2)
    source=Path('..')/origin
    a,b=(Path(f'{name}-{part}') for part in ('control','trial'))
    report(a)
    for stem in ('stops','growth'):
        agree=[(source/f'{stem}-{e}-{r}.csv').read_bytes()==(a/f'{stem}-1-{r}.csv').read_bytes() for r in range(6)]
        print(name,'vs continuous',stem,sum(agree),'/ 6')
    base,control=tables(a,{})
    signature=f'-{e}'
    saved,known=tables(source,{},signature,signature)
    assert base==saved and known.keys()==control.keys()
    for i,c in control.items():
        assert known[i][:3]==c[:3] and known[i][4]==c[4]
    print('different stop or depth vs continuous',sum(v[3:]!=known[i][3:] for i,v in control.items()))
    mapping={}
    refusals=Counter()
    attempts=Counter()
    for rank in range(6):
        for row in records(b/f'motion-{rank}.csv'):
            old=int(row['vertex'])
            assert old in control
            reason=int(row['refusal'])
            if reason==-1:
                attempts[old]+=1
            elif reason:
                refusals[(reason,int(row['line']))]+=1
            else:
                new=int(row['next'])
                assert new not in mapping and new not in control
                mapping[new]=old
    print(name,'attempted',len(attempts),'moved',len(mapping),'refused',sorted(refusals.items()))
    assert len(set(mapping.values()))==len(mapping) and all(v==1 for v in attempts.values())
    if not mapping:
        assert 'WALL_UNCHANGED' in (b/'run.log').read_text()
        return
    assert int(line(b,'WALL_MOVES')['n'])==len(mapping)
    assert line(b,'PREBL_HAUSDORFF_CERT')['verdict']=='PASSED'
    line(b,'CONTACT')
    report(b)
    proposed,trial=tables(b,mapping)
    assert proposed==base and control.keys()==trial.keys()
    changed=set(mapping.values())
    assert {i for i in control if control[i][0]!=trial[i][0]}==changed
    assert all(control[i][4]==trial[i][4] for i in control)
    first=[w[1] for w in trial.values()]
    print('new h0 range',min(first),max(first))
    for label,group in [('moved',changed),('fixed',control.keys()-changed),('below half',[i for i,c in control.items() if c[6]<.5*c[2]])]:
        print(label,len(group),'new h0',sum(control[i][1]!=trial[i][1] for i in group),
              'early before/after',sum(control[i][5]>1 for i in group),sum(trial[i][5]>1 for i in group),
              'layers lost/gained',sum(trial[i][3]<control[i][3] for i in group),sum(trial[i][3]>control[i][3] for i in group))
    low=min(control,key=lambda i:control[i][6]/control[i][2])
    print('original minimum',low,'moved',low in changed,'before',control[low],'after',trial[low])

if __name__=='__main__':
    check(sys.argv[1])
