"""Reconcile every saved row with the independent counts and print the strata."""
import csv
from pathlib import Path

root = Path(__file__).resolve().parents[1] / 'goal_stitch1'
for name, layers in (('m6', 39), ('hlp', 37)):
    with (root / name / 'effect.csv').open() as stream:
        rows = [{key: int(v) for key, v in row.items()} for row in csv.DictReader(stream)]
    assert [r['k'] for r in rows] == list(range(1, layers + 1))
    for row in rows:
        assert row['old_cells'] - row['retired'] + row['new'] == row['cells']
        for field in ('q', 'J', 'length', 'shape', 'any'):
            assert 0 <= row[field] <= row['old_' + field]
        for group, count in (('original_', row['old_length']), ('kept_', row['length'] - row['new_long'])):
            assert sum(row[group + f] for f in ('axial', 'level', 'diagonal', 'bridge', 'aux')) == count
        for p in ('old_', ''):
            assert max(row[p + 'q'], row[p + 'J']) <= row[p + 'shape'] <= row[p + 'q'] + row[p + 'J']
            assert max(row[p + 'shape'], row[p + 'length']) <= row[p + 'any'] <= row[p + 'shape'] + row[p + 'length']
    for line in (root / name / 'check.log').read_text().splitlines():
        if line.startswith('TOTAL '):
            _, key, value = line.split()
            assert sum(r[key] for r in rows) == int(value)
    fields = 'old_shape shape old_length length old_any any kept_bridge new_long'.split()
    for lo, hi in ((1,1), (2,10), (11,20), (21,30), (31,layers), (1,layers)):
        print('|', name, '|', f'{lo}–{hi}', '|', *(str(sum(r[key] for r in rows[lo-1:hi])) + ' |' for key in fields))
