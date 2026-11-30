"""TAIL1: quality-step tail of one replay rank: stage debt sequence, hand-off rows, ladder before/after census N. Read-only."""
import re, sys
from pathlib import Path
STAMP = re.compile(r'\w{3} \w{3} +\d+ \d\d:\d\d:\d\d \d{4}<std(?:out|err)>:')
path, rank, split = sys.argv[1], sys.argv[2], int(sys.argv[3])
text = STAMP.sub('', Path(path, f'rank_output/1/rank.{rank}/stdout').read_text(errors='replace'))
agg = {}
for m in re.finditer(r'NATIVE3D_QUALITY_LADDER rank=\d+ census=(\d+) kind=(\d) trials=(\d+) certified=\d+ commits=(\d+) optimizer_work=\d+ seconds=(\S+) .*?rejected=([\d,]+)', text):
    a = agg.setdefault(('before' if int(m[1]) <= split else 'tail', m[2]), [0, 0, 0.0, [0] * 8])
    a[0] += int(m[3]); a[1] += int(m[4]); a[2] += float(m[5])
    for i, v in enumerate(m[6].split(',')): a[3][i] += int(v)
for k in sorted(agg):
    a = agg[k]; print(k, 'trials', a[0], 'commits', a[1], f'seconds {a[2]:.1f}', 'rejected(geometry,height,shape,progress,measure,c5,c6,other)', a[3])
for l in text.splitlines():
    if 'NATIVE3D_QUALITY_STALL_HANDOFF' in l: print(l)
prev = None
for m in re.finditer(r'NATIVE3D_STAGE rank=\d+ stage=(\w+) .*?q_bad=(\d+).*?geometry_bad=(\d+)', text):
    if m[1] in ('window', 'quality_entry', 'quality_exit', 'construction_entry', 'split_surface_exit', 'exit'):
        cur = (m[1], m[3], m[2])
        print(' '.join(cur)) if cur != prev else None
        prev = cur
