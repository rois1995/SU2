"""QC2: per replay: seconds, bad cells at the engine quality entry, H, engine quality phase (rank-0 summary), engine
ladder totals, core patch rows (attempts, accepted, optimizer seconds max) and the QC2_MOVES rows (summed)."""
import json, re, runpy, sys
from pathlib import Path
NIGHT = Path(__file__).resolve().parent.parent
TREE = runpy.run_path(str(NIGHT / 'ZR2/G5/build693/S1/trial1/check_timer_tree.py'), run_name='t')
for arg in sys.argv[1:]:
    case = Path(arg)
    res = json.loads((case / 'construction_result.json').read_text())
    q = j = H = 0; quality = 0.0; ladder = {}; patch = {}; moves = {}
    for r in range(6):
        out = (case / f'rank_output/1/rank.{r}/stdout').read_text(errors='replace')
        text = re.sub(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<stdout>:', '', out)
        rows = lambda tag: [dict(re.findall(r'(\w+)=([^\s]+)', l)) for l in text.splitlines() if l.startswith(tag + ' ')]
        qe = next(d for d in rows('NATIVE3D_STAGE') if d.get('rank') == str(r) and d['stage'] == 'quality_entry')
        q += int(qe['q_bad']); j += int(qe['j_bad'])
        ln = [d for d in rows('NATIVE3D_LENGTH') if d.get('pass') == 'collapse']
        if ln: H += int(ln[0].get('geometry_bad_cells', 0))
        for d in rows('NATIVE3D_QUALITY_LADDER'):
            k = ladder.setdefault(d['kind'], {'trials': 0, 'commits': 0, 'q_removed': 0, 'seconds': 0.0})
            for f in ('trials', 'commits', 'q_removed'): k[f] += int(d[f])
            k['seconds'] = round(k['seconds'] + float(d['seconds']), 1)
        for d in rows('NATIVE3D_LOCAL_PATCH'):
            for f in ('attempts', 'accepted'): patch[f] = patch.get(f, 0) + int(d[f])
            patch['opt_s_sum'] = round(patch.get('opt_s_sum', 0) + float(d['optimizer_seconds']), 1)
        err = (case / f'rank_output/1/rank.{r}/stderr').read_text(errors='replace')
        for line in err.splitlines():
            if 'QC2_MOVES' in line:
                d = dict(re.findall(r'(\w+)=([\d.]+)', line.split('QC2_MOVES')[1]))
                for f in ('seeds', 'seeds_fixed', 'tries', 'accepted'): moves[f] = moves.get(f, 0) + int(d[f])
                moves['seconds'] = round(moves.get('seconds', 0) + float(d['seconds']), 1)
        if r == 0:
            for s in TREE['snapshots'](out):
                if s['summary']['root'] == 'remesh' and s['summary']['boundary'] == 'final':
                    quality = sum(float(x['exclusive_seconds']) for x in s['rows'] if x['phase'] == 'quality')
    print(f"{case.name}: {res['seconds']:.1f} s cells {res['final_cells']} | entry q_bad {q} j_bad {j} | H {H} | "
          f"engine quality r0 {quality:.1f} s | ladder {ladder} | core patch {patch} | moves {moves}")
