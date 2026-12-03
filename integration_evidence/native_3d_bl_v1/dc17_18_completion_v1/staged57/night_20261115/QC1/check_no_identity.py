"""QC1 gate 5.3 (QC1_PLAN.md): identity of the surface-enabled multi-rank paths that QC1 must not change.

Three pairs of the frozen G5 event-1 replay (run_replay.py --patch-no: the ZR2 G5 run.cfg plus
`ADAP_NATIVE_LOCAL_PATCH= NO`, which ZR2 2.3 inserts for every historical S control), each once with the build-695 test
driver (CO2, archived copy) and once with the build-696 test driver (QC1 build tree):
  NO   ordinary S with the explicit NO (PC1 reference path);
  WOFF the witness-off control: SU2_NATIVE_CONFORMING_WITNESS=0 (ZR2 2.3 inserts NO);
  PRB2, PRB3, PRB4  the lab probe controls SU2_NATIVE_FP3_PROBE=2, 3, 4 (each has its own historical S reference; a
       probe also disables patches; ZR2 2.3 inserts NO).
Gate for each pair:
both accepted, the same output mesh bytes (frozen_geometry_accepted.su2 and its .native_ref when present), every rank
row identical under CO1's strict comparator (compare_rows_strict.py), and no QC1 row in either run (no
NATIVE3D_LOCAL_PATCH, NATIVE3D_LOCAL_FOCUS row). Resumable: a finished replay folder is reused after its checks.
Output: controls/build696/no_identity.json (all three pairs).

Usage: check_no_identity.py 696 | --self-check
"""
from argparse import ArgumentParser
import hashlib
import json
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
LABEL = 696
A_DRIVER = HERE.parents[5] / 'integration_evidence/build-integrated-v2/compile-tmp/zr_drv/test_driver_co2'
CO2_RECEIPT = NIGHT / 'CO2/build695/build_status.json'
OUTPUTS = ('frozen_geometry_accepted.su2', 'frozen_geometry_accepted.su2.native_ref')
NO_LINE = 'ADAP_NATIVE_LOCAL_PATCH= NO'
QC1_ROWS = re.compile(r'NATIVE3D_LOCAL_(?:PATCH|FOCUS) ')
PAIRS = {'NO': (), 'WOFF': ('SU2_NATIVE_CONFORMING_WITNESS=0',), 'PRB2': ('SU2_NATIVE_FP3_PROBE=2',),
         'PRB3': ('SU2_NATIVE_FP3_PROBE=3',), 'PRB4': ('SU2_NATIVE_FP3_PROBE=4',)}


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def load(name, path):
    spec = spec_from_file_location(name, path)
    module = module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


def drivers():
    """A = the archived build-695 test driver (its sha is the CO2 build-695 receipt's); B = the build-696 test driver as
    the QC1 build module authenticates it."""
    co2 = json.loads(CO2_RECEIPT.read_text())
    assert co2['passed'] and co2['build'] == 695 and sha(A_DRIVER) == co2['test_binary_sha256'], A_DRIVER
    sys.path.insert(0, str(HERE))
    import build_fp3
    receipt = build_fp3.verify_build(LABEL)
    b_driver = Path(receipt['test_binary'])
    assert sha(b_driver) == receipt['test_binary_sha256'], b_driver
    return {'A': (A_DRIVER, co2['test_binary_sha256']), 'B': (b_driver, receipt['test_binary_sha256'])}


def replay(label, driver, extra_env):
    case = HERE / f'run_{label}'
    if not (case / 'construction_result.json').is_file():
        assert not case.exists(), f'{case} exists without a result; inspect it before a new launch'
        subprocess.run([sys.executable, '-B', str(HERE / 'run_replay.py'), label, '--no-perf', '--patch-no',
                        '--driver', str(driver), *(word for item in extra_env for word in ('--env', item))],
                       check=True, cwd=HERE)
    launch = json.loads((case / 'launch.json').read_text())
    assert launch.get('extra_env', {}) == dict(item.split('=', 1) for item in extra_env), case
    return case


