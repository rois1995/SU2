"""Build both motion decisions on each recorded displacement, without touching pinned sources."""
import hashlib
from pathlib import Path
import subprocess
import sys
assert __debug__
def edit(text,old,new):
    assert text.count(old)==1,old
    return text.replace(old,new)
def read(name):return Path(name).read_text()
base=Path(sys.argv[1])/'Common/src/adaptation/native_local'
src=base/'CNativeLocalBLVolume.inc'
source=src.read_bytes()
assert hashlib.sha256(source).hexdigest()=='ae5fa1f5d91a9e0b643ff292ecff39b9651285dc74f2e7484a4a0a18c655ca81'
subprocess.run(['patch','--batch','--fuzz=0','--output=proposed.inc',str(src),'choice.patch'],check=True)
old=source.decode()
new=read('proposed.inc')
begin='struct MotionChoices {'
stop='// Add only violated constraints.'
end='}  // namespace front'
Path('constraints.inc').write_text(new[new.index(begin):new.index(stop)])
test=read('choices.cpp')
test=edit(test,'#include <algorithm>','#include <bitset>\n#include <stdexcept>\n#include <algorithm>')
test=edit(test,'bool(rule.valid & (1u << rule.Mask(h)))','bool(rule.valid[rule.Mask(h)])')
test=edit(test,'r.valid & (1u << r.Mask(h))','r.valid[r.Mask(h)]')
assert test.endswith('}\n')
Path('check.cpp').write_text(test[:-2]+read('choices.inc')+'}\n')
def observe(text,original):
    text=text[text.index(begin):text.index(end,text.index(stop))]
    text=edit(text,'      search.Visit({});','''      search.Visit({});
      stats.work = std::max(stats.work, search.visited.size());
      stats.failed += !search.best;''')
    text=edit(text,'    if (added.empty()) {','''    ++stats.steps;
    stats.rows += added.size();
    for (const auto& item : added) {
      stats.empty += @empty@;
      stats.unstable += !(@all@);
    }
    if (added.empty()) {''')
    key='    if (!ok) break;'
    text=edit(text,key,"""    if (!ok && !world.rank) {
      std::ofstream out("conflicts.csv", std::ios::app);
      for (const auto& c : constraints) {
        out << stamp << ',' << @old@ << ',' << c.valid;
        for (size_t j=0;j<c.count;++j) out << ',' << c.site[j] << ',' << columns.count(c.site[j]);
        out << std::endl;
      }
    }
""".replace('@old@',str(int(original)))+key)
    if original:
        text=edit(text,'@empty@','!item.valid')
        text=edit(text,'@all@','item.valid & (1u << ((1u << item.count)-1))')
        text=text.replace('MotionChoices','LegacyChoices').replace('MotionSearch','LegacySearch').replace('CoordinateMotion','LegacyMotion')
    else:
        text=edit(text,'@empty@','item.valid.none()')
        text=edit(text,'@all@','item.valid[(1u << item.count)-1]')
        key='local.push_back(MotionChoices::Either'
        text=edit(text,key,'++stats.clauses;\n              '+key)
    return text
stats='size_t stamp=0; struct Counters {size_t steps=0, rows=0, empty=0, unstable=0, work=0, failed=0, clauses=0;} stats;\n'
combined=new[:new.index(begin)]+stats+observe(old,True)+observe(new,False)+new[new.index(end,new.index(stop)):]
Path('CNativeLocalBLVolume.inc').write_text(combined)
grow=read(sys.argv[2])
i=grow.index('        std::set<Id> held;\n        if (front::CoordinateMotion')
j=grow.index('          rejected.clear();',i)
Path('coupled.cpp').write_text('#include <bitset>\n'+grow[:i]+read('compare.inc')+grow[j:])
