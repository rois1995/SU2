"""PORT1A focused tests (QC1 gate 5.2 extended): the focused tests on the build-697 test driver.

Runs (nice 19, single-threaded libraries, the MPI window option of the replays):
  serial            "[NativeLocalPatch3D]"      (ZR1 P1-P4, P6 and the QC1 decision and closure tests)
  mpirun -n 2       "[NativeLocalPatch3DMPI]"   (ZR1 P5)
  mpirun -n 2 / 4   "[NativeLocalCore3DShift]"  (the standing shift fixtures)
  mpirun -n 2 / 4   "[NativeLocalFocusShift]"   (QC1 focus shift and one-rank refusal)
  mpirun -n 2 / 4   "[NativeLocalPort1Split]"   (PORT1A: long-edge pull in the focus rounds, pass-6 splits)
Gate: every run exits 0 and reports "All tests passed" (rank 0). The QC1_FIXTURE and PORT1A_FIXTURE lines are kept as
a report. Output: controls/build697/fixtures.json.

Usage: run_fixtures.py 697
"""
from argparse import ArgumentParser
import json
import os
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from check_no_identity import LABEL, drivers  # noqa: E402

TMP = HERE.parents[5] / 'integration_evidence/build-integrated-v2/compile-tmp'
RUNS = (('serial', 1, '[NativeLocalPatch3D]'), ('patch_mpi2', 2, '[NativeLocalPatch3DMPI]'),
        ('shift2', 2, '[NativeLocalCore3DShift]'), ('shift4', 4, '[NativeLocalCore3DShift]'),
        ('focus2', 2, '[NativeLocalFocusShift]'), ('focus4', 4, '[NativeLocalFocusShift]'),
        ('port1a2', 2, '[NativeLocalPort1Split]'), ('port1a4', 4, '[NativeLocalPort1Split]'))


def run(driver, ranks, tag):
    env = {k: v for k, v in os.environ.items() if not k.startswith('SU2_NATIVE_')}
    env.update(OMPI_MCA_osc='pt2pt', OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1', MKL_NUM_THREADS='1', TMPDIR=str(TMP))
    command = ['nice', '-n', '19', 'timeout', '3600']
    if ranks > 1:
        command += ['mpirun', '--bind-to', 'none', '-n', str(ranks), '-x', 'OMPI_MCA_osc', '-x', 'TMPDIR']
    result = subprocess.run(command + [str(driver), tag], env=env, capture_output=True, text=True, cwd=TMP)
    out = result.stdout
    return {'ranks': ranks, 'tag': tag, 'returncode': result.returncode,
            'passed': result.returncode == 0 and 'All tests passed' in out and 'FAILED' not in out,
            'report': [line for line in out.splitlines() if line.startswith(('QC1_FIXTURE', 'PORT1A_FIXTURE', 'ZR1_FIXTURE', 'FP1_FIXTURE'))],
            'summary': [line for line in out.splitlines() if 'test cases' in line or 'All tests passed' in line][-4:],
            'stderr_tail': result.stderr.splitlines()[-5:]}


def main():
    driver, digest = drivers()['B']
    record = {'build': LABEL, 'gate': 'PORT1A focused tests (QC1_PLAN.md 5.2 plus [NativeLocalPort1Split])', 'driver': str(driver), 'driver_sha256': digest,
              'runs': {}}
    for name, ranks, tag in RUNS:
        row = run(driver, ranks, tag)
        record['runs'][name] = row
        print(f"{name}: {'passed' if row['passed'] else 'FAILED'} rc={row['returncode']} {row['summary'][-1:]}",
              flush=True)
    record['passed'] = all(row['passed'] for row in record['runs'].values())
    out = HERE / f'controls/build{LABEL}/fixtures.json'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
    print(f"PORT1A focused tests {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
    return record['passed']


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int)
    args = parser.parse_args()
    assert args.label == LABEL, f'PORT1A checks build{LABEL}'
    raise SystemExit(not main())
