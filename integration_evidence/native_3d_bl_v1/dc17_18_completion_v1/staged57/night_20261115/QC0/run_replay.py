"""CO2 A/B replay (copy of CO1/run_replay.py). CO1 profile replay of the G5 event 1 (FP0 case B inputs, the ZR2 G5 run.cfg). Derived from ZR1P P9 scratch runs (env ZR_SKIP1, ZR_CAP pass the pass-1 skip and the attempt cap) (engine optimizer in the core patch transaction, SU2_NATIVE_ZR=2 with --lift) (SU2_NATIVE_ZR=1 with --lift): one frozen CL4 event-1 replay (all ranks, no profiler) with a given test driver.

The profile names the functions that use the time of the phase-entry shape census
(between the construction_entry and quality_entry stage rows). Read-only for production code.
"""

from argparse import ArgumentParser
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import time

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
REPO = HERE.parents[5]
SOURCE = NIGHT / 'FP0/cases/B'
CONFIG = NIGHT / 'ZR2/G5/build693/S1/trial1/full693_run1/run.cfg'
INPUTS = ('m6.su2', 'm6.su2.native_ref', 'baseline_euler_seed.dat', 'run.cfg', 'sensor.bin')
TMP = REPO / 'integration_evidence/build-integrated-v2/compile-tmp'
DRIVER = REPO / 'integration_evidence/build-integrated-v3-p5-20261114/UnitTests/test_driver'
DRIVER_SHA = 'f26d4118bdacab416e7b1f5fe7b512698a5504a5af8c7361971056d188109b3f'  # build693 (ZR2)


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def host():
    return {'loadavg': Path('/proc/loadavg').read_text().strip(),
            'MemAvailable': [l for l in Path('/proc/meminfo').read_text().splitlines() if l.startswith('MemAvailable')][0],
            'unix': time.time(), 'monotonic': time.monotonic()}


def launch(label, rank, driver, perf_on, lift, patch=False):
    case = HERE / f'run_{label}'
    case.mkdir()
    driver_sha = sha(driver)
    pins = {}
    for name in INPUTS:
        shutil.copy(CONFIG if name == 'run.cfg' else SOURCE / name, case / name)
        if patch and name == 'run.cfg':
            with open(case / name, 'a') as cfg:
                cfg.write('\nADAP_NATIVE_LOCAL_PATCH= YES\n')
        pins[name] = sha(case / name)
    env = {k: v for k, v in os.environ.items() if not k.startswith('SU2_NATIVE_')}
    env.update(OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1', MKL_NUM_THREADS='1', OMPI_MCA_osc='pt2pt', TMPDIR=str(TMP),
               SU2_NATIVE_FROZEN_CONFIG=str(case / 'run.cfg'), SU2_NATIVE_FROZEN_SENSOR3D=str(case / 'sensor.bin'),
               SU2_NATIVE_FP3_PROBE='0', SU2_NATIVE_GEOMETRY_WORK_TRACE='0', SU2_NATIVE_ZR='2' if lift else '0', SU2_NATIVE_ZR_PASS3='1' if lift else '0', SU2_NATIVE_ZR_SKIP1=os.environ.get('ZR_SKIP1','0'), SU2_NATIVE_ZR_CAP=os.environ.get('ZR_CAP','0'), SU2_NATIVE_QC=os.environ.get('QC','0'), SU2_NATIVE_QC_VARIANT=os.environ.get('QCV','1'))
    test = f'{driver} "[.][NativeFrozenVolume3D]"'
    perf = (f'perf record --call-graph lbr -F 400 -k CLOCK_MONOTONIC -o {case}/perf.rank{rank}.data -- ')
    rank_cmd = (f'if [ "$OMPI_COMM_WORLD_RANK" = "{rank}" ]; then exec {perf}{test}; else exec {test}; fi'
                if perf_on else f'exec {test}')
    argv = ['systemd-run', '--user', '--wait', '--collect', f'--unit=su2-qc0-{label}', f'--working-directory={case}']
    argv += [f'--setenv={k}={v}' for k, v in env.items() if k.startswith(('SU2_NATIVE_', 'OMP', 'OPENBLAS', 'MKL', 'TMPDIR'))]
    argv += ['nice', '-n', '19', '/usr/bin/time', '-v', '-o', str(case / 'time.txt'), 'timeout', '6000', 'mpirun',
             '--bind-to', 'none', '--timestamp-output', '-n', '6', '-x', 'SU2_NATIVE_FROZEN_CONFIG', '-x',
             'SU2_NATIVE_FROZEN_SENSOR3D', '-x', 'SU2_NATIVE_FP3_PROBE', '-x', 'SU2_NATIVE_GEOMETRY_WORK_TRACE', '-x', 'SU2_NATIVE_ZR', '-x', 'SU2_NATIVE_ZR_PASS3', '-x', 'SU2_NATIVE_ZR_SKIP1', '-x', 'SU2_NATIVE_ZR_CAP', '-x', 'SU2_NATIVE_QC', '-x', 'SU2_NATIVE_QC_VARIANT', '-x',
             'OMPI_MCA_osc', '-x', 'TMPDIR', '--output-filename', str(case / 'rank_output'), 'sh', '-c', rank_cmd]
    record = {'label': label, 'profiled_rank': rank if perf_on else None, 'driver': str(driver), 'driver_sha256': driver_sha, 'inputs': pins,
              'argv': argv, 'host_before': host()}
    (case / 'launch.json').write_text(json.dumps(record, indent=1) + '\n')
    result = subprocess.run(argv, env=env)
    record['returncode'] = result.returncode
    record['host_after'] = host()
    (case / 'launch.json').write_text(json.dumps(record, indent=1) + '\n')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label')
    parser.add_argument('--rank', type=int, default=4)
    parser.add_argument('--no-perf', action='store_true', help='run all ranks without a profiler')
    parser.add_argument('--driver', default=str(DRIVER))
    parser.add_argument('--lift', action='store_true')
    parser.add_argument('--patch', action='store_true', help='append ADAP_NATIVE_LOCAL_PATCH= YES to run.cfg (ZR1 opt-in)')
    args = parser.parse_args()
    if Path(args.driver) == DRIVER and not args.no_perf:
        assert sha(DRIVER) == DRIVER_SHA
    launch(args.label, args.rank, Path(args.driver), not args.no_perf, args.lift, args.patch)
