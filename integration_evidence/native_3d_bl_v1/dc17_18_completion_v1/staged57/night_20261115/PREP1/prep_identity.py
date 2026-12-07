"""PREP1 scratch identity of the preparation (PREP1_PLAN.md, scratch check): a frozen G5 event-1 replay of the staged
code (PREP1/run_<label>) against the SURF1A replay of the same inputs (SURF1A/run_<label>, build-698 code, sealed in
reference_streams.json of this folder and bound to the committed SURF1A/scratch_result.json).

Gate (exit 0 only when all hold; 1 = an identity difference; 2 = a missing, unauthenticated or malformed input):
  (a) rank 0: the lines `Native3D curved mobility: ...` (they carry setup_work, the preparation work counter) are
      identical, in order, and there is at least one;
  (b) every rank 0-5: the NATIVE3D_TIMER rows root=remesh phase=preparation of operation=mobility_policy and
      operation=geometry_preparation, as the ordered list (boundary, operation, calls), are identical (each operation
      present at least once per rank);
  (c) every rank 0-5: geometry_bad of the hand-over rows NATIVE3D_STAGE stage=length_collapse_exit, in order, is
      identical (at least one row per rank).
Report only (never a gate): the exclusive seconds of the preparation operations mobility_policy, geometry_preparation
and communication at boundary=construction_entry (first row per rank) beside the reference, and their difference.
Rows are read with rank_rows (copied from SURF1A/pp1/analyse_pp1.py): every mpirun timestamp prefix is removed wherever
it stands and a row start inside a line begins a new row.

Usage:
  prep_identity.py check LABEL RUN_DIR      JSON decision on stdout (LABEL ST1 or SC1; reference SURF1A/run_LABEL)
  prep_identity.py seal                     writes reference_streams.json once (read-only on SURF1A)
  prep_identity.py --self-check             synthetic streams only (and the sealed reference when present)
"""
import hashlib
import json
import math
from pathlib import Path
import re
import sys
import tempfile

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
SURF1A = NIGHT / 'SURF1A'
SURF1A_SCRATCH = SURF1A / 'scratch_result.json'  # committed; binds the SURF1A replays' launch records and meshes
SURF1A_SCRATCH_SHA = '377c79b3a95ed17998df6ecddfbbb0c6e600dd7348e632f097a734c2b420dcc6'
SEALED = HERE / 'reference_streams.json'
RANKS = tuple(range(6))
LABELS = ('ST1', 'SC1')
EXPECTED_MESH = {'ST1': '3ef2a8ae6d40b407b2b4224c9aff04863eead8e1f383db00908564f81caff7f9',
                 'SC1': 'a667a6c1e2671eb9021c9e225375d02cfe86e3f4a57f63b01d3a7207f15aabb8'}
GATED_OPS = ('mobility_policy', 'geometry_preparation')
REPORT_OPS = ('mobility_policy', 'geometry_preparation', 'communication')
MOBILITY = 'Native3D curved mobility:'
MESH = 'frozen_geometry_accepted.su2'


class Refused(Exception):
    """A missing, unauthenticated or malformed input (exit 2), never an identity verdict."""


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def fields(row):
    return dict(re.findall(r'(\w+)=(\S+)', row))


# ---- copied from SURF1A/pp1/analyse_pp1.py (rank_rows and its prefix) -------------------------------------------------
PREFIX = re.compile(r'[A-Z][a-z]{2} [A-Z][a-z]{2} +\d+ \d\d:\d\d:\d\d \d{4}<stdout>:')


def stream_path(case, rank):
    return Path(case) / 'rank_output' / '1' / f'rank.{rank}' / 'stdout'


def rank_rows(case, rank):
    """The NATIVE rows of one rank stream (analyse_gb1.py): every mpirun timestamp prefix is removed wherever it
    stands, a row start inside a line begins a new row, a line that does not start a row continues the previous one."""
    path = stream_path(case, rank)
    if not path.is_file():
        return []
    rows, current = [], None
    text = re.sub(r'(?<=\S)(?=NATIVE3D_[A-Z0-9_]+ (?:rank|root|stage)=)', '\n',
                  PREFIX.sub('', path.read_text(errors='replace')))
    for body in text.splitlines():
        if body.startswith('NATIVE'):
            if current is not None:
                rows.append(current)
            current = body
        elif current is not None:
            current += body
    if current is not None:
        rows.append(current)
    return rows
# ----------------------------------------------------------------------------------------------------------------------


def mobility_lines(case, rank=0):
    """The `Native3D curved mobility:` lines of one rank stream of a run folder."""
    return mobility_of_stream(stream_path(case, rank))


