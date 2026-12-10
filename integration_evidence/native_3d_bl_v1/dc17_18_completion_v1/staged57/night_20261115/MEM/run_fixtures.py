"""MEM focused tests (QC1 gate 5.2 extended): the focused tests on the build-702 test driver.

Copied from GB3/run_fixtures.py; changed: labels (build 702, units su2-mem-fixture-<run>, outputs under
controls/build702) and the MEM unit runs added at the end of the list (the focused set of MEM4/mem4_chain.sh, which
the MEM1..MEM4 scratch chains ran on the staged code): each tag of MEM_BASE and MEM_ADDED at 1 rank (one process, no
mpirun), 2 and 4 ranks (mpirun), plus serial [NativeMesh3D]. [NativeConstructionSweep3D] at 2 and 4 ranks fails also
on the build-701 driver (MEM3 R-26, MEM4 R-33; pre-existing, not a MEM failure): these two runs (PREEXISTING) are run
with both drivers and pass when the return code and the per-rank test-case / assertion counts of the build-702 driver
equal those of the archived build-701 driver (check_no_identity.drivers()['A']); both summaries are in the row.
The GB3 text follows (read GB3 -> MEM, 701 -> 702).
GB3 focused tests (QC1 gate 5.2 extended): the focused tests on the build-701 test driver.

Copied from F1/run_fixtures.py; changed: labels (build 701, units su2-gb3-fixture-<run>, outputs under
controls/build701) and the two GB3 runs added at the end of the list (GB3_PLAN.md 4):
  serial              "[GB3]"                    (the flat containers, PlanarReference, FinitePlaneReference and the
                                                  plane-lift maximum against kept copies of the former code)
  serial              "[.][GB3M6]"               (hidden: the recorded M6 reference of FP0 case B, its planar groups
                                                  against the former construction; SU2_NATIVE_GB3_REFERENCE)
Both run like every other launch with OMPI_MCA_osc=pt2pt (the scratch unit runs without it stopped with
MPI_ERR_WIN, rc 53, before any test: GB3/unit_rerun.sh); GB3_M6 lines are a report. A serial run may now carry
variables (the GB3 M6 run; set in its environment, no mpirun). The F1 text: the run list is PREP1's unchanged, so the
PREP1 runs (the split preparation) and every SURF1A / PORT1A / QC1 run stay focused tests of build 701. The PREP1 text
follows. Each run is (name, ranks, launch, tag, env):
  serial              "[NativePrep1]"            (PREP1: the replicated preparation, one process)
  mpirun -n 1 / 2 / 4 "[NativePrep1MPI]"         (PREP1: the split preparation equals the replicated one; -n 1 runs
                                                  under mpirun on purpose, one rank of a communicator)
  mpirun -n 2 / 4     "[.][NativePrep1M6]"       (hidden: the M6 reference of FP0 case B with
                                                  SU2_NATIVE_PREP1_REFERENCE / _ANGLE=60 / _HAUSD=1e-4, exported to
                                                  every rank; the split preparation equals the serial one on M6)
  serial              "[.][NativeFX2Memo]"       (hidden, existing: the policy memo semantics)
  then the SURF1A runs: serial "[NativeLocalSurf1]", mpirun -n 2 "[NativeLocalSurf1MPI]", serial
  "[NativeLocalCoreSurfaceA]" / "[NativeLocalCoreSurfaceB]", serial "[NativeLocalPatch3D]", mpirun -n 2
  "[NativeLocalPatch3DMPI]", mpirun -n 2 / 4 "[NativeLocalCore3DShift]", "[NativeLocalFocusShift]",
  "[NativeLocalPort1Split]", serial and mpirun -n 2 "[NativeFineBeforeCleanup3D]".
  (G1 runs [NativeMetricCleanupPhase3D] at 1 / 2 / 4 ranks in the scoped set.)
Nice 19, single-threaded libraries, the MPI window option of the replays; every inherited SU2_NATIVE_* variable is
removed, only the M6 runs set their three. Gate: every run exits 0, reports "All tests passed" (rank 0), no "FAILED" and
not "No test cases matched". The rank-0 `PREP1_M6 ` lines (ranks, serial_s, shared_s, work), the PREP1_FIXTURE, SURF1A_FIXTURE, PORT1A_FIXTURE and QC1_FIXTURE lines are a report.
(Codex PREP1 pass 1, blocker 7) The two hidden M6 runs keep the standing job memory gate: each runs in its own
transient user unit (nice 19, MemoryMax=19G, no swap: the containment cap of the memory incident) whose shell writes
the unit's cgroup memory.peak before it exits, and each rank runs under /usr/bin/time (maxrss in KiB = the rank's peak
RSS). Gate of each M6 run: the sum of the rank peaks <= 19073 MiB AND the unit peak <= 19073 MiB (m6_memory_decision;
a missing or extra rank file refuses). The numbers are in the run's `memory` row; the raw files in
controls/build701/m6_memory/<run>/. scratch_chain.sh applies the same wraps and the same decision (--m6-memory).
Output: controls/build701/fixtures.json.

Usage: run_fixtures.py 701 | --self-check   (the self-check prints the command lines only; it runs nothing)
       run_fixtures.py --m6-memory FOLDER RANKS   (the memory decision of one M6 run folder, JSON; exit 0 passed,
                                                   1 over the limit, 2 refused)
"""
from argparse import ArgumentParser
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
sys.path.insert(0, str(HERE))

