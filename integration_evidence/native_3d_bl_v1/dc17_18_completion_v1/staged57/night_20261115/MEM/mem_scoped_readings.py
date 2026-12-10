"""MEM: the scoped G2 / GQ controls re-decided under the MEM report rule (MEM_READINGS.txt RM-2).

The scoped standing set (run_controls_runtime.py, DEF1's prefix_control) compares the G2 and GQ captures of build 702
with their FP2-P3 references by N22/compare_prefix.py compare_cases part C. MEM1 / MEM2 change, on purpose, the fields
of mem_rule.MEM_FIELDS (modelled bytes and collective counters), so these comparisons are expected to fail on exactly
those fields. This script repeats the SAME comparison (same function, same part C, same reference and candidate case
folders, read from the control's case summary) after removing the MEM fields from both sides, through the comparator's
own parse_case:
  - the plain integer rows (row.marker = tag): the MEM fields of that tag are removed;
  - the modelled-storage rows (NATIVE3D_STORAGE dicts): native_peak_bytes is removed;
  - timer rows and ownership evaluations: unchanged (MEM changes no timer call and no decision).
A control is re-decided as passed only when its capture passed (stop reason <gate>_prefix_passed and the
first-collapse receipt passed) and the repeated comparison passes. Every other part of step1_scoped.json must have
passed. Output: controls/build702/mem_scoped_readings.json, with the removed values that differ (per stream, field).
Exit 0 when the scoped set passes with readings, 1 otherwise, 2 when refused.
(RM-9 harness correction, 2026-12-10) Two stops without a re-decision, each with its own message and no traceback:
  - no step1_scoped.json (the scoped set stopped on a measurement error before sealing its parts): exit 1, nothing
    written;
  - a part other than G2 / GQ did not pass: the record is written with passed false and decided_by 'not re-decided'
    (G2 / GQ are not compared again), exit 1.

Usage: mem_scoped_readings.py 702 | --self-check
"""

from argparse import ArgumentParser
from dataclasses import replace
import hashlib
import json
from pathlib import Path
import runpy
import sys

HERE = Path(__file__).resolve().parent
NIGHT = HERE.parent
LABEL = 702
GATES = ('G2', 'GQ')
COMPARATOR = NIGHT / 'N22' / 'compare_prefix.py'
MEM_RULE = runpy.run_path(str(HERE / 'mem_rule.py'), run_name='mem_scoped_rule')


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def load_comparator():
    """N22's compare_cases and the module globals its functions read (run_path returns a copy of them)."""
    namespace = runpy.run_path(str(COMPARATOR), run_name='mem_n22_compare_prefix')
    return namespace['compare_cases'], namespace['compare_cases'].__globals__


def strip_case(parsed, removed, side):
    """Remove the MEM fields from one parsed case (parse_case output) in place of a copy; note removed values."""
    out = {}
    for name, entry in parsed.items():
        plain = []
        for index, row in enumerate(entry['plain']):
            names = [key for key in MEM_RULE['fields_of'](row.marker) if key in row.fields]
            if names:
                removed.setdefault(name, {}).setdefault(index, {}).setdefault(row.marker, {})[side] = \
                    {key: row.fields[key] for key in names}
                row = replace(row, fields={k: v for k, v in row.fields.items() if k not in names})
            plain.append(row)
        storage = []
        for index, fields in enumerate(entry['storage']):
            names = [key for key in MEM_RULE['fields_of']('NATIVE3D_STORAGE') if key in fields]
            if names:
                removed.setdefault(name, {}).setdefault(f's{index}', {}).setdefault('NATIVE3D_STORAGE', {})[side] = \
                    {key: fields[key] for key in names}
            storage.append({k: v for k, v in fields.items() if k not in names})
        out[name] = dict(entry, plain=plain, storage=storage)
    return out


def compare_with_rule(gate, reference, candidate):
    """compare_cases('C', gate, reference, candidate) with the MEM fields removed from both parsed cases. Returns the
    comparator's result and the MEM-field report (rows whose MEM values differ, counted by tag.field)."""
    compare_cases, scope = load_comparator()
    original = scope['parse_case']
    removed = {}

    def parse_without_mem(case, gate_name):
        side = 'reference' if Path(case) == Path(reference) else 'candidate'
        return strip_case(original(case, gate_name), removed, side)

    scope['parse_case'] = parse_without_mem
    try:
        result = compare_cases('C', gate, Path(reference), Path(candidate))
    finally:
        scope['parse_case'] = original
    counts, first = {}, None
    for name, rows in removed.items():
        for index, tags in rows.items():
            for tag, sides in tags.items():
                old, new = sides.get('reference', {}), sides.get('candidate', {})
                for key in sorted(old.keys() | new.keys()):
                    if old.get(key) != new.get(key):
                        counts[f'{tag}.{key}'] = counts.get(f'{tag}.{key}', 0) + 1
                        first = first or {'stream': name, 'row': index, 'tag': tag, 'field': key,
                                          'reference': old.get(key), 'candidate': new.get(key)}
    return result, {'changed_by_field': counts, 'first_changed': first}


