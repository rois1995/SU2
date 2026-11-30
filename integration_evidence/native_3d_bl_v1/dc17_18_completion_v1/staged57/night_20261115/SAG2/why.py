"""SAG2: why the core refuses its sag (distance) splits. Reads print-only NATIVE3D_SAG_WHY / SAG_SPLIT rows."""
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

STAMP = re.compile(r'\w{3} \w{3} +\d+ \d\d:\d\d:\d\d \d{4}<std(?:out|err)>:')


def fields(line):
    return dict(kv.split('=', 1) for kv in line.split()[1:] if '=' in kv)


rows, unpaired = [], Counter()
for d in sorted(Path(sys.argv[1], 'rank_output/1').glob('rank.*')):
    text = STAMP.sub('', (d / 'stdout').read_text(errors='replace'))
    last_why = None
    for line in text.splitlines():
        if 'NATIVE3D_SAG_WHY' in line:
            last_why = fields(line[line.index('NATIVE3D_SAG_WHY'):])
        elif 'NATIVE3D_SAG_SPLIT' in line:
            f = fields(line[line.index('NATIVE3D_SAG_SPLIT'):])
            if last_why and set(last_why['edge'].split(',')) == set(f['edge'].split(',')):
                last_why['rank'] = d.name
                rows.append(last_why)
            else:
                unpaired[f['result']] += 1
            last_why = None
print(f'distance split refusals with a reason row: {len(rows)}; without: {dict(unpaired)}')
by_site = defaultdict(list)
for r in rows:
    by_site[r['site']].append(r)
for site, rs in sorted(by_site.items(), key=lambda x: -len(x[1])):
    print(f'\n== site={site}: {len(rs)}')
    if site in ('prepare', 'exact'):
        phys = Counter(r['worst_physical'] for r in rs)
        print(' worst child in a cell with the physical face (1) or an inner ring cell (0):', dict(phys))
        print(' flipped children:', Counter(r['flipped'] for r in rs))
        ratio = sorted(float(r['offset']) / float(r['worst_end_h']) for r in rs)
        print(' offset of the new point / height of the old end over the worst child face (min, median, max):',
              f'{ratio[0]:.3g} {ratio[len(ratio) // 2]:.3g} {ratio[-1]:.3g}')
        for r in rs[:12]:
            print('  ', {k: r[k] for k in ('rank', 'edge', 'length', 'ring', 'flipped', 'worst_t', 'worst_end_h',
                                          'worst_physical', 'offset')})
    elif site == 'altitude':
        for r in rs[:12]:
            print('  ', {k: r[k] for k in ('rank', 'edge', 'length', 'first', 'second', 'resolution', 'parent_altitude')})
        pa = sorted(float(r['parent_altitude']) / float(r['resolution']) for r in rs)
        print(' parent face altitude / resolution (min, median, max):', f'{pa[0]:.3g} {pa[len(pa) // 2]:.3g} {pa[-1]:.3g}')
    elif site == 'metric_floor':
        print(' blocker on the surface:', Counter(r['blocker_surface'] for r in rs))
        for r in rs[:12]:
            print('  ', {k: r[k] for k in ('rank', 'edge', 'length', 'blocked', 'floor', 'blocker_surface',
                                          'blocker_dist')})
    else:
        print('  ', rs[:5])
