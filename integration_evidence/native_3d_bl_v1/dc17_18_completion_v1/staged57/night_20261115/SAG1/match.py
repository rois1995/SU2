"""SAG1: match the core's left sag faces to the engine's geometry-invalid faces and cells (print-only rows)."""
import re
import sys
from collections import Counter
from pathlib import Path

SPLIT_NAMES = ['None', 'Border', 'Ineligible', 'Walk', 'Protected', 'Feature', 'Trace', 'Duplicate', 'Outward', 'Size',
               'Validity', 'Topology', 'Memory', 'Entity', 'Near']
REMAIN_NAMES = ['Limit', 'Border', 'Refused', 'Short', 'NeighborLocked']


def parse_rank(text):
    """Returns per-pass core faces/splits, engine handover faces, and per-census invalid cells."""
    passes, faces, splits = [], {}, []
    engine_rows, stage_seen = [], False
    handover_engine = {}
    census = []  # list of (stage, set of vertex tuples)
    current = set()
    for line in text.splitlines():
        if 'NATIVE3D_SAG_FACE' in line:
            m = re.search(r'v=(\d+),(\d+),(\d+) facet=(\d+) worst=(\S+) limit=(\S+) above=(\d) reason=(-?\d+)', line)
            faces[tuple(map(int, m.group(1, 2, 3)))] = (float(m[5]), float(m[6]), int(m[7]), int(m[8]))
        elif 'NATIVE3D_SAG_SPLIT' in line:
            m = re.search(r'edge=(\d+),(\d+) result=(\d+)', line)
            splits.append((int(m[1]), int(m[2]), int(m[3])))
        elif 'NATIVE3D_LOCAL_SURFACE rank=' in line and ' stage=0 ' in line:
            passes.append((faces, splits))
            faces, splits = {}, []
        elif 'NATIVE3D_SAG_ENGINE' in line:
            m = re.search(r'v=(\d+),(\d+),(\d+) facet=(\d+) error=(\S+) allowed=(\S+)', line)
            if not stage_seen:
                handover_engine[tuple(map(int, m.group(1, 2, 3)))] = (float(m[5]), float(m[6]))
        elif 'NATIVE3D_SAG_CENSUS' in line:
            m = re.search(r'verts=([\d,]+)', line)
            current.add(tuple(map(int, m[1].split(','))))
        elif 'NATIVE3D_STAGE ' in line and 'cfd_geometry_initial' not in line:
            stage_seen = True
            m = re.search(r'stage=([a-z_]+)', line)
            census.append((m[1], current))
            current = set()
    return passes, handover_engine, census


def main(case):
    core_last, core_all_splits, engine, censuses = {}, [], {}, {}
    for rank_dir in sorted(Path(case, 'rank_output/1').glob('rank.*')):
        text = re.sub(r'\w{3} \w{3} +\d+ \d\d:\d\d:\d\d \d{4}<std(?:out|err)>:', '', (rank_dir / 'stdout').read_text(errors='replace'))
        passes, handover, census = parse_rank(text)
        if passes:
            core_last.update(passes[-1][0])
            for p in passes:
                core_all_splits += p[1]
        engine.update(handover)
        censuses[rank_dir.name] = census
    above = {f: v for f, v in core_last.items() if v[2]}
    print(f'core last pass: faces above 0.3 limit {len(core_last)}, above limit {len(above)}')
    print(' reasons:', Counter(REMAIN_NAMES[v[3]] for v in above.values()))
    print(' split refusals (all passes):', Counter(SPLIT_NAMES[s[2]] for s in core_all_splits))
    print(f'engine handover invalid faces: {len(engine)}')
    both = set(engine) & set(above)
    near = set(engine) & (set(core_last) - set(above))
    print(f' also core-above: {len(both)}; core 0.3-1.0 limit only: {len(near)}; unknown to core: '
          f'{len(set(engine) - set(core_last))}')
    for f in sorted(engine):
        e = engine[f]
        c = core_last.get(f)
        core_text = (f'core worst/limit={c[0] / c[1]:.2f} reason={REMAIN_NAMES[c[3]] if c[2] else "-"}' if c
                     else 'core: below 0.3 limit or not a final core face')
        print(f'  {f} engine error/allowed={e[0] / e[1]:.2f} limit_core/allowed='
              f'{(c[1] / e[1]) if c else float("nan"):.3f} | {core_text}')
    print('stuck cells per census (rank: stage count [faces from core-above set]):')
    for rank, census in censuses.items():
        cells = [(stage, cs) for stage, cs in census if stage in ('quality_entry', 'window', 'exit')]
        row = []
        for stage, cs in cells:
            hit = sum(any(set(f) <= set(c) for f in above) for c in cs)
            row.append(f'{len(cs)}[{hit}]')
        print(f' {rank}: ' + ' '.join(row))


if __name__ == '__main__':
    main(sys.argv[1])