def mobility_of_stream(path):
    """The `Native3D curved mobility:` lines of one stdout stream, in order: prefixes removed wherever they stand, each
    line cut at a following NATIVE3D_ row start (a row printed on the same physical line)."""
    path = Path(path)
    if not path.is_file():
        return []
    text = re.sub(r'(?<=\S)(?=NATIVE3D_[A-Z0-9_]+ (?:rank|root|stage)=)', '\n',
                  PREFIX.sub('', path.read_text(errors='replace')))
    found = []
    for line in text.splitlines():
        start = line.find(MOBILITY)
        while start >= 0:
            piece = line[start:]
            following = piece.find(MOBILITY, len(MOBILITY))
            if following >= 0:
                piece = piece[:following]
            found.append(piece.strip())
            start = line.find(MOBILITY, start + len(MOBILITY))
    return found


def preparation(case, rank):
    """One rank: the gated (boundary, operation, calls) rows, the hand-over geometry_bad list and the report seconds."""
    timer, handover, seconds = [], [], {}
    for row in rank_rows(case, rank):
        if row.startswith('NATIVE3D_TIMER '):
            f = fields(row)
            if f.get('root') != 'remesh' or f.get('phase') != 'preparation' or f.get('rank') != str(rank):
                continue
            if f.get('operation') in GATED_OPS:
                if 'calls' not in f or 'boundary' not in f:
                    raise Refused(f'{stream_path(case, rank)}: a preparation timer row without calls / boundary: {row[:160]}')
                timer.append((f['boundary'], f['operation'], f['calls']))
            if f.get('boundary') == 'construction_entry' and f.get('operation') in REPORT_OPS:
                try:
                    seconds.setdefault(f['operation'], float(f['exclusive_seconds']))
                except (KeyError, ValueError):
                    seconds.setdefault(f['operation'], math.nan)
        elif row.startswith('NATIVE3D_STAGE ') and ' stage=length_collapse_exit ' in f' {row} ':
            f = fields(row)
            if f.get('rank') not in (None, str(rank)):
                continue
            if 'geometry_bad' not in f:
                raise Refused(f'{stream_path(case, rank)}: a hand-over row without geometry_bad: {row[:160]}')
            handover.append(f['geometry_bad'])
    return timer, handover, seconds


def read_case(case):
    """Every rank of one run folder, or Refused when a stream or a gated row is missing."""
    case = Path(case)
    missing = [rank for rank in RANKS if not stream_path(case, rank).is_file()]
    if missing:
        raise Refused(f'{case}: rank streams missing for ranks {missing}')
    ranks = {}
    for rank in RANKS:
        timer, handover, seconds = preparation(case, rank)
        operations = {operation for _, operation, _ in timer}
        if operations != set(GATED_OPS):
            raise Refused(f'{case} rank {rank}: preparation timer operations {sorted(operations)}, expected {GATED_OPS}')
        if not handover:
            raise Refused(f'{case} rank {rank}: no NATIVE3D_STAGE stage=length_collapse_exit row')
        ranks[rank] = {'timer': timer, 'handover': handover, 'seconds': seconds}
    mobility = mobility_lines(case, 0)
    if not mobility:
        raise Refused(f'{case} rank 0: no "{MOBILITY}" line')
    if not all(re.search(r'\ssetup_work=\d+(\s|$)', line) for line in mobility):
        raise Refused(f'{case} rank 0: a mobility line without setup_work: {mobility}')
    return {'mobility': mobility, 'ranks': ranks,
            'mobility_other_ranks': {rank: mobility_lines(case, rank) for rank in RANKS[1:]}}


def compare(candidate, reference):
    """The decision of (a), (b), (c) and the seconds report of two read cases."""
    differences = []
    if candidate['mobility'] != reference['mobility']:
        differences.append({'check': 'a', 'rank': 0, 'candidate': candidate['mobility'],
                            'reference': reference['mobility']})
    for rank in RANKS:
        mine, theirs = candidate['ranks'][rank], reference['ranks'][rank]
        if mine['timer'] != theirs['timer']:
            first = next((index for index, (a, b) in enumerate(zip(mine['timer'], theirs['timer'])) if a != b),
                         min(len(mine['timer']), len(theirs['timer'])))
            differences.append({'check': 'b', 'rank': rank, 'first_row': first,
                                'candidate': mine['timer'][first:first + 2], 'reference': theirs['timer'][first:first + 2],
                                'rows': [len(mine['timer']), len(theirs['timer'])]})
        if mine['handover'] != theirs['handover']:
            differences.append({'check': 'c', 'rank': rank, 'candidate': mine['handover'],
                                'reference': theirs['handover']})
    seconds = {}
    for rank in RANKS:
        row = {}
        for operation in REPORT_OPS:
            new = candidate['ranks'][rank]['seconds'].get(operation)
            old = reference['ranks'][rank]['seconds'].get(operation)
            delta = None if new is None or old is None else round(new - old, 6)
            row[operation] = {'candidate': new, 'reference': old, 'difference': delta}
        seconds[str(rank)] = row
    return {'identical': not differences, 'differences': differences, 'first_difference': differences[0] if differences
            else None, 'preparation_seconds_report': seconds,
            'mobility_lines': candidate['mobility'],
            'timer_rows_per_rank': {str(rank): len(candidate['ranks'][rank]['timer']) for rank in RANKS},
            'handover_geometry_bad': {str(rank): candidate['ranks'][rank]['handover'] for rank in RANKS}}


