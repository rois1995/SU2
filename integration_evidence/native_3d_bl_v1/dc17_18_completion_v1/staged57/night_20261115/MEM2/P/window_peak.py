#!/usr/bin/env python3
"""MEM2: job sum over ranks of the largest level-2 interval peak inside the window run_after_engine -> run_slices,
the resident size at run_after_engine, and the largest window interval per rank. Usage: window_peak.py <run>..."""
import re, sys
from pathlib import Path
MIB = 1 << 20
for run in map(Path, sys.argv[1:]):
    peak = cur = 0; where = []
    for rank in range(6):
        rows = []
        for path in run.glob(f'rank_output/*/rank.{rank}/stderr'):
            for line in path.read_text(errors='replace').splitlines():
                if 'NATIVE3D_MEM1 ' in line:
                    rows.append(dict(re.findall(r'(\w+)=(\S+)', line.split('NATIVE3D_MEM1 ', 1)[1])))
        rows.sort(key=lambda f: int(f['seq']))
        start = max(i for i, f in enumerate(rows) if f['site'] == 'run_after_engine')
        end = max(i for i, f in enumerate(rows) if f['site'] == 'run_slices')
        window = rows[start + 1:end + 1]
        best = max(window, key=lambda f: int(f['peak_rss']))
        peak += int(best['peak_rss']); cur += int(rows[start]['cur_rss'])
        where.append(f"{int(best['peak_rss']) // MIB}@{best['site']}")
    print(f'{run.name}: window job peak {peak // MIB} MiB, resident at run_after_engine {cur // MIB} MiB; ' + ' '.join(where))