def decide(label, root=None):
    root = HERE / 'controls' / f'build{label}' if root is None else Path(root)
    if not (root / 'step1_scoped.json').is_file():
        print(f'MEM scoped set FAILED without a sealed {root / "step1_scoped.json"} (a measurement error stopped the set '
              f'before its parts were sealed; see {root}/*/measurement_errors.log): no re-decision under RM-2.',
              flush=True)
        return False
    scoped = json.loads((root / 'step1_scoped.json').read_text())
    assert scoped['build'] == label, scoped['build']
    record = {'build': label, 'rule': 'MEM_READINGS.txt RM-2 (mem_rule.py)', 'comparator': str(COMPARATOR),
              'comparator_sha256': sha(COMPARATOR), 'mem_rule_sha256': sha(HERE / 'mem_rule.py'),
              'step1_scoped': {'path': str(root / 'step1_scoped.json'), 'sha256': sha(root / 'step1_scoped.json'),
                               'status': scoped['status']},
              'mem_fields': {tag: list(fields) for tag, fields in MEM_RULE['MEM_FIELDS'].items()}, 'gates': {}}
    other_failures = {name: part['status'] for name, part in scoped['parts'].items()
                      if name not in GATES and part['status'] != 'passed'}
    record['other_parts_failed'] = other_failures
    if other_failures:  # RM-2 re-decides G2 / GQ only: any other failed part stops the scoped set as it is
        record.update(passed=False, decided_by='not re-decided: a part other than G2 / GQ did not pass')
        out = root / 'mem_scoped_readings.json'
        out.write_text(json.dumps(record, indent=1, default=str, sort_keys=True) + '\n')
        print(f'MEM scoped set FAILED: parts other than G2 / GQ did not pass ({other_failures}); G2 / GQ are not '
              f're-decided under RM-2: {out}', flush=True)
        return False
    for gate in GATES:
        part = scoped['parts'][gate]
        summary_path = Path(part['path'])
        assert sha(summary_path) == part['sha256'], summary_path
        summary = json.loads(summary_path.read_text())
        row = {'control_status': summary['status'], 'summary': str(summary_path), 'summary_sha256': part['sha256']}
        if summary['status'] == 'passed':
            row.update(passed=True, decided_by='the control itself (no MEM field differed)')
        else:
            comparison = summary.get('comparison')
            capture_passed = (summary.get('stop_reason') == f'{gate}_prefix_passed' and isinstance(comparison, dict)
                              and bool(summary.get('receipt', {}).get('passed')))
            row['capture_passed'] = capture_passed
            row['control_first_difference'] = summary.get('first_difference')
            if capture_passed:
                result, report = compare_with_rule(gate, comparison['reference'], comparison['candidate'])
                row.update(passed=bool(result['passed']), first_difference=result.get('first_difference'),
                           same_decisions=result.get('same_decisions'), mem_report=report,
                           reference=comparison['reference'], candidate=comparison['candidate'],
                           decided_by='N22 compare_cases part C with the MEM fields removed (RM-2)')
            else:
                row.update(passed=False, decided_by='capture failed: no re-decision (R5)')
        record['gates'][gate] = row
        print(f"{gate}: control {summary['status']}; with the MEM rule passed={row['passed']} "
              f"{row.get('mem_report', {}).get('changed_by_field', '')} first={row.get('first_difference')}",
              flush=True)
    record['passed'] = not other_failures and all(row['passed'] for row in record['gates'].values())
    out = root / 'mem_scoped_readings.json'
    out.write_text(json.dumps(record, indent=1, default=str, sort_keys=True) + '\n')
    print(f"MEM scoped set with readings {'PASSED' if record['passed'] else 'FAILED'} "
          f"(other failed parts: {other_failures or 'none'}): {out}", flush=True)
    return record['passed']


