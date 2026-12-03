"""QC2: read-only study of the bad cells the engine receives. Per replay: the engine's census-0 location rows (surface /
interior, feature, short edges, q/J miss histograms, geometry excess), the ladder refusal reasons per rung, and per rank
the engine quality work (busy seconds, commits) and the core-end bad cells."""
import re, sys, collections
from pathlib import Path
REJ = ('geometry', 'height', 'shape', 'progress', 'measurement', 'r5', 'r6', 'other')
def rows(text, tag):
    return [dict(re.findall(r'(\w+)=([^\s]+)', l)) for l in text.splitlines() if l.startswith(tag + ' ')]
for arg in sys.argv[1:]:
    case = Path(arg); loc = collections.Counter(); hist = {}; rej = {k: collections.Counter() for k in '012'}
    print(f'== {case.name}')
    for r in range(6):
        text = re.sub(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<stdout>:', '', (case / f'rank_output/1/rank.{r}/stdout').read_text(errors='replace'))
        l0 = rows(text, 'NATIVE3D_QUALITY_LOCATION')[0]
        for k in ('q_surface', 'q_interior', 'j_surface', 'j_interior', 'q_feature', 'bad_union', 'short09', 'short05'):
            loc[k] += int(l0[k])
        for k in ('q_miss_hist', 'j_miss_hist', 'geometry_excess_hist'):
            v = [int(x) for x in l0[k].split(',')]
            hist[k] = [a + b for a, b in zip(hist.get(k, [0] * len(v)), v)]
        for d in rows(text, 'NATIVE3D_QUALITY_LADDER'):
            for name, n in zip(REJ, d['rejected'].split(',')): rej[d['kind']][name] += int(n)
        q = rows(text, 'NATIVE3D_QUALITY')
        busy = sum(float(d['busy_seconds']) for d in q); commits = q[-1]['commits_total']
        core = [d for d in rows(text, 'NATIVE3D_LOCAL_CORE')]
        bad_core = core[-1].get('bad_out') if core else '?'
        caps = core[-1].get('four_surface_cells') if core else '?'
        print(f'  rank {r}: core-end bad {bad_core} four-surface cells {caps} | engine census0 bad {l0["bad_union"]} '
              f'(q_surf {l0["q_surface"]} q_int {l0["q_interior"]}) busy {busy:.1f} s commits {commits}')
    print('  location:', dict(loc)); print('  hist (bins):', hist)
    for k in '012': print(f'  ladder {k} refusals:', {a: b for a, b in rej[k].items() if b})