TMP = HERE.parents[5] / 'integration_evidence/build-integrated-v2/compile-tmp'
M6_ENV = {'SU2_NATIVE_PREP1_REFERENCE': str(NIGHT / 'FP0/cases/B/m6.su2.native_ref'),
          'SU2_NATIVE_PREP1_ANGLE': '60', 'SU2_NATIVE_PREP1_HAUSD': '1e-4'}
# GB3: the hidden M6 unit test reads the recorded M6 reference sidecar of FP0 case B (serial, no memory wrap: it
# loads one reference file; the scratch run measured it, GB3/unit_tests_rerun/time_GB3M6.txt).
GB3_ENV = {'SU2_NATIVE_GB3_REFERENCE': str(NIGHT / 'FP0/cases/B/m6.su2.native_ref')}
SERIAL, MPI = 'serial', 'mpirun'
RUNS = (('prep1', 1, SERIAL, '[NativePrep1]', {}),
        ('prep1_mpi1', 1, MPI, '[NativePrep1MPI]', {}),
        ('prep1_mpi2', 2, MPI, '[NativePrep1MPI]', {}),
        ('prep1_mpi4', 4, MPI, '[NativePrep1MPI]', {}),
        ('prep1_m6_2', 2, MPI, '[.][NativePrep1M6]', M6_ENV),
        ('prep1_m6_4', 4, MPI, '[.][NativePrep1M6]', M6_ENV),
        ('fx2_memo', 1, SERIAL, '[.][NativeFX2Memo]', {}),
        ('surf1', 1, SERIAL, '[NativeLocalSurf1]', {}), ('surf1_mpi2', 2, MPI, '[NativeLocalSurf1MPI]', {}),
        ('surfaceA', 1, SERIAL, '[NativeLocalCoreSurfaceA]', {}),
        ('surfaceB', 1, SERIAL, '[NativeLocalCoreSurfaceB]', {}),
        ('serial', 1, SERIAL, '[NativeLocalPatch3D]', {}), ('patch_mpi2', 2, MPI, '[NativeLocalPatch3DMPI]', {}),
        ('shift2', 2, MPI, '[NativeLocalCore3DShift]', {}), ('shift4', 4, MPI, '[NativeLocalCore3DShift]', {}),
        ('focus2', 2, MPI, '[NativeLocalFocusShift]', {}), ('focus4', 4, MPI, '[NativeLocalFocusShift]', {}),
        ('port1a2', 2, MPI, '[NativeLocalPort1Split]', {}), ('port1a4', 4, MPI, '[NativeLocalPort1Split]', {}),
        ('ord1', 1, SERIAL, '[NativeFineBeforeCleanup3D]', {}),
        ('ord1_mpi2', 2, MPI, '[NativeFineBeforeCleanup3D]', {}),
        ('gb3', 1, SERIAL, '[GB3]', {}),
        ('gb3_m6', 1, SERIAL, '[.][GB3M6]', GB3_ENV))

