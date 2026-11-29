"""CAP1 wiring checks and flat-cap census of a terminal CL5 case (design CAP1 section 4 gate 6; read-only)."""

from argparse import ArgumentParser
import glob
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[5]
sys.path.insert(0, str(REPO / 'reviewer_handoff/scripts/s13'))
CLASSES = ('deferred', 'open', 'oversize', 'blocked', 'memory', 'tensor', 'progress', 'prepare', 'exact')
ERRORS = ('Native local core cap repair changed the boundary.', 'Native local core cap repair was not written back.')
END = 'NATIVE3D_TIMER_SUMMARY root=remesh boundary=final'


STAMP = re.compile(r'(?:[A-Z][a-z]{2} [A-Z][a-z]{2} +\d+ \d\d:\d\d:\d\d \d{4})?<stdout>:')


def stream_parts(path):
    """Rebuild the rank's rows: mpirun timestamps cut long writes, so a cut row continues in a later chunk."""
    text = open(path, errors='replace').read()
    if '<stdout>:' not in text:
        yield from text.splitlines()
        return
    pending = ''
    for chunk in STAMP.split(text):
        for piece in chunk.split('\n'):
            if not piece:
                continue
            # A cut core row continues in the next chunk until its last field has arrived.
            unfinished = pending.startswith('NATIVE3D_LOCAL_CORE ') and 'cap_left_exact=' not in pending
            if pending and (unfinished or piece[0].islower()):
                pending += piece
                continue
            if pending:
                yield pending
            pending = piece
    if pending:
        yield pending


def rows(case):
    """Per event and rank: the core pass rows and the accepted cap splits, split at each remesh end."""
    core, caps, errors = {}, {}, []
    for path in sorted(glob.glob(str(case / 'rank_output/1/rank.*/std*'))):
        event = 1
        for line in open(path, errors='replace'):
            errors += [text for text in ERRORS if text in line]
        for part in stream_parts(path):
            if True:
                if part.startswith('NATIVE3D_LOCAL_CORE '):
                    fields = dict(re.findall(r'(\w+)=(\S+)', part))
                    core.setdefault(event, []).append(fields)
                elif part.startswith('NATIVE3D_LOCAL_CAP '):
                    caps.setdefault(event, []).append(dict(re.findall(r'(\w+)=(\S+)', part)))
                elif part.startswith(END):
                    event += 1
    return core, caps, errors


def check(case):
    core, caps, errors = rows(case)
    result = {'errors': errors, 'events': {}, 'failures': []}
    if errors:
        result['failures'].append({'check': 'runtime cap errors', 'lines': errors})
    for event in sorted(core):
        incomplete = [row for row in core[event] if row.get('applicable') == '1' and 'cap_left_exact' not in row]
        passes = [row for row in core[event] if 'cap_left_exact' in row]
        if incomplete:
            result['failures'].append({'check': f'event {event} core rows without cap fields', 'rows': incomplete[:2]})
        splits = sum(int(row['cap_splits']) for row in passes)
        bad = [row for row in passes if int(row['caps_out']) != sum(int(row['cap_left_' + c]) for c in CLASSES)]
        result['events'][event] = {
            'pass_rows': len(passes), 'cap_splits': splits,
            'caps_in': sum(int(row['caps_in']) for row in passes),
            'caps_out': sum(int(row['caps_out']) for row in passes),
            'junction_low': sum(int(row['junction_low']) for row in passes),
            'left': {c: sum(int(row['cap_left_' + c]) for row in passes) for c in CLASSES},
            'named_splits': len(caps.get(event, [])), 'residual_sum_failures': len(bad)}
        if bad:
            result['failures'].append({'check': f'event {event} caps_out != sum of classes', 'rows': bad[:3]})
    if result['events'].get(1, {}).get('cap_splits', 0) < 1:
        result['failures'].append({'check': 'event 1 has no cap split'})
    result['caps_rows'] = caps
    return result


def census(case, events):
    import cap_replay3 as replay
    out = {}
    for k in events:
        mesh = case / f'adapted_mesh_adap_{k:05d}.su2'
        metric = case / f'restart_flow_adap_{k:05d}.dat'
        if not (mesh.is_file() and metric.is_file()):
            out[k] = 'not available'
            continue
        rows_k = replay.run(str(mesh), str(metric))
        flat = [r for r in rows_k if r['kind'] == 'cap']
        out[k] = {'flat_caps_below_1.5': len(flat), 'below_1': sum(r['margin'] < 1 for r in flat),
                  'junction_low': sum(r['kind'] == 'nonflat_low' for r in rows_k)}
    return out


def named(case, caps):
    """Report only: how many named repair points are present in the published mesh of their event."""
    import numpy as np
    sys.path.insert(0, str(REPO / 'TestCases/adaptation/capability'))
    import capcheck
    out = {}
    for event, splits in caps.items():
        mesh = case / f'adapted_mesh_adap_{event:05d}.su2'
        if not mesh.is_file():
            continue
        points = capcheck.read_su2(str(mesh)).P
        present = 0
        for row in splits:
            x = np.array([float(v) for v in row['x'].split(',')])
            present += bool(np.min(np.max(np.abs(points - x), axis=1)) <= 1e-9 * max(1, np.max(np.abs(x))))
        out[event] = {'named': len(splits), 'point_present': present}
    return out


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('case', type=Path)
    parser.add_argument('--census', action='store_true')
    args = parser.parse_args()
    result = check(args.case)
    result['named_in_published'] = named(args.case, result.pop('caps_rows'))
    if args.census:
        result['census'] = census(args.case, (1, 2, 3, 4))
    result['passed'] = not result['failures']
    print(json.dumps(result, indent=1, default=str))
