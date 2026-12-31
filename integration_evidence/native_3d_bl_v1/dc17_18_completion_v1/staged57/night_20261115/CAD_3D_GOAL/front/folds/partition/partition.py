"""Generate the complete-star variant and extend the same disk fixture."""
from pathlib import Path
assert __debug__
def edit(name,old,new):
    p=Path(name)
    s=p.read_text()
    assert s.count(old)==1,old
    p.write_text(s.replace(old,new))
source='candidate.py'
anchor="    wall=unit('BLFootprint.inc')"
edit(source,anchor,anchor+'''
    wall=edit(wall,'      if (points[t[1]].border || points[t[2]].border) continue;',
              '      // A fixed rim can meet another rank. Only a connectivity change needs its neighbouring stars.\\n'
              '      if (!place && (points[t[1]].border || points[t[2]].border)) continue;')''')
anchor="    test=read(root/tests)+read('disk.inc')"
edit(source,anchor,anchor+'''
    header_line='#include "../../../Common/include/adaptation/CNativeLocalCore3D.hpp"'
    test=edit(test,header_line,header_line+'\\n#include "../../../Common/include/adaptation/CNativeLocalContact3D.hpp"')''')
name='disk.inc'
anchor='  SECTION("regular closed fan") { move = true; }'
edit(name,anchor,'''  Id other = 0;
  SECTION("only the fixed rim meets another rank") {
    other = 9;
    move = true;
  }
  SECTION("the center itself meets another rank") { other = 1; }
'''+anchor)
edit(name,'  Mesh mesh(cells, false, opts);',Path('border.inc').read_text().rstrip())
edit(name,'mesh.ImproveBLWall(geom, ids, 128, stats, nullptr,','mesh.ImproveBLWall(geom, ids, 128, stats, other ? &remote : nullptr,')
edit(name,'  CHECK_FALSE(geom.in_trial);','  CHECK(before == boundary());\n  CHECK_FALSE(geom.in_trial);')