# MEM: the focused unit tags of MEM4/mem4_chain.sh (BASE, ADDED_MEM3, ADDED_MEM4), each at 1 / 2 / 4 ranks.
MEM_BASE = ('[NativeBoundedExchange]', '[NativeDistributed2D]', '[NativeDistributed3D]', '[NativePartition3D]',
            '[NativePhaseOwnership3D]', '[NativeReassessment3D]', '[NativeBridge3D]', '[NativeMappedReader3D]',
            '[NativeCurrentNormalization3D]', '[NativeReader]', '[AdaptationMPI]', '[NativeEngineHandover3D]')
MEM_ADDED = ('[NativeBidirectionalLength3D]', '[NativeConstructionSweep3D]', '[NativeCollapseFilter3D]',
             '[NativeCoordinateStar3D]', '[NativeCoarsenQualityReturn3D]', '[NativeOversizedStar3D]', '[NativeRepair3D]',
             '[NativeDefault3D]', '[NativeBudget3D]', '[NativeNormalizationPublication3D]',
             '[NativeConstructionHandoff3D]')


def mem_name(tag, ranks):
    return 'mem_' + tag.strip('[]').replace('Native', '').lower() + f'_n{ranks}'


RUNS += tuple((mem_name(tag, ranks), ranks, SERIAL if ranks == 1 else MPI, tag, {})
              for tag in MEM_BASE + MEM_ADDED for ranks in (1, 2, 4))
RUNS += (('mem_mesh3d_n1', 1, SERIAL, '[NativeMesh3D]', {}),)
# Pre-existing failures (MEM3 R-26, MEM4 R-33): decided against the build-701 driver, not by "All tests passed".
PREEXISTING = (mem_name('[NativeConstructionSweep3D]', 2), mem_name('[NativeConstructionSweep3D]', 4))

REPORT_PREFIXES = ('GB3_M6 ', 'PREP1_M6 ', 'PREP1_FIXTURE', 'QC1_FIXTURE', 'PORT1A_FIXTURE', 'SURF1A_FIXTURE', 'ZR1_FIXTURE', 'FP1_FIXTURE')

# (Codex PREP1 pass 1, blocker 7) The memory gate of the hidden M6 runs (here and in scratch_chain.sh, which reads these
# two wraps from this module). The standing job gate: 19073 MiB for the sum of the process peaks; the unit peak too.
JOB_LIMIT_MIB = 19073
# The unit shell: drop inherited SU2_NATIVE_* variables (the M6 variables are set by `env` in the command), run the
# command, then write the unit's own cgroup memory.peak (bytes) to $1 before the unit ends. A failed read fails the run.
UNIT_PEAK_WRAP = ('peak=$1; shift; '
                  'for name in $(env | sed -n "s/^\\(SU2_NATIVE_[A-Za-z0-9_]*\\)=.*/\\1/p"); do unset "$name"; done; '
                  '"$@"; rc=$?; '
                  'cat "/sys/fs/cgroup$(sed -n "s/^0:://p" /proc/self/cgroup)/memory.peak" > "$peak" || rc=125; '
                  'exit $rc')
# One rank: /usr/bin/time writes the rank's maxrss (KiB; its last line) to <$1>.<Open MPI world rank>.
RANK_PEAK_WRAP = 'exec /usr/bin/time -f %M -o "$1.$OMPI_COMM_WORLD_RANK" "$2" "$3"'
UNIT_ENV = ('OMPI_MCA_osc', 'OMP_NUM_THREADS', 'OPENBLAS_NUM_THREADS', 'MKL_NUM_THREADS', 'TMPDIR')


def m6_memory_decision(ranks, rank_peak_kib, unit_peak_bytes):
    """The gate of one M6 run from its raw numbers: {rank: maxrss KiB} of ranks 0..ranks-1 and the unit peak in bytes.
    Passed when the sum of the rank peaks and the unit peak are both <= JOB_LIMIT_MIB."""
    if sorted(rank_peak_kib) != list(range(ranks)):
        raise ValueError(f'rank peaks of ranks {sorted(rank_peak_kib)}, expected 0..{ranks - 1}')
    total = sum(rank_peak_kib.values())
    return {'ranks': ranks, 'rank_peak_kib': {str(rank): rank_peak_kib[rank] for rank in sorted(rank_peak_kib)},
            'ranks_sum_kib': total, 'ranks_sum_mib': round(total / 1024, 3),
            'unit_peak_bytes': unit_peak_bytes, 'unit_peak_mib': round(unit_peak_bytes / 2**20, 3),
            'limit_mib': JOB_LIMIT_MIB,
            'passed': total <= JOB_LIMIT_MIB * 1024 and unit_peak_bytes <= JOB_LIMIT_MIB * 2**20}


