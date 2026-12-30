"""Install the private constraint system only in the independently pinned candidate."""
from pathlib import Path
import sys
assert __debug__
s=(Path(sys.argv[1])/'CNativeLocalBLStars.inc').read_text()
def change(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)
change('  uint8_t fixed;', '  uint8_t fixed;\n  bool layer;')
change('incident.push_back({row.cell, ratio(id), fixed});',
       'incident.push_back({row.cell, ratio(id), fixed, protection.IsProtectedCell(id)});')
a='  if (!solver.Solve(x)) return false;'
change(a,Path('connect.inc').read_text()+a)
Path('CNativeLocalBLStars.inc').write_text(s)
