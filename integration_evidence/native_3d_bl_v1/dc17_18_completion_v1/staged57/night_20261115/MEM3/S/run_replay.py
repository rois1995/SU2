"""MEM3 scratch frozen G5 event-1 replay: MEM2/S/run_replay.py with the unit name su2-mem3-<label> and run folders MEM3/S/run_<label> (same depth); nothing else changed.
MEM2 text: MEM2 scratch frozen G5 event-1 replay: MEM1/S/run_replay.py with the unit name su2-mem2-<label> and run folders MEM2/S/run_<label> (same depth); nothing else changed.
MEM1 text: MEM1/P/run_replay.py with the unit name su2-mem1-<label> and run folders
MEM1/S/run_<label> (same folder depth as MEM1/P, so NIGHT and REPO are unchanged); nothing else changed.
P text: MEM1-P frozen G5 event-1 replay: GB3/run_replay.py with the unit name su2-mem1p-<label>, run folders
MEM1/P/run_<label>, and the paths one folder deeper (NIGHT = parents[1], REPO = parents[6]); nothing else changed.
GB3 text: GB3 frozen G5 event-1 replay. Copied from F1/run_replay.py (unchanged text below) with the unit name su2-gb3-<label> (run
folders GB3/run_<label>). F1 text: Copied from NP1/run_replay.py (unchanged text below) with the unit name su2-f1-<label> (run folders F1/run_<label>). NP1 text: PREP1/run_replay.py with the unit name su2-np1-<label> (run folders
NP1/run_<label>). PREP1 text: SURF1A/run_replay.py with the unit name su2-prep1-<label> (run
folders PREP1/run_<label>). SURF1A text: PORT1A/run_replay.py with the unit su2-surf1a-<label> and the option --sensor of
SURF1/d1/run_replay.py (QC3: replace the frozen sensor.bin of case B, e.g. by the cyl sensor QC3/geo/sensor_cyl.bin;
the launch record pins the copied sensor's digest).
PORT1A text: QC1/run_replay.py with the PORT1A unit name su2-p1a-<label>. QC1 text: CO2/run_replay.py with the option
--patch-no, which appends ADAP_NATIVE_LOCAL_PATCH= NO to the ZR2 G5 run.cfg for the identity check of the explicit-NO
path (QC1_PLAN.md 5.3).
Inputs: FP0 case B and the ZR2 G5 run.cfg; 6 ranks, nice 19, one systemd user unit. Read-only for production code.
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
NIGHT = HERE.parents[1]
REPO = HERE.parents[6]
SOURCE = NIGHT / 'FP0/cases/B'
CONFIG = NIGHT / 'ZR2/G5/build693/S1/trial1/full693_run1/run.cfg'
INPUTS = ('m6.su2', 'm6.su2.native_ref', 'baseline_euler_seed.dat', 'run.cfg', 'sensor.bin')
TMP = REPO / 'integration_evidence/build-integrated-v2/compile-tmp'
DRIVER = REPO / 'integration_evidence/build-integrated-v3-p5-20261114/UnitTests/test_driver'
DRIVER_SHA = 'f26d4118bdacab416e7b1f5fe7b512698a5504a5af8c7361971056d188109b3f'  # build693 (ZR2)


# The memory cap of every heavy unit since the incident of 2026-12-07 (replay_auth.py expects the same flags).
MEMORY_CAP = ['-p', 'MemoryMax=19G', '-p', 'MemorySwapMax=0']


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def host():
    return {'loadavg': Path('/proc/loadavg').read_text().strip(),
            'MemAvailable': [l for l in Path('/proc/meminfo').read_text().splitlines() if l.startswith('MemAvailable')][0],
            'unix': time.time(), 'monotonic': time.monotonic()}


def launch(label, rank, driver, perf_on, lift, patch=False, patch_no=False, extra_env=(), sensor=None):
    case = HERE / f'run_{label}'
    case.mkdir()
    driver_sha = sha(driver)
    pins = {}
    for name in INPUTS:
        shutil.copy(CONFIG if name == 'run.cfg' else Path(sensor) if (sensor and name == 'sensor.bin') else SOURCE / name, case / name)
        if (patch or patch_no) and name == 'run.cfg':
            with open(case / name, 'a') as cfg:
                cfg.write(f"\nADAP_NATIVE_LOCAL_PATCH= {'NO' if patch_no else 'YES'}\n")
        pins[name] = sha(case / name)
    env = {k: v for k, v in os.environ.items() if not k.startswith('SU2_NATIVE_')}
    env.update(OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1', MKL_NUM_THREADS='1', OMPI_MCA_osc='pt2pt', TMPDIR=str(TMP),
               SU2_NATIVE_FROZEN_CONFIG=str(case / 'run.cfg'), SU2_NATIVE_FROZEN_SENSOR3D=str(case / 'sensor.bin'),
               SU2_NATIVE_FP3_PROBE='0', SU2_NATIVE_GEOMETRY_WORK_TRACE='0', SU2_NATIVE_ZR='2' if lift else '0', SU2_NATIVE_ZR_PASS3='1' if lift else '0', SU2_NATIVE_ZR_SKIP1=os.environ.get('ZR_SKIP1','0'), SU2_NATIVE_ZR_CAP=os.environ.get('ZR_CAP','0'))
    extra = dict(item.split('=', 1) for item in extra_env)
    assert all(key.startswith('SU2_NATIVE_') for key in extra), extra
    env.update(extra)
    test = f'{driver} "[.][NativeFrozenVolume3D]"'
    perf = (f'perf record --call-graph lbr -F 400 -k CLOCK_MONOTONIC -o {case}/perf.rank{rank}.data -- ')
    rank_cmd = (f'if [ "$OMPI_COMM_WORLD_RANK" = "{rank}" ]; then exec {perf}{test}; else exec {test}; fi'
                if perf_on else f'exec {test}')
    argv = ['systemd-run', '--user', '--wait', '--collect', f'--unit=su2-mem3-{label}', f'--working-directory={case}']
    argv += MEMORY_CAP  # memory incident 2026-12-07: every heavy launch in a capped unit
    argv += [f'--setenv={k}={v}' for k, v in env.items() if k.startswith(('SU2_NATIVE_', 'OMP', 'OPENBLAS', 'MKL', 'TMPDIR'))]
    argv += ['nice', '-n', '19', '/usr/bin/time', '-v', '-o', str(case / 'time.txt'), 'timeout', '6000', 'mpirun',
             '--bind-to', 'none', '--timestamp-output', '-n', '6', '-x', 'SU2_NATIVE_FROZEN_CONFIG', '-x',
             'SU2_NATIVE_FROZEN_SENSOR3D', '-x', 'SU2_NATIVE_FP3_PROBE', '-x', 'SU2_NATIVE_GEOMETRY_WORK_TRACE', '-x', 'SU2_NATIVE_ZR', '-x', 'SU2_NATIVE_ZR_PASS3', '-x', 'SU2_NATIVE_ZR_SKIP1', '-x', 'SU2_NATIVE_ZR_CAP', '-x',
             'OMPI_MCA_osc', '-x', 'TMPDIR', *[word for key in extra if key not in (
                 'SU2_NATIVE_FROZEN_CONFIG', 'SU2_NATIVE_FROZEN_SENSOR3D', 'SU2_NATIVE_FP3_PROBE',
                 'SU2_NATIVE_GEOMETRY_WORK_TRACE', 'SU2_NATIVE_ZR', 'SU2_NATIVE_ZR_PASS3', 'SU2_NATIVE_ZR_SKIP1',
                 'SU2_NATIVE_ZR_CAP') for word in ('-x', key)], '--output-filename', str(case / 'rank_output'), 'sh', '-c', rank_cmd]
    # (Codex QC1 pass 10, blocker 4) The systemd user manager passes its environment to the unit: it must carry no
    # SU2_NATIVE_ variable, so the case's native settings are exactly the ones set here.
    manager = subprocess.run(['systemctl', '--user', 'show-environment'], capture_output=True, text=True,
                             check=True).stdout.splitlines()
    inherited_native = [line for line in manager if line.startswith('SU2_NATIVE_')]
    assert not inherited_native, f'the systemd user manager carries {inherited_native}'
    record = {'extra_env': extra, 'manager_native_env': inherited_native, 'label': label, 'profiled_rank': rank if perf_on else None, 'driver': str(driver), 'driver_sha256': driver_sha, 'inputs': pins,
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
    parser.add_argument('--patch-no', action='store_true', help='append ADAP_NATIVE_LOCAL_PATCH= NO to run.cfg')
    parser.add_argument('--env', action='append', default=[], help='SU2_NATIVE_KEY=VALUE for every rank (repeatable)')
    parser.add_argument('--sensor', help='QC3: replace the frozen sensor.bin of case B (metric prototype)')
    args = parser.parse_args()
    assert not (args.patch and args.patch_no)
    if Path(args.driver) == DRIVER and not args.no_perf:
        assert sha(DRIVER) == DRIVER_SHA
    launch(args.label, args.rank, Path(args.driver), not args.no_perf, args.lift, args.patch, args.patch_no, args.env,
           args.sensor)
    # (Codex QC1 pass 4, blocker 3) The child's exit code is this script's exit code.
    raise SystemExit(json.loads((HERE / f'run_{args.label}' / 'launch.json').read_text())['returncode'])