def last_integer(path):
    """The last nonempty line of a file as an integer (/usr/bin/time puts 'Command exited with non-zero status N'
    before the value when the rank fails)."""
    lines = [line.strip() for line in Path(path).read_text().splitlines() if line.strip()]
    if not lines or not lines[-1].isdigit():
        raise ValueError(f'{path}: no integer value ({lines[-1:]})')
    return int(lines[-1])


def m6_memory(folder, ranks):
    """The memory decision of one M6 run folder: exactly the files unit_peak and rank.0 .. rank.<ranks-1>."""
    folder = Path(folder)
    names = sorted(path.name for path in folder.iterdir())
    expected = sorted(['unit_peak', *(f'rank.{rank}' for rank in range(ranks))])
    if names != expected:
        raise ValueError(f'{folder}: files {names}, expected {expected}')
    peaks = {rank: last_integer(folder / f'rank.{rank}') for rank in range(ranks)}
    return m6_memory_decision(ranks, peaks, last_integer(folder / 'unit_peak'))


def command_of(driver, ranks, launch, tag, extra, memory=None, unit=None):
    """The environment and the command line of one run (an M6 run exports its three variables to every rank).
    (Codex PREP1 pass 1, blocker 7) With `memory` (a folder; the M6 runs): the run is the capped transient unit `unit`
    whose shell writes memory/unit_peak, and each rank writes its maxrss to memory/rank.<rank>."""
    env = {k: v for k, v in os.environ.items() if not k.startswith('SU2_NATIVE_')}
    env.update(OMPI_MCA_osc='pt2pt', OMP_NUM_THREADS='1', OPENBLAS_NUM_THREADS='1', MKL_NUM_THREADS='1', TMPDIR=str(TMP))
    env.update(extra)
    command = ['nice', '-n', '19', 'timeout', '3600']
    if launch == MPI:
        command += ['mpirun', '--bind-to', 'none', '-n', str(ranks), '-x', 'OMPI_MCA_osc', '-x', 'TMPDIR']
        for name in sorted(extra):
            command += ['-x', name]
    else:  # a serial run gets its variables (GB3_ENV) through `env` only
        assert ranks == 1 and extra in ({}, GB3_ENV), (ranks, tag)
    if memory is None:
        return env, command + [str(driver), tag]
    assert launch == MPI and unit, (launch, unit)
    memory = Path(memory)
    # The unit does not inherit this environment: its variables are set by `env` inside the unit shell.
    variables = [f'{name}={env[name]}' for name in (*UNIT_ENV, *sorted(extra))]
    capped = ['systemd-run', '--user', '--wait', '--collect', '--pipe', '--quiet', '--nice=19',
              '-p', 'MemoryMax=19G', '-p', 'MemorySwapMax=0', f'--unit={unit}', f'--working-directory={TMP}',
              'sh', '-c', UNIT_PEAK_WRAP, 'sh', str(memory / 'unit_peak'), 'env', *variables]
    return env, capped + command + ['sh', '-c', RANK_PEAK_WRAP, 'sh', str(memory / 'rank'), str(driver), tag]


def host():
    """R1 (Codex PREP1 pass 5, blocker 4): the host load and the available memory, sampled before each launch."""
    memory = next((line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines()
                   if line.startswith('MemAvailable:')), None)
    return {'loadavg': Path('/proc/loadavg').read_text().split()[:3], 'mem_available_kib': memory}


