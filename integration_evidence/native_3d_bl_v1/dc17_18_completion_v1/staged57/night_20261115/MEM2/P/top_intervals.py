#!/usr/bin/env python3
"""MEM2-P: per rank, the largest interval peaks (level-2 probe rows: peak_rss of a row = peak since the previous row),
labelled 'previous site -> site'. Usage: top_intervals.py <run> [count]"""
import re, sys
from pathlib import Path
MIB = 1 << 20
run, count = Path(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 6
job = {}
for rank in range(6):
    rows = []
    for path in sorted(run.glob(f'rank_output/*/rank.{rank}/stderr')):
        for line in path.read_text(errors='replace').splitlines():
            if 'NATIVE3D_MEM1 ' in line:
                rows.append(dict(re.findall(r'(\w+)=(\S+)', line.split('NATIVE3D_MEM1 ', 1)[1])))
    rows.sort(key=lambda f: int(f['seq']))
    best = {}
    for prev, row in zip(rows, rows[1:]):
        label = f"{prev['site']} -> {row['site']}"
        best[label] = max(best.get(label, 0), int(row['peak_rss']))
    top = sorted(best.items(), key=lambda kv: -kv[1])[:count]
    print(f'rank {rank}: ' + '; '.join(f'{k} {v // MIB}' for k, v in top))
    for k, v in best.items():
        job.setdefault(k, [0] * 6)[rank] = v
print('job: per-rank max over all intervals sum =', sum(max(v[r] for v in job.values()) for r in range(6)) // MIB, 'MiB')
