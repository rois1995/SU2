"""Measure accepted displacements, residual pressure and coverage against the same cold base."""
from pathlib import Path
from collections import Counter
import csv
import re
import sys
assert __debug__
g=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(g/'engineering'))
from overview import read,verify

def signed(folder):
    proof='verified.sha256' if (folder/'verified.sha256').exists() else 'failed.sha256'
    meta=(g/folder.parent.name/folder.name/proof)
    if meta.exists():assert meta.read_bytes()==(folder/proof).read_bytes()
    receipt=(folder/proof).read_text().splitlines()
    def entry(name):return verify(folder,receipt,name)
    return entry

def measure(folder):
    print(folder.parent.name,folder.name)
    base=signed(folder.parent.parent/'goal_sections1'/folder.name)
    now=signed(folder)
    assert set(now('inputs.sha256').read_text().splitlines())<=set(base('inputs.sha256').read_text().splitlines())
    assert now('triangles.csv').read_bytes()==base('triangles.csv').read_bytes()
    sh=read(now('shifts.csv'))
    assert [int(r['layer']) for r in sh]==list(range(1,len(sh)+1)) and int(sh[0]['adjusted'])==0
    print('layers',len(sh),'shifts',sum(int(r['adjusted']) for r in sh),'maxima',
          [max(float(r[k]) for r in sh) for k in ('max_normal_error','maximum_over_step')])
    fields='violations active movable anchored no_active negative'.split()
    weights=Counter()
    for rank in range(6):
        lines=read(now(f'pressure-{rank}.csv'))
        keys=[(int(r['layer']),int(r['retry'])) for r in lines]
        assert keys==sorted(set(keys))
        if rank==0:rounds=keys
        assert rounds==keys
        for line in lines:
            v,a,m,c,b,n=[int(line[k]) for k in fields]
            assert m+c==a and a+b==v and 0<=n<=v
            weights.update({k:int(line[k]) for k in fields})
    print('exterior tests after solver including retries',len(rounds),[(k,weights[k]) for k in fields])
    candidates=read(now('opening.csv'))
    summary=Counter(candidates=len(candidates))
    for r in candidates:
        k,first,end=(int(r[x]) for x in ('station','first','stopped'))
        reach,cut,w,room,need=(float(r[x]) for x in ('reach','cut','support','room','required'))
        if k:
            assert k>=first>=2 and not end and reach>cut>0 and need<=reach-cut<=room/w
        else:assert reach==cut
        summary.update(stopped=end,short=int(not k and not end),kept=int(bool(k)),delayed=int(k>first))
    record,=re.findall(r'^BL_SUPPORT (.*)$',now('run.log').read_text(),re.M)
    assert {k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',record)}==dict(summary)
    print('openings',dict(summary))
    old,new=(read(d('stopping.csv')) for d in (base,now))
    assert len(new)==len(old)>0 and all(a['crease']==b['crease'] for a,b in zip(old,new))
    delta=Counter((a['reason'],b['reason']) for a,b in zip(old,new))
    print('transitions 1 depth 2 collision 3 layer 4 exterior',sorted(delta.items()))
    target=[float(s['target_T']) for s in csv.DictReader(base('columns.csv').open())]
    assert len(target)==len(old)
    triangles=base('triangles.csv')
    for records in (old,new):
        h=[float(r['depth'])/t for r,t in zip(records,target)]
        assert all(0.<x<=1.+1e-14 for x in h)
        worst=(0.,[])
        count=0
        with triangles.open() as inp:
            for t in csv.reader(inp):
                ids=list(map(int,t))
                local=[h[v] for v in ids]
                jump=max(local)-min(local)
                count+=jump>.5
                if jump>worst[0]:worst=jump,ids
        print('early',sum(r['reason']!='1' for r in records),'below half',sum(y<.5 for y in h),
              'min fraction',min(h),'jump above half',count,'max jump and face',worst)
    print('reached more/equal/less',sorted(Counter((y>x)-(x>y) for x,y in
          ((float(a['depth']),float(b['depth'])) for a,b in zip(old,new))).items()))

if __name__=='__main__':
    assert len(sys.argv)>1
    for name in sys.argv[1:]:measure(Path(name).resolve())
