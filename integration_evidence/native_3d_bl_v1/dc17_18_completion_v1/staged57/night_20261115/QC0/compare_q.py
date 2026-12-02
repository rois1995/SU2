"""QC0: compare replays (core-end bad cells by place, engine quality entry, handover H, closure pass, quality time)."""
import re, sys, runpy
from pathlib import Path
TREE = runpy.run_path(str(Path(__file__).resolve().parent.parent / 'ZR2/G5/build693/S1/trial1/check_timer_tree.py'), run_name='t')
for q in sys.argv[1:]:
    tot_q = tot_j = 0; H = 0; p6 = {}; last = {}; quality = 0; geometry_bad_exit = 0
    for r in range(6):
        out = Path(f'run_{q}/rank_output/1/rank.{r}/stdout').read_text(errors='replace')
        text = re.sub(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<stdout>:', '', out)
        rows = lambda tag: [dict(re.findall(r'(\w+)=([^\s]+)', l)) for l in text.splitlines() if l.startswith(tag)]
        for d in rows('NATIVE3D_LOCAL_PATCH '):
            if d['pass'] == '6':
                for k in ('attempts', 'accepted', 'geometry', 'no_gain', 'capped'): p6[k] = p6.get(k, 0) + int(d[k])
                p6['opt_s_max'] = round(max(p6.get('opt_s_max', 0), float(d['optimizer_seconds'])), 1)
        st = [d for d in rows('NATIVE3D_STAGE ') if d.get('rank') == str(r)]
        qe = next(d for d in st if d['stage'] == 'quality_entry'); tot_q += int(qe['q_bad']); tot_j += int(qe['j_bad'])
        ln = [d for d in rows('NATIVE3D_LENGTH ') if d.get('pass') == 'collapse']
        if ln: H += int(ln[0].get('geometry_bad_cells', 0))
        err = [l for l in Path(f'run_{q}/rank_output/1/rank.{r}/stderr').read_text(errors='replace').splitlines() if 'QC0_PROBE_BAD' in l]
        if err:
            d = dict(re.findall(r'(\w+)=(\d+)', err[-1].split('QC0_PROBE_BAD ')[1]))
            for k in ('border', 'surface', 'interior'): last[k] = last.get(k, 0) + int(d[k])
        for s in TREE['snapshots'](out):
            if s['summary']['root'] == 'remesh' and s['summary']['boundary'] == 'final' and r == 0:
                quality = sum(float(x['exclusive_seconds']) for x in s['rows'] if x['phase'] == 'quality')
    import json
    res = json.loads(Path(f'run_{q}/construction_result.json').read_text())
    print(f"{q}: seconds {res['seconds']:.1f} cells {res['final_cells']} | core-end bad {last} | quality_entry q_bad {tot_q} j_bad {tot_j} | H {H} | engine quality phase {quality:.1f} s | closure pass {p6}")