def reference_files(label):
    folder = SURF1A / f'run_{label}'
    return folder, [folder / 'launch.json', folder / MESH, *(stream_path(folder, rank) for rank in RANKS)]


def seal():
    """Write reference_streams.json once: the digests of each SURF1A reference replay's launch record, mesh and six rank
    streams, after checking the launch record and mesh against the committed SURF1A scratch receipt."""
    if SEALED.exists():
        raise Refused(f'{SEALED} exists (sealed once)')
    scratch = authenticated_scratch()
    record = {'note': 'PREP1 scratch identity references: the SURF1A scratch replays of the build-698 code (same five '
                      'inputs as the PREP1 replays). Launch record and mesh bound to SURF1A/scratch_result.json.',
              'surf1a_scratch_result': {'path': str(SURF1A_SCRATCH), 'sha256': SURF1A_SCRATCH_SHA}, 'replays': {}}
    for label in LABELS:
        folder, files = reference_files(label)
        assert sha(folder / 'launch.json') == scratch['launch_sha256'][label], label
        assert sha(folder / MESH) == scratch['replay_meshes'][label] == EXPECTED_MESH[label], label
        read_case(folder)  # every gated row is present
        record['replays'][label] = {'folder': str(folder), 'files': {str(path): sha(path) for path in files}}
    SEALED.write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
    return record


def authenticated_scratch():
    if sha(SURF1A_SCRATCH) != SURF1A_SCRATCH_SHA:
        raise Refused(f'{SURF1A_SCRATCH} is not the pinned SURF1A scratch receipt')
    scratch = json.loads(SURF1A_SCRATCH.read_text())
    if not scratch.get('passed'):
        raise Refused('the SURF1A scratch receipt is not passed')
    return scratch


def reference(label):
    """The SURF1A reference replay of `label`, every pinned file unchanged."""
    if label not in LABELS:
        raise Refused(f'{label}: not one of {LABELS}')
    if not SEALED.is_file():
        raise Refused(f'{SEALED} missing (run `prep_identity.py seal` once)')
    authenticated_scratch()
    sealed = json.loads(SEALED.read_text())
    if sealed['surf1a_scratch_result']['sha256'] != SURF1A_SCRATCH_SHA:
        raise Refused('reference_streams.json names another SURF1A scratch receipt')
    folder, files = reference_files(label)
    pins = sealed['replays'][label]['files']
    if sorted(pins) != sorted(map(str, files)):
        raise Refused(f'{label}: the sealed file list differs')
    for path, digest in pins.items():
        if not Path(path).is_file() or sha(path) != digest:
            raise Refused(f'{path} differs from reference_streams.json')
    return folder, pins


def check(label, run_dir):
    folder, pins = reference(label)
    run_dir = Path(run_dir).resolve()
    if run_dir.name != f'run_{label}':
        raise Refused(f'{run_dir}: not the folder of {label}')
    result = compare(read_case(run_dir), read_case(folder))
    result.update(label=label, run=str(run_dir), reference=str(folder), reference_pins=pins,
                  sealed_reference_sha256=sha(SEALED),
                  candidate_streams={str(stream_path(run_dir, rank)): sha(stream_path(run_dir, rank)) for rank in RANKS},
                  passed=result['identical'])
    return result


