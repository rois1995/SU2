"""QC1 gate 5.3 (QC1_PLAN.md): identity of the serial patch-enabled path.

The serial ZR1 patch fixtures P1-P4 and P6 (`[NativeLocalPatch3D]`, one process each, selected by test name) run with
the archived build-695 test driver and with the build-696 test driver. Gate: every run passes (exit 0, "All tests
passed") and the `ZR1_FIXTURE` lines of each fixture are identical for the two drivers, with the one clock field
(`optimizer_seconds`) masked. The new QC1 tests are not
selected. Output: controls/build696/serial_fixtures.json.

Usage: check_serial_fixtures.py 696
"""
from argparse import ArgumentParser
import json
import re
import os
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from check_no_identity import LABEL, drivers  # noqa: E402  (same driver authentication)

FIXTURES = ('P1 *', 'P2 *', 'P3 *', 'P4 *', 'P6 *')
CLOCK = re.compile(r'optimizer_seconds=\S+')
TMP = HERE.parents[5] / 'integration_evidence/build-integrated-v2/compile-tmp'


def run(driver, name):
    env = dict(os.environ, OMPI_MCA_osc='pt2pt', OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1', MKL_NUM_THREADS='1', TMPDIR=str(TMP))
    env = {k: v for k, v in env.items() if not k.startswith('SU2_NATIVE_')}
    result = subprocess.run(['nice', '-n', '19', 'timeout', '1800', str(driver), name], env=env, capture_output=True,
                            text=True, cwd=TMP)
    lines = [CLOCK.sub('optimizer_seconds=*', line) for line in result.stdout.splitlines() if line.startswith('ZR1_FIXTURE')]
    return {'returncode': result.returncode, 'passed': result.returncode == 0 and 'All tests passed' in result.stdout,
            'fixture_lines': lines, 'tail': result.stdout.splitlines()[-3:]}


def main():
    paths = drivers()
    record = {'build': LABEL, 'gate': 'QC1_PLAN.md 5.3 serial patch fixtures', 'fixtures': {}}
    for name in FIXTURES:
        a, b = run(paths['A'][0], name), run(paths['B'][0], name)
        same = a['fixture_lines'] == b['fixture_lines']
        record['fixtures'][name] = {'A': a, 'B': b, 'same_lines': same, 'passed': a['passed'] and b['passed'] and same}
        print(f"{name}: A {a['passed']} B {b['passed']} lines {len(a['fixture_lines'])} same {same}", flush=True)
    record['drivers'] = {key: {'path': str(path), 'sha256': digest} for key, (path, digest) in paths.items()}
    record['passed'] = all(row['passed'] for row in record['fixtures'].values())
    out = HERE / f'controls/build{LABEL}/serial_fixtures.json'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
    print(f"QC1 serial fixture identity {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
    return record['passed']


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int)
    args = parser.parse_args()
    assert args.label == LABEL, f'QC1 checks build{LABEL}'
    raise SystemExit(not main())