def run(driver, ranks, launch, tag, extra, memory=None, unit=None, keep_output=False):
    sampled = host()
    print(f'launch {tag} ranks={ranks} host={json.dumps(sampled)}', flush=True)
    if memory is not None:  # (Codex PREP1 pass 1, blocker 7) a fresh folder for the raw memory numbers
        shutil.rmtree(memory, ignore_errors=True)
        Path(memory).mkdir(parents=True)
    env, command = command_of(driver, ranks, launch, tag, extra, memory, unit)
    result = subprocess.run(command, env=env, capture_output=True, text=True, cwd=TMP, stdin=subprocess.DEVNULL)
    out = result.stdout
    row = {'ranks': ranks, 'launch': launch, 'tag': tag, 'env': extra, 'host_before': sampled,
           'returncode': result.returncode,
           'passed': (result.returncode == 0 and 'All tests passed' in out and 'FAILED' not in out
                      and 'No test cases matched' not in out),
           'report': [line for line in out.splitlines() if line.startswith(REPORT_PREFIXES)],
           'summary': [line for line in out.splitlines() if 'test cases' in line or 'All tests passed' in line][-4:],
           'stderr_tail': result.stderr.splitlines()[-5:]}
    if memory is not None:  # the job memory gate (a refused or missing number fails the run)
        try:
            row['memory'] = m6_memory(memory, ranks)
        except (OSError, ValueError) as error:
            row['memory'] = {'passed': False, 'refused': str(error)}
        row['passed'] = row['passed'] and row['memory']['passed']
    if keep_output:  # MEM: the PREEXISTING decision reads the whole output (removed before the row is written)
        row['_out'], row['_result'] = out, result
    return row


def summary_counts(out):
    """MEM: the rank summaries of one Catch2 output as sorted tuples of numbers ('All tests passed (N assertions in M
    test cases)', 'test cases: 3 | 2 passed | 1 failed', 'assertions: ...'); ANSI colours are removed first."""
    import re
    plain = re.sub(r'\x1b\[[0-9;]*m', '', out)
    lines = [line for line in plain.splitlines() if 'test cases' in line or line.startswith('assertions:')]
    return sorted(tuple(int(n) for n in re.findall(r'\d+', line)) + (line.split()[0],) for line in lines)


def preexisting_row(row, control, control_out, out):
    """MEM: a PREEXISTING run passes when the build-702 return code and summaries equal the build-701 driver's."""
    row.update(preexisting=True, control_returncode=control.returncode, control_summary=summary_counts(control_out),
               candidate_summary=summary_counts(out))
    row['passed'] = (row['returncode'] == control.returncode and bool(row['candidate_summary'])
                     and row['candidate_summary'] == row['control_summary'])
    return row


def main():
    from check_no_identity import LABEL, drivers  # noqa: E402  (the build-701 driver as build_fp3 authenticates it)
    for value in (M6_ENV['SU2_NATIVE_PREP1_REFERENCE'], GB3_ENV['SU2_NATIVE_GB3_REFERENCE']):
        assert Path(value).is_file(), value
    driver, digest = drivers()['B']
    control_driver, control_digest = drivers()['A']  # MEM: the build-701 driver of the PREEXISTING runs
    print(f'MEM focused tests start host={json.dumps(host())}', flush=True)  # R1: the step's own start
    record = {'build': LABEL, 'gate': 'MEM focused tests (GB3 list plus the MEM unit runs at 1 / 2 / 4 ranks; '
                                      '[NativeConstructionSweep3D] at 2 / 4 ranks decided against the build-701 '
                                      'driver as pre-existing; the GB3 text: the GB3 tags [GB3] and hidden [.][GB3M6] serial, plus the F1 list unchanged: QC1_PLAN.md 5.2 plus the PREP1 tags [NativePrep1], '
                                      '[NativePrep1MPI] at 1 / 2 / 4 ranks, [.][NativePrep1M6] at 2 / 4 ranks, '
                                      '[.][NativeFX2Memo], and every SURF1A run)',
              'driver': str(driver), 'driver_sha256': digest, 'control_driver': str(control_driver),
              'control_driver_sha256': control_digest, 'preexisting': list(PREEXISTING), 'runs': {}}
    for name, ranks, launch, tag, extra in RUNS:
        if extra == M6_ENV:  # (Codex PREP1 pass 1, blocker 7) capped unit, unit peak and rank peaks recorded
            memory = HERE / f'controls/build{LABEL}/m6_memory/{name}'
            row = run(driver, ranks, launch, tag, extra, memory, f'su2-mem-fixture-{name}')
        elif name in PREEXISTING:  # MEM: both drivers, the same command line
            row = run(driver, ranks, launch, tag, extra, keep_output=True)
            control = run(control_driver, ranks, launch, tag, extra, keep_output=True)
            row = preexisting_row(row, control['_result'], control.pop('_out'), row.pop('_out'))
            row.pop('_result')
        else:
            row = run(driver, ranks, launch, tag, extra)
        record['runs'][name] = row
        print(f"{name}: {'passed' if row['passed'] else 'FAILED'} rc={row['returncode']} {row['summary'][-1:]}"
              f"{' memory ' + json.dumps(row['memory']) if 'memory' in row else ''}", flush=True)
    record['passed'] = all(row['passed'] for row in record['runs'].values())
    out = HERE / f'controls/build{LABEL}/fixtures.json'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
    print(f"MEM focused tests {'PASSED' if record['passed'] else 'FAILED'}: {out}", flush=True)
    return record['passed']


