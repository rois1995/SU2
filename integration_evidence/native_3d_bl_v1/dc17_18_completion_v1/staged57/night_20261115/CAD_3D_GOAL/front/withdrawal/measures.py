"""Reconcile per-owner motion records, H9 and RSS after the completed paired growth runs."""
import csv
from pathlib import Path
import re
import subprocess
import sys

assert __debug__
root=Path(sys.argv[1])
subprocess.run(['sha256sum','--quiet','-c','receipt.list'],cwd=root,check=True)
out=csv.writer(sys.stdout,lineterminator='\n')
out.writerow(('case','mode','h9','thickness','validity','collision','forced','votes','unresolved','held_wall',
              'held_outer','extra','emitted','base_s','frame_s','growth_s','H9_s','peak_kib'))
for case in ('m6','crm'):
    for mode in ('control','trial'):
        p=root/(case+'-'+mode)
        lines=(p/'run.log').read_text()
        stopped=[]
        owner=set()
        inputs=[]
        for r in range(6):
            with (p/f'stops-1-{r}.csv').open() as f:
                local,global_ids=set(),set()
                for row in csv.DictReader(f):
                    key=(row['layer'],row['retry'],row['id'])
                    assert row['reason'] in ('L','G')
                    (local if row['reason']=='L' else global_ids).add(key)
                stopped.append(global_ids)
                owner.update(local)
            def history(folder):
                with (folder/f'growth-1-{r}.csv').open() as f:
                    return [row for row in csv.DictReader(f) if row['field']!='normal']
            x=history(p)
            if case=='m6' and mode=='control':
                assert x==history(root.parent/'goal_iges5')
            inputs.append([a for a in x if a['layer']=='0'])
        assert all(g==owner for g in stopped) and len({k[2] for k in owner})==len(owner)
        a,b,c,d,=map(int,re.search(r'BL_COUNTS validity=(\d+) collision=(\d+) full=(\d+) extra=(\d+)',lines).groups())
        h9,ncells=map(int,re.search(r'LAYER_H9 pass=1 n=(\d+) failed=0 .* emitted=(\d+)',lines).groups())
        assert a>=len(owner) and a+b+c==int(inputs[0][0]['n'])
        if mode=='control':
            initial,faces=inputs,h9
        else:
            assert inputs==initial and h9==faces
        votes=re.findall(r'^BL_VOTE layer=(\d+) retry=(\d+) before=(\d+) left=(\d+) stopped=(\d+)',lines,re.M)
        accepted={(k,i):int(n) for k,i,n in re.findall(r'^BL_HOLD layer=(\d+) retry=(\d+) changed=(\d+)',lines,re.M)}
        unsolved=sum(int(l)>0 for _,_,_,l,_ in votes)
        if mode=='trial':
            assert len(votes)==unsolved+len(accepted)
            assert all((int(l)>0)==((k,i) not in accepted) for k,i,_,l,_ in votes)
        wall=sum(int(n) for *_,n in votes)
        assert wall<=len(owner) and wall<=sum(accepted.values())
        times={name:float(t) for name,t in re.findall(r'LAYER_COST stage=(\w+) rank=0 .* elapsed=([.0-9e+-]+)',lines)}
        total=0.
        durations=[]
        for tag in ('base','frame','growth','heights'):
            durations.append(round(times[tag]-total,5))
            total=times[tag]
        peaks=[int((p/f'peak-{r}.kib').read_text()) for r in range(6)]
        assert min(durations)>0 and min(peaks)>0
        out.writerow([case,mode,h9,c,a,b,len(owner),len(votes),unsolved,wall,sum(accepted.values())-wall,d,ncells,
                      *durations,sum(peaks)])
