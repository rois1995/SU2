"""GEOFIX1: which engine operation removes / makes off-surface faces (NATIVE3D_GEOFIX rows), per phase and rank."""
import re, sys
from collections import Counter, defaultdict
from pathlib import Path

STAMP = re.compile(r'\w{3} \w{3} +\d+ \d\d:\d\d:\d\d \d{4}<std(?:out|err)>:')
PHASE = {'0': 'construction', '1': 'quality'}
run = Path(sys.argv[1])
total = defaultdict(lambda: Counter())
handover = {}
for d in sorted((run / 'rank_output/1').glob('rank.*')):
    text = STAMP.sub('\n', (d / 'stdout').read_text(errors='replace'))
    for line in text.splitlines():
        if line.startswith('NATIVE3D_LENGTH') and 'pass=collapse' in line and d.name not in handover:
            m = re.search(r'geometry_bad_cells=(\d+)', line)
            handover[d.name] = int(m.group(1)) if m else None
        if not line.startswith('NATIVE3D_GEOFIX '):
            continue
        f = dict(kv.split('=', 1) for kv in line.split()[1:] if '=' in kv)
        key = (PHASE.get(f['phase'], f['phase']), f['path'], f['op'], f['ladder'], f['optimized'])
        old, new = int(f['old_bad']), int(f['new_bad'])
        c = total[key]
        c['edits'] += 1
        c['old_bad'] += old
        c['new_bad'] += new
        c['net_removed'] += old - new
        c['fixing_edits'] += new < old
        c['making_edits'] += new > old
print('handover geometry_bad_cells per rank:', handover, 'sum', sum(v or 0 for v in handover.values()))
print(f"{'phase':12s} {'path':5s} {'op':11s} {'ladder':6s} {'opt':3s} {'edits':>6s} {'old_bad':>7s} {'new_bad':>7s} {'net':>5s} {'fix':>5s} {'make':>5s}")
for key, c in sorted(total.items(), key=lambda kv: -kv[1]['net_removed']):
    print(f"{key[0]:12s} {key[1]:5s} {key[2]:11s} {key[3]:6s} {key[4]:3s} {c['edits']:6d} {c['old_bad']:7d} {c['new_bad']:7d} "
          f"{c['net_removed']:5d} {c['fixing_edits']:5d} {c['making_edits']:5d}")
