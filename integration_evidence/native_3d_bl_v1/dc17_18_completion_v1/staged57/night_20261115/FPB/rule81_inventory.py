"""FPB rule 8.1 inventory (Codex pass 2, blocker 4). Read-only parse of the PORT1A PS1 replay (build 697, today, 6 ranks).

For every rank stream, every row from the anchor (the first `NATIVE3D_TIMER ... boundary=exit` row) to the end of
event 1 is listed with its non-clock fields (the clock fields of PORT1A/compare_rows_strict.py are left out). Each
row kind gets the declared FPB allowance (MOVE): the fields that the share can move because they count geometry
queries, cache and atlas work, or memory of the final proof. Every other field stays exact. The P0 control/candidate
pairs then give the real diff (`compare_rows_strict.py --learn` restricted to these rows); a learned field outside
MOVE stops the item (R5). Output: rule81_inventory.json.  Usage: python3 -B rule81_inventory.py
"""
import json
import runpy
from pathlib import Path

HERE = Path(__file__).resolve().parent
P1A = HERE.parent / 'PORT1A'
STRICT = runpy.run_path(str(P1A / 'compare_rows_strict.py'), run_name='fpb_rule81_strict')
CLOCK = STRICT['CLOCK_FIELDS']

STAGE_MOVE = [
    'distinct_facets', 'distinct_scope_keys', 'prepared_facet_builds', 'prepared_facet_mean_bytes', 'atlas_work',
    'atlas_bytes', 'direct_calls', 'direct_exceptions', 'direct_work', 'upper_calls', 'union_exceptions',
    'upper_refusals', 'upper_work', 'upper_refinements', 'upper_deferred_bounds', 'classification_calls',
    'classification_work', 'magnitude_calls', 'magnitude_work', 'limit_calls', 'limit_work', 'full_calls',
    'full_work', 'facet_hits', 'facet_misses', 'facet_resolutions', 'scope_hits', 'scope_misses', 'scope_attempts',
    'scope_builds', 'scope_build_work', 'support_calls', 'support_facets', 'facet_build_work', 'piece_selection_work',
    'traversal_work', 'selected_pieces', 'support_pieces', 'retention_refusals', 'prepared_bytes', 'facet_bytes',
    'scope_bytes', 'facet_entries', 'scope_entries', 'cache_evictions', 'cache_evicted_bytes', 'memo_bytes',
    'memo_direct_entries', 'memo_direct_hits', 'memo_direct_misses', 'memo_evicted_bytes', 'memo_evictions',
    'memo_limit', 'memo_maintenance_work', 'memo_retention_refusals', 'memo_stores', 'memo_union_entries',
    'memo_union_hits', 'memo_union_misses']
M27_QUERY_MOVE = ['bypass', 'faces_reached_census', 'hits', 'miss_new', 'miss_other_kind', 'miss_repeat', 'queries',
                  'seconds_new', 'seconds_other_kind', 'seconds_repeat', 'work_new', 'work_other_kind',
                  'work_reached_census', 'work_repeat']
MOVE = {
    'NATIVE3D_STAGE[stage=exit]': STAGE_MOVE,
    'NATIVE3D_STORAGE[stage=exit]': ['authority_plus_memo_bytes', 'facet_live_bytes', 'scope_live_bytes',
                                     'native_peak_bytes'],
    'NATIVE3D_DETAIL[stage=refine]': ['atlas_arithmetic_work', 'atlas_peak_bytes'],
    'NATIVE3D_DETAIL[stage=coarsen]': ['atlas_arithmetic_work', 'atlas_peak_bytes'],
    'NATIVE3D': ['geometry_distinct_facets', 'geometry_distinct_scope_keys', 'geometry_prepared_facet_mean_bytes',
                 'process_peak_rss', 'job_peak_rss', 'job_peak_rss_lower'],
    'NATIVE3D_GEOMETRY_CERTIFICATES': ['proof_computed', 'proof_reused', 'proof_reused_loose', 'hit_step_c',
                                       'hit_proof', 'hit_commit'],
    'NATIVE3D_M27_QUERY[stage=final_proof]': M27_QUERY_MOVE,
    'NATIVE3D_M27_TABLE': ['estimated_bytes', 'faces', 'from_earlier_event'],
    # Keyed by (boundary, phase, operation); a row that one side omits (zero calls) counts as calls=0.
    'NATIVE3D_TIMER[phase=final_proof,operation=geometry_bound]': ['calls'],
    'NATIVE3D_TIMER[phase=final_proof,operation=certification]': ['calls'],
    'NATIVE3D_TIMER[phase=final_proof,operation=unattributed]': ['calls'],
}
# Exact in the complete path; in an event whose fast path fell back to the owner path, exactly these deltas
# (E = the `entities` field of NATIVE3D_FINAL_PROOF).
FALLBACK_DELTA = {
    'NATIVE3D_STAGE[stage=exit].election_calls': '1',
    'NATIVE3D_STAGE[stage=exit].collective_calls': '1+E',
    'NATIVE3D_TIMER[phase=final_proof,operation=communication].calls': '2+E',
}


def kind(row):
    """The row kind of the allowance: the tag, refined by the stage or by the phase and operation."""
    fields, tag = row['fields'], row['tag']
    if tag == 'NATIVE3D_TIMER':
        return f"{tag}[phase={fields.get('phase')},operation={fields.get('operation')}]"
    if 'stage' in fields and tag != 'NATIVE3D_GEOMETRY_CERTIFICATES':
        return f"{tag}[stage={fields['stage']}]"
    return tag


def inventory(case):
    rows_after = {}
    for rank, path in sorted(STRICT['rank_streams'](case).items()):
        rows = STRICT['parse_stream'](path, rank)
        anchor = next(i for i, r in enumerate(rows)
                      if r['tag'] == 'NATIVE3D_TIMER' and r['fields'].get('boundary') == 'exit')
        for row in rows[anchor:]:
            if row['event'] != rows[anchor]['event']:
                break
            fields = rows_after.setdefault(kind(row), set())
            fields.update(k for k in row['fields'] if f"{row['tag']}.{k}" not in CLOCK)
    return rows_after


def main():
    rows_after = inventory(P1A / 'run_PS1')
    missing = {k: [f for f in v if f not in rows_after.get(k, set())] for k, v in MOVE.items()}
    out = {
        'source': str(P1A / 'run_PS1'),
        'anchor': 'first NATIVE3D_TIMER row with boundary=exit, per rank stream; to the end of event 1',
        'rows_after_anchor': {k: sorted(v) for k, v in rows_after.items()},
        'move': MOVE,
        'fallback_delta': FALLBACK_DELTA,
        'move_names_missing_in_PS1': {k: v for k, v in missing.items() if v},
    }
    (HERE / 'rule81_inventory.json').write_text(json.dumps(out, indent=1) + '\n')
    print(json.dumps(out['move_names_missing_in_PS1'], indent=1))
    print('row kinds after the anchor:', len(rows_after))


if __name__ == '__main__':
    main()
