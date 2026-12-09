#!/usr/bin/env python3
"""MEM2-P: the probe rows of every rank from the site run_after_engine to run_finalize (level 2: peak_rss is the peak
of the interval that ends at the row). Prints one table per rank (MiB) and, per site, the job sum of the interval peaks
and the rise of each interval above the resident size at its start.
Usage: tail_sites.py <run folder> [<run folder> ...]"""
import re
import sys
from pathlib import Path

MIB = 1 << 20


def rows(run, rank):
    out = []
    for path in sorted(Path(run, 'rank_output').glob(f'*/rank.{rank}/stderr')):
        for line in path.read_text(errors='replace').splitlines():
            if 'NATIVE3D_MEM1 ' not in line:
                continue
            fields = dict(re.findall(r'(\w+)=(\S+)', line.split('NATIVE3D_MEM1 ', 1)[1]))
            out.append(fields)
    out.sort(key=lambda f: int(f['seq']))
    start = max((i for i, f in enumerate(out) if f['site'] == 'run_after_engine'), default=None)
    return out[start:] if start is not None else []


def main():
    for run in sys.argv[1:]:
        print(f'== {run}')
        job = {}
        for rank in range(6):
            tail = rows(run, rank)
            print(f'-- rank {rank}')
            previous = None
            for f in tail:
                cur, peak = int(f['cur_rss']) // MIB, int(f['peak_rss']) // MIB
                rise = peak - previous if previous is not None else 0
                extra = ' '.join(f'{k}={int(v) // MIB if k.endswith(("bytes", "model", "real", "wire")) or k.startswith("heap") else v}'
                                 for k, v in f.items()
                                 if k not in ('rank', 'seq', 't', 'site', 'level', 'cur_rss', 'peak_rss', 'heap_arena',
                                              'heap_free') and not k.startswith('working') and
                                 not k.startswith(('imported', 'migrated', 'stage_source')))
                print(f'  {f["seq"]:>4} {f["site"]:<28} cur={cur:>5} peak={peak:>5} rise={rise:>5} {extra}')
                key = f['site']
                job.setdefault(key, [0] * 6)
                job[key][rank] = max(job[key][rank], peak)
                previous = cur
        print('-- job sum of interval peaks per site (MiB), ranks 0..5')
        for site, peaks in job.items():
            print(f'  {site:<28} sum={sum(peaks):>6} {peaks}')


if __name__ == '__main__':
    main()
