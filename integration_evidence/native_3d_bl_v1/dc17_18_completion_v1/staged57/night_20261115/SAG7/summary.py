"""SAG7: handover off-surface faces per rank and the last NATIVE3D_SAG_CAVITY row per rank."""
import re, sys
from pathlib import Path
run = Path(sys.argv[1])
total = 0
for d in sorted((run / 'rank_output/1').glob('rank.*')):
    text = (d / 'stdout').read_text(errors='replace')
    bad = None
    for line in text.splitlines():
        if 'NATIVE3D_LENGTH' in line and 'pass=collapse' in line:
            m = re.search(r'geometry_bad_cells=(\d+)', line)
            if m:
                bad = int(m.group(1)); break
    rows = [l[l.index('NATIVE3D_SAG_CAVITY'):] for l in text.splitlines() if 'NATIVE3D_SAG_CAVITY' in l]
    total += bad or 0
    print(d.name, f'handover_geometry_bad_cells={bad}', rows[-1] if rows else 'no cavity row')
print('total handover_geometry_bad_cells=', total)