def synthetic_case(root, label, mobility='setup_work=181938600', calls='3', bad='0', extra_line=None, glue=False,
                   drop=None):
    """Six stamped rank streams as mpirun writes them (a stamp inside a row too)."""
    case = Path(root) / f'run_{label}'
    stamp = 'Sun Dec  6 19:30:43 2026<stdout>:'
    for rank in RANKS:
        lines = [f'{stamp}\x1b[0mNATIVE3D_PARTITION rank={rank} parts=6']
        if rank == 0:
            text = f'Native3D curved mobility: protected_edges=674 corners=2 {mobility}'
            if glue:  # the mobility line and a row on one physical line, and a row split by a second stamp
                lines.append(f'{stamp}{text}NATIVE3D_PARTITION rank=0 parts=6')
            else:
                lines.append(f'{stamp}{text}')
        for boundary in ('length_collapse_exit', 'construction_entry', 'exit', 'final'):
            for operation, count, seconds in (('import', '16735', '7.0'), ('mobility_policy', calls, '16.3'),
                                              ('geometry_preparation', '1', '13.3'), ('communication', '257', '7.9')):
                if drop == (rank, operation):
                    continue
                row = (f'NATIVE3D_TIMER root=remesh boundary={boundary} rank={rank} phase=preparation '
                       f'operation={operation} calls={count} inclusive_call_seconds=1 exclusive_seconds={seconds}')
                if operation == 'geometry_preparation' and rank == 2:  # a row flushed in two pieces
                    row = row[:40] + stamp + row[40:]
                lines.append(f'{stamp}{row}')
            if boundary == 'length_collapse_exit' and drop != (rank, 'handover'):
                lines.append(f'{stamp}NATIVE3D_STAGE rank={rank} stage=length_collapse_exit phase=construction '
                             f'cells=10 geometry_bad={bad if rank == 3 else "0"} q_debt=0')
        if extra_line:
            lines.append(f'{stamp}{extra_line}')
        path = stream_path(case, rank)
        path.parent.mkdir(parents=True)
        path.write_text('\n'.join(lines) + '\n')
    return case


def self_check():
    with tempfile.TemporaryDirectory(prefix='prep1-identity-') as temp:
        base = read_case(synthetic_case(Path(temp) / 'ref', 'ST1'))
        assert len(base['ranks'][0]['timer']) == 8 and base['mobility'][0].endswith('setup_work=181938600')
        assert base['ranks'][2]['timer'] == base['ranks'][0]['timer'], 'a stamp inside a row must be removed'
        same = compare(read_case(synthetic_case(Path(temp) / 'same', 'ST1', glue=True)), base)
        assert same['identical'], same['first_difference']
        cases = {'setup_work': ({'mobility': 'setup_work=181938601'}, 'a'),
                 'mobility_policy calls': ({'calls': '4'}, 'b'),
                 'hand-over geometry_bad on rank 3': ({'bad': '2'}, 'c')}
        for name, (change, kind) in cases.items():
            result = compare(read_case(synthetic_case(Path(temp) / name.replace(' ', '_'), 'ST1', **change)), base)
            assert not result['identical'] and result['first_difference']['check'] == kind, (name, result)
        # a report-only change (the exclusive seconds) is never a gate
        bumped = synthetic_case(Path(temp) / 'seconds', 'ST1')
        for rank in RANKS:
            path = stream_path(bumped, rank)
            path.write_text(path.read_text().replace('exclusive_seconds=16.3', 'exclusive_seconds=1.0'))
        result = compare(read_case(bumped), base)
        assert result['identical'] and result['preparation_seconds_report']['0']['mobility_policy']['difference'] == -15.3
        # missing rows refuse (never read as identical)
        for name, change in (('no geometry_preparation', {'drop': (5, 'geometry_preparation')}),
                             ('no hand-over', {'drop': (1, 'handover')}),
                             ('no setup_work', {'mobility': 'setup=1'})):
            try:
                read_case(synthetic_case(Path(temp) / name.replace(' ', '_'), 'ST1', **change))
            except Refused:
                continue
            raise AssertionError(f'{name} must refuse')
        short = synthetic_case(Path(temp) / 'short', 'ST1')
        stream_path(short, 4).unlink()
        try:
            read_case(short)
            raise AssertionError('five streams must refuse')
        except Refused:
            pass
    sealed = 'not written'
    if SEALED.is_file():
        for label in LABELS:
            folder, _ = reference(label)
            read_case(folder)
        sealed = f'verified ({", ".join(LABELS)} against {SURF1A_SCRATCH.name} {SURF1A_SCRATCH_SHA[:12]})'
    print('prep identity self-check passed: stamped / glued synthetic streams compare identical; setup_work (a), '
          'mobility calls (b) and hand-over geometry_bad (c) differences fail; a seconds change is a report only; a '
          f'missing operation, hand-over row, setup_work field or stream refuses. Sealed references: {sealed}.')
    return True


def main(argv):
    try:
        if argv[:1] == ['check'] and len(argv) == 3:
            result = check(argv[1], argv[2])
            print(json.dumps(result, indent=1, sort_keys=True))
            return 0 if result['passed'] else 1
        if argv == ['seal']:
            record = seal()
            print(f'sealed {SEALED} ({", ".join(record["replays"])})')
            return 0
        if argv == ['--self-check']:
            return 0 if self_check() else 1
        print(__doc__, file=sys.stderr)
        return 2
    except (Refused, OSError, ValueError, KeyError, AssertionError) as error:
        print(f'PREP IDENTITY REFUSED: {type(error).__name__}: {error}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
