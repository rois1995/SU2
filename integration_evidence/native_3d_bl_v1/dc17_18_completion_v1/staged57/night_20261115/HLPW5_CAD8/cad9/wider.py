"""Hold the volume fixed. Compare two cuts of face 7 and inventory artificial constraints."""
from itertools import combinations
from pathlib import Path
import sys
import os

here = Path.cwd()
wp = here.parent.parent
sys.path.insert(0,str(wp))

def parse(file):
    with file.open() as f:
        nv,nc,nb,ng,_ = map(int,next(f).split())
        for _ in range(nv):
            next(f)
        cells = {}
        for _ in range(nc):
            row = list(map(int,next(f).split()))
            cells[row[0]] = row[1:]
        blocked = {tuple(map(int,next(f).split())) for _ in range(nb)}
        guides = {tuple(map(int,next(f).split())) for _ in range(ng)}
        active = set(map(int,next(f).split()[1:]))
    return cells,blocked,guides,active

os.chdir(wp)
source = Path("aft_cells.py").read_text()
assert source.count(" and int(c['v'][k]) in apices") == 1
source = source.replace(" and int(c['v'][k]) in apices","")
source = source.replace("open('aft.dat','w')",f"open({str(here/'aft.dat')!r},'x')")
if sys.argv[1:] == ["complete"]:
    # Restore the cells missing from the original narrow crop without changing its overlap.
    source = source.replace("cut = cells[np.isin(cells['v'], halo).any(axis=1)]", """
    extra = np.array(sorted(parse(Path("aftplans/vol7/aft.dat"))[0]), dtype='u8')
    cut = cells[np.isin(cells['v'], halo).any(axis=1) | np.isin(cells['id'], extra)]""")
exec(compile(source,'all_on_support.py','exec'),{'__name__':'__main__','parse':parse})
before = parse(wp/"aft.dat")
after = parse(here/"aft.dat")
small = parse(wp/"aftplans/vol7/aft.dat")
assert before[0].items() <= after[0].items() and before[2]==after[2]
if sys.argv[1:] == ["complete"]:
    assert small[0].items() <= after[0].items() and len(after[0]) == 2772
assert after[1]<=before[1] and before[3]<=after[3]
for key, data in [('original',before),('all',after)]:
    cells,blocked,guides,active = data
    print(key,"cells",len(cells),"protected",len(blocked),"facets",len(active),"guides",len(guides),
          "overlap blocked",len(small[2] & blocked),"of",len(small[2]),"missing cells",len(small[0].keys()-cells.keys()))
print("additional active facets",sorted(after[3]-before[3]))