def self_check():
    """On the committed GB3 build-701 scoped captures (passed against FP2-P3 by the control): the repeated comparison
    with the MEM rule still passes (no MEM field differs between 701 and FP2-P3 there, so nothing is reported), and a
    copy of the GB3 G2 candidate streams with every MEM field changed (+1) passes with the rule but fails without it,
    while a changed unlisted field (bytes_sent / cells) fails with the rule."""
    import re
    import shutil
    import tempfile
    compare_cases, _ = load_comparator()
    for gate in GATES:
        summary = json.loads((NIGHT / 'GB3' / 'controls' / 'build701' / gate / 'case_summary.json').read_text())
        reference, candidate = summary['comparison']['reference'], summary['comparison']['candidate']
        result, report = compare_with_rule(gate, reference, candidate)
        assert result['passed'] and not report['changed_by_field'], (gate, result.get('first_difference'), report)
    summary = json.loads((NIGHT / 'GB3' / 'controls' / 'build701' / 'G2' / 'case_summary.json').read_text())
    reference, candidate = Path(summary['comparison']['reference']), Path(summary['comparison']['candidate'])
    with tempfile.TemporaryDirectory(prefix='mem-scoped-', dir=HERE.parents[5] / 'integration_evidence/build-integrated-v2/compile-tmp') as temp:
        def edited(name, fields_of):
            case = Path(temp) / name
            shutil.copytree(candidate, case, symlinks=True,
                            ignore=lambda folder, names: [n for n in names if n == 'mpi_tmp' or n.endswith(
                                ('.su2', '.dat', '.vtu', '.native_ref'))])
            for stream in case.glob('rank_output/*/rank.*/stdout'):
                text = []
                for line in stream.read_text(errors='replace').splitlines(keepends=True):
                    tag = re.search(r'(NATIVE3D[A-Z_]*) ', line)
                    for field in (fields_of(tag.group(1)) if tag else ()):
                        line = re.sub(rf'(?<![A-Za-z_]){field}=(\d+)', lambda m: f'{field}={int(m.group(1)) + 1}', line)
                    text.append(line)
                stream.write_text(''.join(text))
            return case
        mem_case = edited('mem', MEM_RULE['fields_of'])
        result, report = compare_with_rule('G2', reference, mem_case)
        assert result['passed'] and report['changed_by_field'], (result.get('first_difference'), report)
        assert not compare_cases('C', 'G2', reference, mem_case)['passed'], 'the MEM fields are not exact without the rule'
        other = edited('other', lambda tag: {'NATIVE3D_OWNERSHIP_MEMORY': ('bytes_sent',),
                                             'NATIVE3D_STAGE': ('cells',)}.get(tag, ()))
        assert not compare_with_rule('G2', reference, other)[0]['passed'], 'an unlisted field passed with the rule'
    # RM-9: the two stops without a re-decision (no step1_scoped.json; a failed part other than G2 / GQ).
    with tempfile.TemporaryDirectory(prefix='mem-scoped-stop-', dir=HERE.parents[5] / 'integration_evidence/build-integrated-v2/compile-tmp') as temp:
        assert decide(LABEL, temp) is False and not (Path(temp) / 'mem_scoped_readings.json').exists()
        fake = {'build': LABEL, 'status': 'FAILED',
                'parts': {'G1-serial': {'status': 'FAILED'}, 'G2': {'status': 'passed'}, 'GQ': {'status': 'passed'}}}
        (Path(temp) / 'step1_scoped.json').write_text(json.dumps(fake))
        assert decide(LABEL, temp) is False
        written = json.loads((Path(temp) / 'mem_scoped_readings.json').read_text())
        assert not written['passed'] and written['other_parts_failed'] == {'G1-serial': 'FAILED'} and not written['gates']
    print(f'mem_scoped_readings self-check passed: GB3 701 G2 / GQ captures still pass with the rule (nothing '
          f'reported); a G2 copy with every MEM field +1 passes with the rule ({report["changed_by_field"]}), fails '
          'without it; a changed bytes_sent / cells fails with it; a missing step1_scoped.json and a failed G1 part '
          'stop without a re-decision.')
    return True


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('label', type=int, nargs='?')
    parser.add_argument('--self-check', action='store_true')
    args = parser.parse_args()
    if args.self_check:
        raise SystemExit(not self_check())
    if args.label != LABEL:
        print(f'refused: MEM re-decides build{LABEL} only', file=sys.stderr)
        raise SystemExit(2)
    raise SystemExit(0 if decide(args.label) else 1)
