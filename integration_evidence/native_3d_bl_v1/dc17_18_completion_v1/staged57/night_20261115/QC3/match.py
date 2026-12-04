"""QC3: match the bad cells of the first engine quality census (QC3_ENGINE) with the cells of the local-core passes
(QC3_CORE, margin < 1.5) by centroid. Classes per engine-bad cell:
  core_bad   : the last core pass that held it measured margin < 1 (a core leftover),
  core_good  : the core held it with margin >= 1 (the two measures disagree),
  not_seen   : no core pass printed it (made after the core, or the core measured margin >= 1.5).
Usage: match.py <run dir>."""
import collections
import re
import sys
from pathlib import Path

case = Path(sys.argv[1])
num = r'(-?[0-9.eE+-]+)'
core = {}      # centroid key -> (rank, pass, margin, surface)
engine = []
for r in range(6):
    stderr = case / f'rank_output/1/rank.{r}/stderr'
    passes = 0
    text = re.sub(r'\w{3} \w{3} +\d+ \d+:\d+:\d+ \d{4}<std(?:err|out)>:', '', stderr.read_text(errors='replace'))
    for line in text.splitlines():
        line = re.sub(r'^.*?(QC3_)', r'\1', line)
        if line.startswith('QC3_CORE_PASS'):
            passes += 1
        elif line.startswith('QC3_CORE '):
            d = dict(re.findall(r'(\w+)=(\S+)', line))
            key = tuple(round(float(x), 9) for x in d['c'].split(','))
            core[key] = (r, passes, float(d['margin']), int(d['surface']))  # later passes overwrite earlier ones
        elif line.startswith('QC3_ENGINE '):
            d = dict(re.findall(r'(\w+)=(\S+)', line))
            key = tuple(round(float(x), 9) for x in d['c'].split(','))
            engine.append((r, key, float(d['q']), float(d['j']), int(d['surface']), float(d['lmin'])))

classes = collections.Counter()
rows = []
for r, key, q, j, surface, lmin in engine:
    hit = core.get(key)
    kind = 'not_seen' if hit is None else ('core_bad' if hit[2] < 1 else 'core_good')
    classes[kind] += 1
    rows.append((kind, r, hit, q, j, surface, lmin))
print(f'{case.name}: engine-bad cells {len(engine)}; core cells printed {len(core)}')
print('classes:', dict(classes))
by_rank = collections.defaultdict(collections.Counter)
for kind, r, *_ in rows:
    by_rank[r][kind] += 1
for r in sorted(by_rank):
    print(f'  engine rank {r}: {dict(by_rank[r])}')
margins = sorted(hit[2] for kind, r, hit, *_ in rows if hit)
if margins:
    print('core margins of the matched cells:', [round(m, 3) for m in margins])
print('surface flag of engine-bad cells:', collections.Counter(row[5] for row in rows))
print('shortest metric edge (lmin) of engine-bad cells, quartiles:',
      [round(sorted(row[6] for row in rows)[int(f * (len(rows) - 1))], 3) for f in (0, .25, .5, .75, 1)] if rows else [])
