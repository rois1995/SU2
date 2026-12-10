"""MEM report rule (MEM_READINGS.txt RM-2): the row fields that MEM1..MEM4 change on purpose, by their readings.

MEM keeps meshes, decisions, timer calls, bytes_sent and every certificate; only two kinds of exact integer fields move:
  a. modelled bytes of the bounded exchanges and exact bucket reservations (MEM1 R-5 a, MEM2 R-12 / R-13 a):
     NATIVE3D_OWNERSHIP_MEMORY max_exchange_work_bytes, NATIVE3D_STORAGE native_peak_bytes,
     NATIVE3D_PARTITION native_bytes, NATIVE3D_DETAIL native_bound;
  b. collective counters (one round agreement plus one transport call per bounded round; MEM1 R-5 b, MEM2 R-13 b):
     NATIVE3D_STAGE collective_calls, NATIVE3D_DETAIL tracked_calls, and the bare NATIVE3D summary row's
     tracked_calls, tracked_worker_calls, tracked_parent_calls.
MEM3 and MEM4 change no row (R-23, MEM4 3.). A comparison with this rule removes exactly these (tag, field) pairs from
both sides before its own exact comparison and returns the removed values as a report. Every other field of the same
rows, and every other row, stays as the calling comparator decides it (exact unless that comparator already reports
it). A row that differs in any other field therefore still fails.

  split(rows)                 -> (rows without the MEM fields, [(index, tag, line, {field: value})])
  changes(old_report, new)    -> {'rows': [n_old, n_new], 'changed': [[tag, field, ref, cand, ref_line, cand_line]],
                                  'by_field': {'TAG.field': count}}
  strip_fields(tag, fields)   -> fields without the MEM fields of tag (a plain dict)
"""

MEM_FIELDS = {
    'NATIVE3D_OWNERSHIP_MEMORY': ('max_exchange_work_bytes',),
    'NATIVE3D_STORAGE': ('native_peak_bytes',),
    # RM-10: the same EngineStats::maximum_work_bytes printed by the old-engine length pass (EngineReports.cpp:954).
    'NATIVE3D_LENGTH': ('admitted_peak_bytes',),
    'NATIVE3D_PARTITION': ('native_bytes',),
    'NATIVE3D_DETAIL': ('native_bound', 'tracked_calls'),
    'NATIVE3D_STAGE': ('collective_calls',),
    'NATIVE3D': ('tracked_calls', 'tracked_worker_calls', 'tracked_parent_calls'),
}


def fields_of(tag):
    """The MEM report fields of one row tag (empty for every other tag)."""
    return MEM_FIELDS.get(tag, ())


def strip_fields(tag, fields):
    names = fields_of(tag)
    return {key: value for key, value in fields.items() if key not in names}


def split(rows):
    """Parsed rows ({'tag', 'fields', 'line', ...}) without the MEM fields, and the removed values in stream order."""
    kept, report = [], []
    for index, row in enumerate(rows, 1):
        names = [key for key in fields_of(row['tag']) if key in row['fields']]
        if names:
            report.append((index, row['tag'], row.get('line'), {key: row['fields'][key] for key in names}))
            row = dict(row, fields=strip_fields(row['tag'], row['fields']))
        kept.append(row)
    return kept, report


def changes(old_report, new_report):
    """The MEM fields that differ, paired by row index (the exact comparison of the kept rows decides the pairing)."""
    new_by_index = {index: (tag, line, values) for index, tag, line, values in new_report}
    changed, by_field = [], {}
    for index, tag, line, values in old_report:
        if index not in new_by_index:
            continue
        new_tag, new_line, new_values = new_by_index[index]
        for key in sorted(values.keys() | new_values.keys()):
            a, b = values.get(key), new_values.get(key)
            if a != b:
                changed.append([tag, key, a, b, line, new_line])
                by_field[f'{tag}.{key}'] = by_field.get(f'{tag}.{key}', 0) + 1
    return {'rows': [len(old_report), len(new_report)], 'changed': changed, 'by_field': by_field}


def self_check():
    row = lambda tag, line, **fields: {'tag': tag, 'line': line, 'event': 1, 'fields': {k: str(v) for k, v in fields.items()}}
    old = [row('NATIVE3D_OWNERSHIP_MEMORY', 1, rank=0, max_exchange_work_bytes=10, bytes_sent=5),
           row('NATIVE3D_STAGE', 2, rank=0, collective_calls=28, cells=7),
           row('NATIVE3D_PHASE_OWNERSHIP', 3, rank=0, directory_peak_bytes=9)]
    new = [row('NATIVE3D_OWNERSHIP_MEMORY', 1, rank=0, max_exchange_work_bytes=8, bytes_sent=5),
           row('NATIVE3D_STAGE', 2, rank=0, collective_calls=39, cells=7),
           row('NATIVE3D_PHASE_OWNERSHIP', 3, rank=0, directory_peak_bytes=9)]
    kept_old, report_old = split(old)
    kept_new, report_new = split(new)
    assert [r['fields'] for r in kept_old] == [r['fields'] for r in kept_new]
    assert kept_old[0]['fields'] == {'rank': '0', 'bytes_sent': '5'} and kept_old[2]['fields'] == old[2]['fields']
    result = changes(report_old, report_new)
    assert result['by_field'] == {'NATIVE3D_OWNERSHIP_MEMORY.max_exchange_work_bytes': 1,
                                  'NATIVE3D_STAGE.collective_calls': 1}, result
    # A field that is not listed stays in the kept rows (bytes_sent, cells, directory_peak_bytes).
    new[0]['fields']['bytes_sent'] = '6'
    assert split(new)[0][0]['fields'] != kept_old[0]['fields']
    print(f'mem_rule self-check passed: {sum(map(len, MEM_FIELDS.values()))} fields of {len(MEM_FIELDS)} tags removed '
          'and reported; unlisted fields kept.')


if __name__ == '__main__':
    self_check()
