"""WW1 frozen G5 event-1 replay (6 ranks, nice 19, capped systemd user unit, OMPI_MCA_osc=pt2pt)."""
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
DRIVER = TMP / 'zr_drv/test_driver_ww1'
MEMORY_CAP = ['-p', 'MemoryMax=19G', '-p', 'MemorySwapMax=0']


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def host():
    return {
        'loadavg': Path('/proc/loadavg').read_text().strip(),
        'MemAvailable': [l for l in Path('/proc/meminfo').read_text().splitlines() if l.startswith('MemAvailable')][0],
        'unix': time.time(),
        'monotonic': time.monotonic(),
    }


def launch(label, driver, extra_env=(), sensor=None):
    case = HERE / f'run_{label}'
    case.mkdir()
    driver_sha = sha(driver)
    pins = {}
    for name in INPUTS:
        src = CONFIG if name == 'run.cfg' else (Path(sensor) if (sensor and name == 'sensor.bin') else SOURCE / name)
        shutil.copy(src, case / name)
        pins[name] = sha(case / name)
    env = {k: v for k, v in os.environ.items() if not k.startswith('SU2_NATIVE_')}
    env.update(
        OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1', MKL_NUM_THREADS='1',
        OMPI_MCA_osc='pt2pt', TMPDIR=str(TMP),
        SU2_NATIVE_FROZEN_CONFIG=str(case / 'run.cfg'),
        SU2_NATIVE_FROZEN_SENSOR3D=str(case / 'sensor.bin'),
        SU2_NATIVE_FP3_PROBE='0', SU2_NATIVE_GEOMETRY_WORK_TRACE='0',
        SU2_NATIVE_ZR='0', SU2_NATIVE_ZR_PASS3='0', SU2_NATIVE_ZR_SKIP1='0', SU2_NATIVE_ZR_CAP='0',
    )
    extra = dict(item.split('=', 1) for item in extra_env)
    assert all(key.startswith('SU2_NATIVE_') for key in extra), extra
    env.update(extra)
    test = f'{driver} "[.][NativeFrozenVolume3D]"'
    argv = ['systemd-run', '--user', '--wait', '--collect', f'--unit=su2-ww1-{label}', f'--working-directory={case}']
    argv += MEMORY_CAP
    argv += [f'--setenv={k}={v}' for k, v in env.items() if k.startswith(('SU2_NATIVE_', 'OMP', 'OPENBLAS', 'MKL', 'TMPDIR'))]
    x_keys = [
        'SU2_NATIVE_FROZEN_CONFIG', 'SU2_NATIVE_FROZEN_SENSOR3D', 'SU2_NATIVE_FP3_PROBE',
        'SU2_NATIVE_GEOMETRY_WORK_TRACE', 'SU2_NATIVE_ZR', 'SU2_NATIVE_ZR_PASS3',
        'SU2_NATIVE_ZR_SKIP1', 'SU2_NATIVE_ZR_CAP', 'OMPI_MCA_osc', 'TMPDIR',
    ]
    for key in extra:
        if key not in x_keys:
            x_keys.append(key)
    argv += ['nice', '-n', '19', '/usr/bin/time', '-v', '-o', str(case / 'time.txt'), 'timeout', '6000',
             'mpirun', '--bind-to', 'none', '--timestamp-output', '-n', '6']
    for k in x_keys:
        argv += ['-x', k]
    argv += ['--output-filename', str(case / 'rank_output'), 'sh', '-c', f'exec {test}']
    manager = subprocess.run(['systemctl', '--user', 'show-environment'], capture_output=True, text=True, check=True).stdout.splitlines()
    inherited_native = [line for line in manager if line.startswith('SU2_NATIVE_')]
    assert not inherited_native, f'systemd user manager carries {inherited_native}'
    record = {'extra_env': extra, 'label': label, 'driver': str(driver), 'driver_sha256': driver_sha,
              'inputs': pins, 'argv': argv, 'host_before': host()}
    (case / 'launch.json').write_text(json.dumps(record, indent=1) + '\n')
    result = subprocess.run(argv, env=env)
    record['returncode'] = result.returncode
    record['host_after'] = host()
    (case / 'launch.json').write_text(json.dumps(record, indent=1) + '\n')
    raise SystemExit(result.returncode)


if __name__ == '__main__':
    p = ArgumentParser()
    p.add_argument('label')
    p.add_argument('--driver', default=str(DRIVER))
    p.add_argument('--sensor', default=None)
    p.add_argument('--env', action='append', default=[])
    args = p.parse_args()
    launch(args.label, args.driver, extra_env=args.env, sensor=args.sensor)
