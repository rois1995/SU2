"""Reconcile local cavity transactions, accepted steps and the fixed-section control."""
import sys
from pathlib import Path
from collections import Counter
assert __debug__
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'support'))
from measure import read,signed

def totals(data):
    attempts=Counter()
    approved=Counter()
    steps=set()
    for key,owners in sorted(data.items()):
        assert len(owners)==6 and len({r['committed'] for r in owners})==1
        status=owners[0]['committed']
        assert status in (0,1) and status==int(not any(r['residual'] for r in owners))
        k=key[0]
        assert k not in steps
        if status:steps.add(k)
        for t in owners:
            assert 0<=t['residual']<=t['failed']
            assert (t['failed']>t['residual'])==(t['retired']>0)==(t['created']>0)
            assert t['retired']>=t['failed']-t['residual']
            assert k>1 or t['retired']==0
            values={name:t[name] for name in ('failed','residual','retired','created')}
            attempts.update(values)
            if status:approved.update(values)
    return steps,attempts,approved

def check(folder):
    folder=folder.resolve()
    result=signed(folder)
    origin=folder.parent.parent
    regular=signed(origin/'goal_sections1'/folder.name)
    prior=signed(origin/'goal_fans2'/folder.name)
    assert 'BL_STATIONS_INPUT differential_and_wall_equal=1' in result('run.log').read_text().splitlines()
    data={}
    for owner in range(6):
        name=f'growth-1-{owner}.csv'
        fields=lambda d:[r for r in read(d(name)) if r['layer']=='0']
        assert fields(prior)==fields(regular)==fields(result) and fields(result)
        pressure=read(result(f'pressure-{owner}.csv'))
        cells=read(result(f'cavities-{owner}.csv'))
        assert len(pressure)==len(cells)>0
        for p,row in zip(pressure,cells):
            t={k:int(v) for k,v in row.items()}
            key=t['layer'],t['retry']
            assert key==(int(p['layer']),int(p['retry'])) and t['failed']==int(p['violations'])
            owners=data.setdefault(key,[])
            assert len(owners)==owner
            owners.append(t)
    steps,attempts,approved=totals(data)
    shifts=read(result('shifts.csv'))
    assert sorted(steps)==[int(r['layer']) for r in shifts]
    print(folder.name,len(steps),'stations',len(data),'attempts')
    print('including discarded',dict(attempts))
    print('installed',dict(approved))
    print('retiled at',sorted(k for (k,_),block in data.items() if block[0]['committed'] and any(t['retired'] for t in block)))
    same={kind:sum(regular(kind.format(i)).read_bytes()==result(kind.format(i)).read_bytes() for i in range(6))
          for kind in ('growth-1-{}.csv','stops-1-{}.csv')}
    print('station and vote identity against 690197',same)
    if not attempts['failed'] and not any(int(r['adjusted']) for r in shifts):
        assert min(same.values())==6
        assert regular('stopping.csv').read_bytes()==result('stopping.csv').read_bytes()

if __name__=='__main__':
    ok=dict(failed=1,residual=0,retired=3,created=2,committed=1)
    rolled=dict(ok,residual=1,retired=0,created=0,committed=0)
    k,all_attempts,used=totals({(3,0):[rolled]*6,(3,1):[ok]*6})
    assert k=={3} and all_attempts['failed']==12 and used['retired']==18 and used['created']==12
    for name in sys.argv[1:]:check(Path(name))
