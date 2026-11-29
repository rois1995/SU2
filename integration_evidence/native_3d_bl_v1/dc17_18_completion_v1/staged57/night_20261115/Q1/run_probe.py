"""Q1 step 3: one frozen CL4 event-1 replay (A = build688, B1/B2 = Q1 build) and its summary (design Q1 rev 17)."""

from argparse import ArgumentParser
import glob
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import time

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
REPO = HERE.parents[5]
SOURCE = NIGHT / 'CAP1/probe_event1'
INPUTS = ('m6.su2', 'm6.su2.native_ref', 'baseline_euler_seed.dat', 'run.cfg', 'sensor.bin')
ALLOWED = {'SU2_NATIVE_FROZEN_CONFIG', 'SU2_NATIVE_FROZEN_SENSOR3D', 'SU2_NATIVE_FP3_PROBE',
           'SU2_NATIVE_GEOMETRY_WORK_TRACE'}
TMP = REPO / 'integration_evidence/build-integrated-v2/compile-tmp'


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def host():
    return {'loadavg': Path('/proc/loadavg').read_text().strip(),
            'MemAvailable': [l for l in Path('/proc/meminfo').read_text().splitlines() if l.startswith('MemAvailable')][0],
            'unix': time.time()}


def launch(label, driver):
    case = HERE / f'probe_{label}'
    case.mkdir()
    pins = {}
    for name in INPUTS:
        shutil.copy(SOURCE / name, case / name)
        pins[name] = sha(case / name)
        assert pins[name] == sha(SOURCE / name)
    env = {k: v for k, v in os.environ.items() if not k.startswith('SU2_NATIVE_')}
    env.update(OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1', MKL_NUM_THREADS='1', OMPI_MCA_osc='pt2pt', TMPDIR=str(TMP),
               SU2_NATIVE_FROZEN_CONFIG=str(case / 'run.cfg'), SU2_NATIVE_FROZEN_SENSOR3D=str(case / 'sensor.bin'),
               SU2_NATIVE_FP3_PROBE='0', SU2_NATIVE_GEOMETRY_WORK_TRACE='0')
    # Every rank records its SU2_NATIVE_* environment before it starts the driver.
    rank_cmd = (f'env | grep "^SU2_NATIVE_" | sort > {case}/env.rank$OMPI_COMM_WORLD_RANK; '
                f'exec {driver} "[.][NativeFrozenVolume3D]"')
    argv = ['systemd-run', '--user', '--wait', '--collect', f'--unit=su2-q1-probe-{label}', f'--working-directory={case}']
    argv += [f'--setenv={k}={v}' for k, v in env.items() if k.startswith(('SU2_NATIVE_', 'OMP', 'OPENBLAS', 'MKL', 'TMPDIR'))]
    argv += ['nice', '-n', '19', '/usr/bin/time', '-v', '-o', str(case / 'time.txt'), 'timeout', '3600', 'mpirun',
             '--bind-to', 'none', '-n', '6', '-x', 'SU2_NATIVE_FROZEN_CONFIG', '-x', 'SU2_NATIVE_FROZEN_SENSOR3D',
             '-x', 'SU2_NATIVE_FP3_PROBE', '-x', 'SU2_NATIVE_GEOMETRY_WORK_TRACE', '-x', 'OMPI_MCA_osc', '-x', 'TMPDIR',
             '--output-filename', str(case / 'rank_output'), 'sh', '-c', rank_cmd]
    record = {'label': label, 'driver': str(driver), 'driver_sha256': sha(driver), 'inputs': pins, 'argv': argv,
              'host_before': host()}
    (case / 'launch.json').write_text(json.dumps(record, indent=1) + '\n')
    result = subprocess.run(argv, env=env)
    record['returncode'] = result.returncode
    record['host_after'] = host()
    (case / 'launch.json').write_text(json.dumps(record, indent=1) + '\n')
    return case


def summary(case):
    out = {'case': str(case)}
    envs = {}
    for path in sorted(case.glob('env.rank*')):
        envs[path.name] = sorted(line.split('=', 1)[0] for line in path.read_text().splitlines())
    out['env_ok'] = len(envs) == 6 and all(set(v) == ALLOWED for v in envs.values())
    totals, ownership, digests, joins = {}, [], [], {}
    phases = {}
    for path in sorted(glob.glob(str(case / 'rank_output/1/rank.*/stdout'))):
        rank = path.split('/')[-2]
        accepted = False
        for line in open(path, errors='replace'):
            if 'All tests passed' in line:
                accepted = True
            m = re.search(r'^NATIVE3D rank=(\d+) ranks=6 .*? total=([0-9.]+)', line)
            if m:
                totals[m.group(1)] = float(m.group(2))
            if line.startswith('NATIVE3D_PHASE_OWNERSHIP '):
                fields = dict(re.findall(r'(\w+)=(\S+)', line))
                for key in ('total_seconds', 'partition_seconds', 'directory_build_seconds'):
                    fields.pop(key, None)
                ownership.append(fields)
            if line.startswith('NATIVE3D_CERTIFICATE_PARTITION ') and 'site=ownership' in line:
                digests.append(dict(re.findall(r'(\w+)=(\S+)', line)))
            if line.startswith('NATIVE3D_SWAP_CENSUS '):
                ownership.append(dict(re.findall(r'(\w+)=(\S+)', line)) | {'row': 'swap_census'})
            if line.startswith('NATIVE3D_TIMER root=remesh boundary=final'):
                f = dict(re.findall(r'(\w+)=([-+.eE0-9]+|[a-z_]+)', line))
                key = (rank, f.get('phase'))
                phases[key] = phases.get(key, 0) + float(f.get('exclusive_seconds', 0) or 0)
                if f.get('phase') == 'quality' and f.get('operation') == 'join_wait':
                    joins[rank] = float(f.get('exclusive_seconds', 0))
        out.setdefault('accepted', {})[rank] = accepted
    out['native_max'] = max(totals.values()) if totals else None
    out['ownership'] = ownership
    out['digests'] = digests
    out['quality_join_wait'] = joins
    per_phase = {}
    for (rank, phase), seconds in phases.items():
        per_phase[phase] = max(per_phase.get(phase, 0), seconds)
    out['phase_max'] = per_phase
    mesh = case / 'frozen_geometry_accepted.su2'
    out['mesh_sha256'] = sha(mesh) if mesh.is_file() else None
    (case / 'summary.json').write_text(json.dumps(out, indent=1) + '\n')
    return out


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', choices=('A', 'B1', 'B2'))
    parser.add_argument('--summary-only', action='store_true')
    args = parser.parse_args()
    driver = HERE / 'build688_bin/test_driver' if args.label == 'A' else \
        REPO / 'integration_evidence/build-integrated-v3-p5-20261114/UnitTests/test_driver'
    case = HERE / f'probe_{args.label}' if args.summary_only else launch(args.label, driver)
    result = summary(case)
    print(json.dumps({k: result[k] for k in ('native_max', 'env_ok', 'accepted', 'mesh_sha256', 'phase_max',
                                             'quality_join_wait')}, indent=1))
