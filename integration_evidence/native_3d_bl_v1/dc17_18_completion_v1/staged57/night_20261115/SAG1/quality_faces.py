"""SAG1: off-surface faces the engine measures during construction and quality (after the handover census)."""
import re, sys
from pathlib import Path
from collections import Counter
for run in sys.argv[1:]:
    tot = Counter(); ratios = {'construction': [], 'quality': []}
    for d in sorted(Path(run, 'rank_output/1').glob('rank.*')):
        t = re.sub(r'\w{3} \w{3} +\d+ \d\d:\d\d:\d\d \d{4}<std(?:out|err)>:', '', (d / 'stdout').read_text(errors='replace'))
        phase = 'handover'; seen = {'construction': set(), 'quality': set()}; base = set()
        for line in t.splitlines():
            if 'NATIVE3D_STAGE ' in line and 'cfd_geometry_initial' not in line:
                phase = 'quality' if 'stage=quality_entry' in line or phase == 'quality' else 'construction'
            m = re.search(r'NATIVE3D_SAG_ENGINE v=(\S+) facet=\d+ error=(\S+) allowed=(\S+)', line)
            if m and phase == 'handover': base.add(m[1])
            if m and phase != 'handover' and m[1] not in seen[phase] and m[1] not in base and not (phase == 'quality' and m[1] in seen['construction']):
                seen[phase].add(m[1]); ratios[phase].append(float(m[2]) / float(m[3]))
        for p in seen: tot[(d.name, p)] = len(seen[p])
    print(run, dict(tot))
    for p, r in ratios.items():
        r.sort()
        print(f' {p}: new off-surface faces {len(r)}; ratio <1.1: {sum(x < 1.1 for x in r)}, <1.5: {sum(x < 1.5 for x in r)}, max {max(r) if r else 0:.2f}')
