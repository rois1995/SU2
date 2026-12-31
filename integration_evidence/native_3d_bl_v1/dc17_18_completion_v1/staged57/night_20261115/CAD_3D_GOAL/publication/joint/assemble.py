"""Generate a private verifier from the pinned contact test and the solver's actual record layout."""
from pathlib import Path
from shutil import copyfile
import sys
assert __debug__
here=Path(__file__).resolve().parent
proof=here.parent
goal=proof.parent
out=Path(sys.argv[1])
def once(s,a,b):
    assert s.count(a)==1,a
    return s.replace(a,b)
for name in ['verify.sge','build.py']:copyfile(proof/name,out/name)
copyfile(goal/'goal_iges6/build_h8.py',out/'build_h8.py')
for name in ['nodal.py','mapping.py','foot.py']:copyfile(goal/'goal_bind1'/name,out/name)
s=(proof/'published.inc').read_text()
s=once(s,'#include <set>','#include <set>\n#include <map>')
census=(goal/'goal_iges6/census.inc').read_text()
record=census[census.index('struct Failure'):census.index('struct Census')].replace('Id id,','uint64_t id,')
s=once(s,'void check(std::istream& input) {',record+(here/'witness.inc').read_text()+'\nvoid check(std::istream& input, char** reports) {')
key='  std::cout << "checked=" << calls << " contacts=0" << std::endl;'
s=once(s,key,key+'\n  if (reports) verify(points,tets,reports);')
s=once(s,'argc == 2,','argc == 2 || argc == 8,')
s=once(s,'publication::check(input);','publication::check(input, argc == 8 ? argv + 2 : nullptr);')
(out/'published.inc').write_text(s)
(out/'selfcheck.py').write_text((proof/'selfcheck.py').read_text()+(here/'control.py').read_text())
for name in ['state.py','publish.sh']:
    s=(proof/'adaptive'/name).read_text().replace('goal_build7','goal_build11').replace('goal_iges3','goal_iges6').replace('goal_crm3','goal_crm6')
    if name=='publish.sh':
        s=once(s,'  test ! -e "$tag.log"', '''  test ! -e "$tag.log"
  n=${file%.su2}
  e=${n: -1}
  [[ $e == [12] ]]
  folder=$(dirname "$file")
  (cd "$folder"; sha256sum --quiet -c receipt.list
    for rank in {0..5}; do grep "  failed-$e-$rank.bin$" results.sha256|sha256sum --quiet -c -;done)''')
        s=once(s,'./published "$file"','./published "$file" "$folder/failed-$e-"{0..5}.bin')
    (out/name).write_text(s)
