#!/usr/bin/env python3
"""PREP1: SURF1A/replay_auth.py with the PREP1 unit (su2-prep1-<label>), run folders (PREP1/run_<label>) and scratch
driver (test_driver_prep1s), and the two PREP1 scratch replays (ST1 on today's sensor, SC1 on the cyl sensor; PREP1 has
no SC2: an identity item needs one replay per sensor, its gate is the exact SURF1A mesh). Otherwise SURF1A's text:

SURF1A rev 4 (Codex SURF1A pass 3, blocker 4): authenticate the inputs and the effective settings of the three
scratch replays (ST1 on today's sensor, SC1 and SC2 on the cyl sensor) against the recorded SURF1 D1 fixture launches.

The anchors are the D1 launch records SURF1/d1/run_1_today_1/launch.json and SURF1/d1/run_1_cyl_1/launch.json, pinned
here by digest. Their five replay inputs (the `inputs` map run_replay.py records, INPUTS below) are
  m6.su2, m6.su2.native_ref, baseline_euler_seed.dat (FP0 case B), run.cfg (the ZR2 G5 S1 run.cfg, unchanged: no
  patch line appended) and sensor.bin (today: FP0 case B sensor.bin; cyl: QC3/geo/sensor_cyl.bin).
A scratch replay must record exactly these five digests, and the five files copied into its run folder must have them.
The effective settings are derived from the same D1 record: the D1 prototype switch SU2_NATIVE_SURF1 (its `--setenv`
and its `-x`) is removed, because build 698 enables the flips by its configuration; the D1 run folder becomes
PREP1/run_<label>, the unit su2-prep1-<label>, the D1 driver the scratch test driver. The derivation equals the D1
reference-off record run_0_<sensor>_1 (checked by the self-check). Required: the same systemd-run flags, unit and
working directory; the same `--setenv` map (OMP / OPENBLAS / MKL = 1, OMPI_MCA_osc, TMPDIR, the frozen config and
sensor of the run folder, FP3_PROBE = GEOMETRY_WORK_TRACE = ZR = ZR_PASS3 = ZR_SKIP1 = ZR_CAP = 0); the same command
after it (nice 19, time, timeout 6000, mpirun -n 6 with the same exports and output folder); the binary role (`exec
<scratch test driver> "[.][NativeFrozenVolume3D]"`, the driver digest of the scratch receipt); no extra environment,
no inherited native variable of the user manager, no profiled rank; return code 0.

  replay_auth.py sources SENSOR_TODAY SENSOR_CYL         -> the source files (case B, ZR2 config, sensors) at scratch time
  replay_auth.py launch LABEL RUN_DIR DRIVER DRIVER_SHA  -> one scratch replay after its run
  replay_auth.py self-check                              -> the derivation against the D1 records (read-only)
Exit 0 pass, 2 refused.
"""
import hashlib
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
D1 = NIGHT / 'SURF1/d1'
INPUTS = ('m6.su2', 'm6.su2.native_ref', 'baseline_euler_seed.dat', 'run.cfg', 'sensor.bin')
# The D1 fixture launch records (the anchors) and the reference-off records of the derivation check.
FIXTURES = {'today': (D1 / 'run_1_today_1/launch.json',
                      'bfa42f82c64b0c11686ac14a20384c5b51b982ec418ae1a5fbe26e5dcb84d2cf'),
            'cyl': (D1 / 'run_1_cyl_1/launch.json', 'db4ba849fb21a1c3bc4699583d8b744ab54a3bc903a2d328388f343427df3661')}
REFERENCE_OFF = {'today': (D1 / 'run_0_today_1/launch.json',
                           '84ef85c2390c5007fae4f18fac13cf5ded5b4812503f96f0c08e6892c4d3eb91'),
                 'cyl': (D1 / 'run_0_cyl_1/launch.json',
                         '905733ef05409b7dc0befcca516ebc610ada95c1f73b5614fbb2d3b998770b51')}
SENSOR_OF = {'ST1': 'today', 'SC1': 'cyl'}
SOURCES = {'m6.su2': NIGHT / 'FP0/cases/B/m6.su2', 'm6.su2.native_ref': NIGHT / 'FP0/cases/B/m6.su2.native_ref',
           'baseline_euler_seed.dat': NIGHT / 'FP0/cases/B/baseline_euler_seed.dat',
           'run.cfg': NIGHT / 'ZR2/G5/build693/S1/trial1/full693_run1/run.cfg'}
PROTOTYPE_SWITCH = 'SU2_NATIVE_SURF1'
TAG = '"[.][NativeFrozenVolume3D]"'
DRIVER_NAME = 'test_driver_prep1s'  # PREP1/scratch_chain.sh DRIVER


class Refused(Exception):
    pass


# The memory cap run_replay.py adds to the D1 systemd-run flags since the incident of 2026-12-07 (a resource limit of
# the unit, not a setting of the run): the derived flags are the D1 flags plus these words.
MEMORY_CAP = ['-p', 'MemoryMax=19G', '-p', 'MemorySwapMax=0']


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def require(condition, message):
    if not condition:
        raise Refused(message)