def memory_self_check():
    """(Codex PREP1 pass 1, blocker 7) The M6 memory decision on synthetic files: within the limit passes (the limit
    itself included); a rank sum or a unit peak over 19073 MiB fails; a missing, extra or unreadable file refuses."""
    limit_kib, limit_bytes = JOB_LIMIT_MIB * 1024, JOB_LIMIT_MIB * 2**20
    cases = (('within', {0: '1000000', 1: 'Command exited with non-zero status 1\n2000000'}, str(4 * 2**30), True),
             ('at the limit', {0: str(limit_kib - 5), 1: '5'}, str(limit_bytes), True),
             ('rank sum over', {0: str(limit_kib - 5), 1: '6'}, str(2**30), False),
             ('unit peak over', {0: '1000', 1: '1000'}, str(limit_bytes + 1), False),
             ('rank 1 missing', {0: '1000'}, '1000', None),
             ('extra rank 2', {0: '1000', 1: '1000', 2: '1000'}, '1000', None),
             ('no value', {0: '1000', 1: 'Command terminated by signal 9'}, '1000', None),
             ('empty unit peak', {0: '1000', 1: '1000'}, '', None))
    with tempfile.TemporaryDirectory(prefix='mem-m6-memory-') as temp:
        for name, ranks, unit, expected in cases:
            folder = Path(temp) / name.replace(' ', '_')
            folder.mkdir()
            for rank, text in ranks.items():
                (folder / f'rank.{rank}').write_text(text + '\n')
            (folder / 'unit_peak').write_text(unit + '\n')
            try:
                passed = m6_memory(folder, 2)['passed']
            except ValueError:
                passed = None
            assert passed is expected, (name, passed, expected)
    print(f'M6 memory decision: {len(cases)} synthetic cases (pass, limit, rank sum over, unit peak over, missing / '
          'extra / unreadable files refused).')


