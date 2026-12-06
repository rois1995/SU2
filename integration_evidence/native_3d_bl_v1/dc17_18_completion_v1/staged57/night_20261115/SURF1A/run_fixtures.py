"""SURF1A focused tests (QC1 gate 5.2 extended): the focused tests on the build-698 test driver.

Copied from PORT1A/run_fixtures.py; changed: labels (build 698), the serial runs of the new SURF1A tag and of the
existing serial surface tags of CNativeLocalCore3DSurface_tests.cpp (the file SURF1A changes), and the SURF1A_FIXTURE
report lines. Every PORT1A / QC1 run is kept.

Runs (nice 19, single-threaded libraries, the MPI window option of the replays):
  serial            "[NativeLocalSurf1]"        (SURF1A: closure-pass 2-2 flips of long surface edges)
  mpirun -n 2       "[NativeLocalSurf1MPI]"     (SURF1A rev 4: the flip-cell exchange of two ranks)
  serial            "[NativeLocalCoreSurfaceA]" and "[NativeLocalCoreSurfaceB]"  (standing surface split tests)
  serial            "[NativeLocalPatch3D]"      (ZR1 P1-P4, P6 and the QC1 decision and closure tests)
  mpirun -n 2       "[NativeLocalPatch3DMPI]"   (ZR1 P5)
  mpirun -n 2 / 4   "[NativeLocalCore3DShift]"  (the standing shift fixtures)
  mpirun -n 2 / 4   "[NativeLocalFocusShift]"   (QC1 focus shift and one-rank refusal)
  mpirun -n 2 / 4   "[NativeLocalPort1Split]"   (PORT1A: long-edge pull in the focus rounds, pass-6 splits)
  serial, mpirun -n 2 "[NativeFineBeforeCleanup3D]" (SURF1A rev 9, ORD1: fine moves before the metric cleanup;
                      rev 10: the quality ownership migration waits for them, two caps, DiagnosticAlways)
  (G1 runs [NativeMetricCleanupPhase3D], the J-debt order, at 1 / 2 / 4 ranks in the scoped set.)
Gate: every run exits 0 and reports "All tests passed" (rank 0). The QC1_FIXTURE, PORT1A_FIXTURE and SURF1A_FIXTURE
lines are kept as a report. Output: controls/build698/fixtures.json.

Usage: run_fixtures.py 698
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
RUNS = (('surf1', 1, '[NativeLocalSurf1]'), ('surf1_mpi2', 2, '[NativeLocalSurf1MPI]'),
        ('surfaceA', 1, '[NativeLocalCoreSurfaceA]'),
        ('surfaceB', 1, '[NativeLocalCoreSurfaceB]'),
        ('serial', 1, '[NativeLocalPatch3D]'), ('patch_mpi2', 2, '[NativeLocalPatch3DMPI]'),
        ('shift2', 2, '[NativeLocalCore3DShift]'), ('shift4', 4, '[NativeLocalCore3DShift]'),
        ('focus2', 2, '[NativeLocalFocusShift]'), ('focus4', 4, '[NativeLocalFocusShift]'),
        ('port1a2', 2, '[NativeLocalPort1Split]'), ('port1a4', 4, '[NativeLocalPort1Split]'),
        ('ord1', 1, '[NativeFineBeforeCleanup3D]'), ('ord1_mpi2', 2, '[NativeFineBeforeCleanup3D]'))

REPORT_PREFIXES = ('QC1_FIXTURE', 'PORT1A_FIXTURE', 'SURF1A_FIXTURE', 'ZR1_FIXTURE', 'FP1_FIXTURE')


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
            'report': [line for line in out.splitlines() if line.startswith(REPORT_PREFIXES)],
            'summary': [line for line in out.splitlines() if 'test cases' in line or 'All tests passed' in line][-4:],
            'stderr_tail': result.stderr.splitlines()[-5:]}


def main():
    driver, digest = drivers()['B']
    record = {'build': LABEL, 'gate': 'SURF1A focused tests (QC1_PLAN.md 5.2 plus [NativeLocalPort1Split], [NativeLocalSurf1], [NativeLocalSurf1MPI], '
                                       'the serial surface tags, [NativeFineBeforeCleanup3D])', 'driver': str(driver), 'driver_sha256': digest,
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
    print(f"SURF1A focused tests {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
    return record['passed']


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int)
    args = parser.parse_args()
    assert args.label == LABEL, f'SURF1A checks build{LABEL}'
    raise SystemExit(not main())