def fixture(sensor, table=FIXTURES):
    path, digest = table[sensor]
    require(path.is_file() and sha(path) == digest, f'{path} is not the pinned D1 launch record')
    record = json.loads(path.read_text())
    require(record.get('returncode') == 0 and sorted(record.get('inputs', {})) == sorted(INPUTS), f'{path}: inputs')
    return record


def split(argv):
    """(systemd-run flags, unit, working directory, setenv map, command after the setenvs) of a run_replay argv."""
    require('nice' in argv, 'no nice in the argv')
    head, command = argv[:argv.index('nice')], argv[argv.index('nice'):]
    flags = [word for word in head if not word.startswith(('--unit=', '--working-directory=', '--setenv='))]
    units = [word.split('=', 1)[1] for word in head if word.startswith('--unit=')]
    folders = [word.split('=', 1)[1] for word in head if word.startswith('--working-directory=')]
    setenv = [word.split('=', 1)[1].partition('=') for word in head if word.startswith('--setenv=')]
    env = {key: value for key, _, value in setenv}
    require(len(units) == 1 and len(folders) == 1 and len(env) == len(setenv), 'unit / folder / setenv not unique')
    return flags, units[0], folders[0], env, command


def expected_settings(sensor, label, run_dir, driver):
    """The effective settings of a PREP1 scratch replay, derived from the D1 fixture record of `sensor`."""
    record = fixture(sensor)
    flags, _, folder, env, command = split(record['argv'])
    old_driver = record['driver']
    swap = lambda word: word.replace(folder, str(run_dir)).replace(old_driver, str(driver))
    require(env.pop(PROTOTYPE_SWITCH, None) == '1', 'the D1 record carries no prototype switch')
    env = {key: swap(value) for key, value in env.items()}
    words = []
    for index, word in enumerate(command):  # drop `-x SU2_NATIVE_SURF1`
        if word == PROTOTYPE_SWITCH and command[index - 1] == '-x':
            words.pop()
            continue
        words.append(swap(word))
    require(PROTOTYPE_SWITCH not in ' '.join(words) and words[-1] == f'exec {driver} {TAG}', 'derived command')
    return flags + MEMORY_CAP, f'su2-prep1-{label}', str(run_dir), env, words


def check_launch(label, run_dir, driver_sha, driver=None):
    """One scratch replay: the five inputs (recorded and on disk) and its effective settings."""
    run_dir = Path(run_dir).resolve()
    require(label in SENSOR_OF and run_dir.name == f'run_{label}', f'{run_dir}: not the folder of {label}')
    sensor = SENSOR_OF[label]
    anchor = fixture(sensor)
    launch = json.loads((run_dir / 'launch.json').read_text())
    require(launch.get('inputs') == anchor['inputs'], f'{label}: recorded inputs differ from D1 {sensor}')
    for name in INPUTS:
        require(sha(run_dir / name) == anchor['inputs'][name], f'{label}: {name} in the run folder is not the D1 input')
    recorded = launch.get('driver', '')
    require(Path(recorded).name == DRIVER_NAME and (driver is None or recorded == str(driver)),
            f'{label}: driver {recorded} is not the scratch test driver')
    require(launch.get('driver_sha256') == driver_sha, f'{label}: driver digest')
    require(launch.get('label') == label and launch.get('returncode') == 0, f'{label}: label / return code')
    require(launch.get('extra_env') == {} and launch.get('manager_native_env') == [] and
            launch.get('profiled_rank') is None, f'{label}: extra environment, manager variables or a profiled rank')
    require(split(launch['argv']) == expected_settings(sensor, label, run_dir, recorded),
            f'{label}: the effective settings differ from the D1 derivation')
    return {'label': label, 'fixture': str(FIXTURES[sensor][0]), 'fixture_sha256': FIXTURES[sensor][1],
            'inputs': anchor['inputs'], 'launch_sha256': sha(run_dir / 'launch.json')}


def check_sources(sensor_today, sensor_cyl):
    """Scratch preflight: the files run_replay.py will copy have the D1 digests."""
    for sensor, path in (('today', sensor_today), ('cyl', sensor_cyl)):
        anchor = fixture(sensor)
        require(sha(path) == anchor['inputs']['sensor.bin'], f'{path} is not the D1 {sensor} sensor')
        for name, source in SOURCES.items():
            require(sha(source) == anchor['inputs'][name], f'{source} is not the D1 {name}')
    return 'the five replay inputs of both sensors match the D1 fixture digests'


