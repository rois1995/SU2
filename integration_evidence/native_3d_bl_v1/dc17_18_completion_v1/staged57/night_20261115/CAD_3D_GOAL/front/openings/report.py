"""Reconcile the archived control, trial, previous growth stage and published M6 counts."""
import csv
from pathlib import Path
import re
import subprocess
import sys

assert __debug__
root = Path(sys.argv[1])
previous = root.parent / 'goal_motion10'
live = root.parent / 'goal_iges6'
for folder in (root, previous, live):
    subprocess.run(['sha256sum', '--quiet', '-c', 'receipt.list'], cwd=folder, check=True)


def signature(folder):
    return {f: h for h, f in (r.split('  ') for r in (folder / 'done.sha256').read_text().splitlines())}


def counts(line):
    return {k: int(v) for k, v in re.findall(r'(\w+)=(\d+)(?= |$)', line)}


reference = counts(next(x for x in (live / 'run.log').read_text().splitlines()
                        if x.startswith('NATIVE3D_LOCAL_BL stage=')))
fields = ['cells','layers','rejected','layer_rejected','shape','large','severe','over4']
source = ['final_cells','final_layers','strict_rejected','final_layer_rejected',
          'strict_shape','strict_large','severe_shape','over4']
phases = ['base','frame','growth','transition','H8','merge','rows','cavities','quality','heights']
out = csv.writer(sys.stdout, lineterminator='\n')
out.writerow(['case','mode','attempts','opened','h9','peak_kib',*fields,*[p+'_s' for p in phases]])
for case in ('m6','crm'):
    old = signature(previous / (case+'-trial'))
    for mode in ('control','trial'):
        folder = root / (case+'-'+mode)
        files = signature(folder)
        for f, h in old.items():
            if f.endswith('.csv'):
                assert files[f] == h, (case, f)
        lines = (folder/'run.log').read_text().splitlines()
        def single(tag):
            row, = (counts(s) for s in lines if s.startswith(tag+' '))
            return row
        h9 = single('LAYER_H9')
        assert h9['pass'] and not h9['failed']
        bound = single('NATIVE3D_BL_BOUND')
        final = single('BL_FINAL')
        assert all(final[k] <= bound[k] for k in fields)
        if mode == 'control':
            initial = files, bound, final
            if case == 'm6':
                assert all(final[k] == reference[v] for k, v in zip(fields, source))
        elif case == 'crm':
            assert all(files[k] == initial[0][k] for k in files if k.endswith('.csv'))
            assert (bound, final) == initial[1:]
        costs = {}
        for s in lines:
            m = re.search(r'LAYER_COST stage=(\w+) rank=0 .* sum_kib=(\d+) elapsed=([.0-9e+-]+)', s)
            if m:
                phase, peak, elapsed = m.groups()
                assert phase not in costs
                costs[phase] = float(elapsed)
        assert list(costs) == phases
        durations = [round(costs[p] - costs.get(prev, 0.), 6) for p, prev in zip(phases, [None]+phases)]
        assert min(durations) > 0.
        peaks = sum(int((folder / f'peak-{r}.kib').read_text()) for r in range(6))
        assert peaks >= int(peak)
        with (folder/'passes.csv').open() as f:
            attempts = list(csv.DictReader(f))
        assert int(attempts[-1]['affected']) == 0
        out.writerow([case,mode,len(attempts),attempts[-1]['opened'],h9['n'],peaks,
                      *[final[k] for k in fields],*durations])