def check_case(case, driver_sha):
    launch = json.loads((case / 'launch.json').read_text())
    assert launch['driver_sha256'] == driver_sha and launch.get('returncode') == 0, case
    lines = (case / 'run.cfg').read_text().splitlines()
    assert sum(line.strip() == NO_LINE for line in lines) == 1 and lines[-1].strip() == NO_LINE, case
    result = json.loads((case / 'construction_result.json').read_text())
    assert result['accepted'], case
    # (Codex QC1 pass 3, blocker 6) The output mesh must exist, and every input of the case keeps its sealed digest.
    assert (case / OUTPUTS[0]).is_file(), case
    for name, digest in launch['inputs'].items():
        assert sha(case / name) == digest, (case, name)
    qc1 = [str(path) for path in sorted(case.glob('rank_output/*/rank.*/stdout'))
           if QC1_ROWS.search(path.read_text(errors='replace'))]
    return {'case': str(case), 'driver_sha256': launch['driver_sha256'], 'inputs': launch['inputs'],
            'accepted': result['accepted'], 'seconds': result['seconds'],
            'final_cells': result['final_cells'], 'outputs': {name: sha(case / name) for name in OUTPUTS
                                                              if (case / name).is_file()},
            'patch_or_focus_rows': qc1, 'launch_sha256': sha(case / 'launch.json')}


def compare(name, first, second, compare_rows):
    a, b = check_case(*first), check_case(*second)
    rows = compare_rows.compare_streams(f'{name}, build 695 vs 696', compare_rows.rank_streams(first[0]),
                                        compare_rows.rank_streams(second[0]))
    record = {'A': a, 'B': b, 'rows': {key: rows.get(key) for key in ('identical', 'first_difference', 'differences')},
              'same_outputs': OUTPUTS[0] in a['outputs'] and a['outputs'] == b['outputs'] and a['inputs'] == b['inputs'],
              'no_patch_rows': not a['patch_or_focus_rows'] and not b['patch_or_focus_rows']}
    record['passed'] = bool(record['rows']['identical'] and record['same_outputs'] and record['no_patch_rows'])
    return record


def main():
    compare_rows = load('qc1_compare_rows_strict', HERE / 'compare_rows_strict.py')
    paths = drivers()
    record = {'build': LABEL, 'gate': 'QC1_PLAN.md 5.3 identity of the unchanged surface-enabled paths', 'pairs': {}}
    for name, extra in PAIRS.items():
        first = (replay(f'{name}695', paths['A'][0], extra), paths['A'][1])
        second = (replay(f'{name}696', paths['B'][0], extra), paths['B'][1])
        record['pairs'][name] = {'env': list(extra), **compare(name, first, second, compare_rows)}
        print(f"{name}: {'passed' if record['pairs'][name]['passed'] else 'FAILED'}", flush=True)
    record['passed'] = all(pair['passed'] for pair in record['pairs'].values())
    out = HERE / f'controls/build{LABEL}/no_identity.json'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
    print(f"QC1 unchanged-path identity {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
    return record['passed']


def self_check():
    """Dry: the comparator on two committed replays of one driver (QC2 A/B runs FAB2B and FAB3B: identical rows and
    mesh) and of two behaviours (FAB4A vs FAB2B: different), the QC1-row detector, and the case checks."""
    compare_rows = load('qc1_compare_rows_strict', HERE / 'compare_rows_strict.py')
    q = NIGHT / 'QC2'
    same = compare_rows.compare_streams('FAB2B vs FAB3B', compare_rows.rank_streams(q / 'run_FAB2B'),
                                        compare_rows.rank_streams(q / 'run_FAB3B'))
    other = compare_rows.compare_streams('FAB4A vs FAB2B', compare_rows.rank_streams(q / 'run_FAB4A'),
                                         compare_rows.rank_streams(q / 'run_FAB2B'))
    assert same['identical'] and not other['identical'], (same.get('first_difference'), other.get('first_difference'))
    assert sha(q / 'run_FAB2B' / OUTPUTS[0]) == sha(q / 'run_FAB3B' / OUTPUTS[0]) != sha(q / 'run_FAB4A' / OUTPUTS[0])
    assert QC1_ROWS.search((q / 'run_FAB2B/rank_output/1/rank.0/stdout').read_text(errors='replace'))
    for case in ('run_FAB2B', 'run_FAB4A'):
        launch = json.loads((q / case / 'launch.json').read_text())
        assert all(sha(q / case / name) == digest for name, digest in launch['inputs'].items()), case
    print('QC1 identity self-check: comparator identical on FAB2B/FAB3B, different on FAB4A/FAB2B; output meshes '
          f'agree; the QC1-row detector finds the patch rows; sealed inputs hold; {len(PAIRS)} pairs: {sorted(PAIRS)}.')
    return True

if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int, nargs='?')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        raise SystemExit(not self_check())
    assert args.label == LABEL, f'QC1 checks build{LABEL}'
    raise SystemExit(not main())