def self_check():
    """Read-only: the derivation applied to the D1 prototype records equals the D1 reference-off records (the same
    inputs and settings without the prototype switch), and a changed input, setting or driver is refused."""
    for sensor in ('today', 'cyl'):
        off = fixture(sensor, REFERENCE_OFF)
        on = fixture(sensor)
        require(off['inputs'] == on['inputs'], f'{sensor}: D1 inputs differ between the two records')
        _, unit, folder, _, _ = split(off['argv'])
        derived = expected_settings(sensor, unit.split('su2-surf1d1-')[1], folder, off['driver'])
        flags, _, _, env, command = split(off['argv'])
        require(derived[0] == flags + MEMORY_CAP and derived[2] == folder and derived[3] == env and derived[4] == command,
                f'{sensor}: the derivation does not give the reference-off record')
    # Negative cases on a synthetic SC1 folder built from the cyl derivation.
    import tempfile
    refused = {}
    with tempfile.TemporaryDirectory(prefix='prep1-auth-') as temp:
        driver = Path(temp) / DRIVER_NAME
        driver.write_bytes(b'driver')

        def build(change=None):
            run_dir = Path(temp) / 'case' / 'run_SC1'
            if run_dir.exists():
                for path in run_dir.iterdir():
                    path.unlink()
            run_dir.mkdir(parents=True, exist_ok=True)
            anchor = fixture('cyl')
            for name in INPUTS:
                source = SOURCES.get(name, NIGHT / 'QC3/geo/sensor_cyl.bin')
                (run_dir / name).write_bytes(source.read_bytes())
            flags, unit, folder, env, command = expected_settings('cyl', 'SC1', run_dir.resolve(), driver)
            argv = [*flags, f'--unit={unit}', f'--working-directory={folder}',
                    *(f'--setenv={key}={value}' for key, value in reversed(list(env.items()))), *command]
            record = {'extra_env': {}, 'manager_native_env': [], 'label': 'SC1', 'profiled_rank': None,
                      'driver': str(driver), 'driver_sha256': sha(driver), 'inputs': dict(anchor['inputs']),
                      'argv': argv, 'returncode': 0}
            if change:
                change(record, run_dir)
            (run_dir / 'launch.json').write_text(json.dumps(record))
            try:
                check_launch('SC1', run_dir, sha(driver), driver)
                return 'accepted'
            except Refused as error:
                return f'refused: {error}'

        def setenv(key, value):
            def change(record, _):
                record['argv'] = [f'--setenv={key}={value}' if word.startswith(f'--setenv={key}=') else word
                                  for word in record['argv']]
            return change

        assert build() == 'accepted', build()  # the setenv order does not matter, its content does
        cases = {
            'regenerated sensor (both records)': lambda r, d: ((d / 'sensor.bin').write_bytes(b'new'),
                                                               r['inputs'].update({'sensor.bin': sha(d / 'sensor.bin')})),
            'sensor file changed after the run': lambda r, d: (d / 'sensor.bin').write_bytes(b'new'),
            'patch line in run.cfg': lambda r, d: ((d / 'run.cfg').write_bytes((d / 'run.cfg').read_bytes() +
                                                                              b'\nADAP_NATIVE_LOCAL_PATCH= NO\n'),
                                                   r['inputs'].update({'run.cfg': sha(d / 'run.cfg')})),
            'mesh changed': lambda r, d: (d / 'm6.su2').write_bytes(b'mesh'),
            'five ranks': lambda r, d: r.update(argv=[('5' if w == '6' and r['argv'][i - 1] == '-n' else w)
                                                      for i, w in enumerate(r['argv'])]),
            'prototype switch kept': lambda r, d: r['argv'].insert(4, f'--setenv={PROTOTYPE_SWITCH}=1'),
            'probe value': setenv('SU2_NATIVE_FP3_PROBE', '2'),
            'threads': setenv('OMP_NUM_THREADS', '4'),
            'extra env': lambda r, d: r.update(extra_env={'SU2_NATIVE_X': '1'}),
            'profiled rank': lambda r, d: r.update(profiled_rank=4),
            'solver binary': lambda r, d: r.update(argv=r['argv'][:-1] + [f'exec {driver} -h']),
            'other driver digest': lambda r, d: r.update(driver_sha256='0' * 64),
            'no nice': lambda r, d: r.update(argv=[w for w in r['argv'] if w not in ('nice', '19')]),
        }
        for name, change in cases.items():
            refused[name] = build(change)
    accepted = {name: result for name, result in refused.items() if not result.startswith('refused')}
    require(not accepted, f'accepted: {accepted}')
    return f'replay auth self-check passed (D1 derivation = reference-off records for both sensors; {len(refused)} refusals)'


def main(argv):
    try:
        if argv[:1] == ['sources'] and len(argv) == 3:
            print(check_sources(*argv[1:]))
        elif argv[:1] == ['launch'] and len(argv) == 5:
            print(json.dumps(check_launch(argv[1], argv[2], argv[4], argv[3]), sort_keys=True))
        elif argv == ['self-check']:
            print(self_check())
        else:
            print(__doc__, file=sys.stderr)
            return 2
    except (Refused, OSError, ValueError, KeyError, IndexError) as error:
        print(f'REPLAY AUTH REFUSED: {error}', file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