def self_check():
    """Dry: the command lines (no process starts). The M6 runs carry the three variables and -x for each; serial runs
    never use mpirun; the PREP1 -n 1 run does; no inherited SU2_NATIVE_* variable survives. (Codex PREP1 pass 1,
    blocker 7) The M6 runs are capped units with the unit-peak and rank-peak wraps; the memory decision is checked."""
    os.environ['SU2_NATIVE_LEAK'] = '1'
    names = [name for name, *_ in RUNS]
    assert len(names) == len(set(names))
    m6_runs = 0
    for name, ranks, launch, tag, extra in RUNS:
        memory = Path('/memory') / name if extra == M6_ENV else None
        env, command = command_of(Path('/driver'), ranks, launch, tag, extra, memory,
                                  f'su2-mem-fixture-{name}' if memory else None)
        assert 'SU2_NATIVE_LEAK' not in env
        assert ('mpirun' in command) == (launch == MPI), name
        if extra:
            # MPI runs export each variable with -x; a serial run (GB3 M6) carries it in its environment only
            assert all(env[k] == v and (launch == SERIAL or k in command) for k, v in extra.items()), name
        if memory is not None:
            m6_runs += 1
            assert command[:2] == ['systemd-run', '--user'] and 'MemoryMax=19G' in command, name
            assert 'MemorySwapMax=0' in command and '--nice=19' in command, name
            assert command.count(UNIT_PEAK_WRAP) == 1 and command.count(RANK_PEAK_WRAP) == 1, name
            assert all(f'{k}={v}' in command for k, v in extra.items()), name  # set inside the unit
            assert command[-3:] == [str(memory / 'rank'), '/driver', tag], name
        else:
            assert 'systemd-run' not in command, name
        shown = command[command.index('timeout') + 2:]
        print(f"{name:12s} {' '.join(shown)}{'  env ' + ' '.join(f'{k}={v}' for k, v in extra.items()) if extra else ''}"
              f"{'  [capped unit, memory gate]' if memory is not None else ''}")
    assert m6_runs == 2, m6_runs
    assert [r[2] for r in RUNS if r[0] == 'prep1_mpi1'] == [MPI]
    gb3 = {name: (ranks, launch, tag, extra) for name, ranks, launch, tag, extra in RUNS if name.startswith('gb3')}
    assert gb3 == {'gb3': (1, SERIAL, '[GB3]', {}), 'gb3_m6': (1, SERIAL, '[.][GB3M6]', GB3_ENV)}, gb3
    env, command = command_of(Path('/driver'), 1, SERIAL, '[.][GB3M6]', GB3_ENV)
    assert env['OMPI_MCA_osc'] == 'pt2pt' and env['SU2_NATIVE_GB3_REFERENCE'] == GB3_ENV['SU2_NATIVE_GB3_REFERENCE']
    assert command[-2:] == ['/driver', '[.][GB3M6]'] and 'mpirun' not in command, command
    memory_self_check()
    mem_runs = [name for name, *_ in RUNS if name.startswith('mem_')]
    assert len(mem_runs) == 3 * (len(MEM_BASE) + len(MEM_ADDED)) + 1 and len(PREEXISTING) == 2
    assert all(name in mem_runs for name in PREEXISTING) and all(r[2] == MPI for r in RUNS if r[0] in PREEXISTING)
    fail2 = 'test cases:   3 | 2 passed | 1 failed\nassertions: 346 | 345 passed | 1 failed\n'
    fail2b = 'test cases:   3 | 2 passed | 1 failed\nassertions: 334 | 333 passed | 1 failed\n'
    assert summary_counts('\x1b[0;37m' + fail2 + fail2b) == summary_counts(fail2b + fail2)
    assert summary_counts(fail2) != summary_counts(fail2b)
    Result = type('Result', (), {})
    control = Result()
    control.returncode = 1
    assert preexisting_row({'returncode': 1}, control, fail2 + fail2b, fail2b + fail2)['passed']
    assert not preexisting_row({'returncode': 1}, control, fail2 + fail2b, fail2 + fail2)['passed']
    assert not preexisting_row({'returncode': 0}, control, fail2, fail2)['passed']
    print(f'MEM: {len(mem_runs)} MEM unit runs; PREEXISTING {list(PREEXISTING)} decided by equal rc and summaries '
          '(synthetic equal / different / rc cases).')
    print(f'run_fixtures self-check passed: {len(RUNS)} runs; M6 env exported; -n 1 under mpirun; no leaked variable; '
          f'the {m6_runs} M6 runs capped with the {JOB_LIMIT_MIB} MiB memory gate.')
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', nargs='?', type=int)
    parser.add_argument('--self-check', action='store_true')
    parser.add_argument('--m6-memory', nargs=2, metavar=('FOLDER', 'RANKS'))
    args = parser.parse_args()
    if args.self_check:
        raise SystemExit(not self_check())
    if args.m6_memory:  # (Codex PREP1 pass 1, blocker 7) used by scratch_chain.sh after each M6 run
        try:
            decision = m6_memory(args.m6_memory[0], int(args.m6_memory[1]))
        except (OSError, ValueError) as error:
            print(f'M6 MEMORY REFUSED: {error}', file=sys.stderr)
            raise SystemExit(2)
        print(json.dumps(decision, sort_keys=True))
        raise SystemExit(0 if decision['passed'] else 1)
    assert args.label == 702, 'MEM checks build702'
    raise SystemExit(not main())
