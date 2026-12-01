"""ZR1P A/B: result, handover off-surface faces, q-bad at quality entry, phase seconds (max over ranks)."""
import sys,re,json,collections
from pathlib import Path
STAMP=re.compile(r'\w{3} \w{3} +\d+ \d\d:\d\d:\d\d \d{4}<std(?:out|err)>:')
for run in sys.argv[1:]:
    R=Path(run,'rank_output/1'); res=json.load(open(Path(run,'construction_result.json')))
    phase=collections.defaultdict(list); off=0; qe=[]; rounds=None; opt=[]
    for d in sorted(R.glob('rank.*')):
        t=collections.defaultdict(float); got=False; q=None
        for line in STAMP.sub('\n',(d/'stdout').read_text(errors='replace')).splitlines():
            if line.startswith('NATIVE3D_TIMER ') and 'boundary=final' in line:
                f=dict(kv.split('=',1) for kv in line.split()[1:] if '=' in kv)
                if 'phase' in f and 'exclusive_seconds' in f:
                    try: t[f['phase']]+=float(f['exclusive_seconds'])
                    except ValueError: pass
            if line.startswith('NATIVE3D_LENGTH') and 'pass=collapse' in line and not got:
                off+=int(re.search(r'geometry_bad_cells=(\d+)',line).group(1)); got=True
            if line.startswith('NATIVE3D_STAGE') and 'stage=quality_entry' in line and q is None:
                q=int(re.search(r' q_bad=(\d+)',line).group(1))
            if line.startswith('NATIVE3D_QUALITY '): rounds=re.search(r'round=(\d+)',line).group(1)
            if line.startswith('NATIVE3D_ZR0'): m=re.search(r'opt_ms=(\d+)',line); o=int(m.group(1)) if m else 0
        for k,v in t.items(): phase[k].append(v)
        qe.append(q)
        if 'o' in dir(): pass
    print(Path(run).name, 'accepted',res['accepted'],'seconds',round(res['seconds'],1),'cells',res['final_cells'],'handover_off',off,'q_bad_entry',qe,'last_round',rounds)
    print('   phase max:',{k:round(max(v),1) for k,v in phase.items()})
