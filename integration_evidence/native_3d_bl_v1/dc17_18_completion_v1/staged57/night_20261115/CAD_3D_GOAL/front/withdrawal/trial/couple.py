"""Generate private motion trial on a copy of the complete candidate."""
from pathlib import Path
import sys
import textwrap

assert __debug__
local=Path(sys.argv[1])/'Common/src/adaptation/native_local'
output=Path(sys.argv[2])
output.mkdir(exist_ok=True)
volume='CNativeLocalBLVolume.inc'
unit='CNativeLocalBL3D.cpp'
s=(local/volume).read_text()
i=s.index('}  // namespace front')
s=s[:i]+'\n'+Path('constraints.inc').read_text()+Path('couple.inc').read_text()+s[i:]
(output/volume).write_text(s)
s=(local/unit).read_text().replace('#include <numeric>', '#include <numeric>\n#include <optional>')
i=s.index('      const auto fits = [&](uint32_t v)')
a=s.index('          std::array<Node, 3> bot, top;',i)
b=s.index('        }\n        return true;',a)
end=s.index('      const auto adjust =',b)
body=textwrap.indent(textwrap.dedent(s[a:b]),'        ').replace('act[j] = step_active[u] != 0;', 'act[j] = step_active[u] && !(held & (1u << j));')
s=s[:i]+'''      const auto fits_panel = [&](const std::array<uint32_t, 3>& t, unsigned held) {
'''+body+'''        return true;
      };
      const auto fits = [&](uint32_t v) {
        if (collides(v, cand_top[v])) return false;
        for (auto f : v_tris[v])
          if (!fits_panel(front.triangles[f], 0)) return false;
        return true;
      };
'''+s[end:]
tag='      std::vector<uint8_t> stop_wall_local(nv, 0);'
assert s.count(tag)==1
s=s.replace(tag,tag+'''
      bool terminate = false;
      if (reconnect) {
        std::set<Id> held;
        if (front::CoordinateMotion(world, vol_cells, patch, rejected, local_pids, cur_pos, du, min_vol_ratio,
                                    options.min_outer_tet_ratio, wall, step_active, fits_panel, held)) {
          rejected.clear();
          for (auto id : held) {
            const auto v = wall.id_to_index.find(id);
            if (v != wall.id_to_index.end()) {
              stop_wall_local[v->second] = 1;
              terminate = true;
            }
            const auto pos = pid_to_local.find(id);
            if (pos != pid_to_local.end()) du[pos->second] = {};
          }
        }
      }''')
s=s.replace('      if (bad_vol_global > 0) {','      if (bad_vol_global > 0 || terminate) {')
s=s.replace('''        any_stopped = true;
      } else if (reconnect) {''','''        any_stopped = !terminate;
      }
      if (!any_stopped && reconnect) {''')
assert s.count('bad_vol_global > 0 || terminate')==1 and s.count('any_stopped = !terminate;')==1
assert s.count('if (!width || width >')==1
s=s.replace('if (!width || width >', 'if (width >')
(output/unit).write_text(s)
