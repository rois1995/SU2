from pathlib import Path
import re
def add_pair_checks(source,limit_file):
    limit,=re.findall(r"^constexpr double MaximumMetricEdge = [^;]+;",limit_file.read_text(),re.M)
    assert float(limit.split()[-1].strip(";"))==1.8
    namespace=['#include <iostream>','#include <map>','namespace offline {',limit]
    namespace.extend(Path(f+".inc").read_text() for f in ("pair","examples","stacks"))
    namespace.append('}  // namespace offline')
    def insert(before,block):
        nonlocal source
        assert source.count(before)==1,before
        source=source.replace(before,block+"\n"+before)
    insert('extern "C" int score(',"\n".join(namespace))
    insert('  for (int i=0; i<count; ++i) {',"""  if (layer==1) offline::examples();
  offline::stacks.start(wall,layer);""")
    insert('    out[i][0]=a.mean_ratio;',"""    offline::stacks.add(faces[i],slots[i],tet,m,b,length);""")
    insert('  return 0;\n}',"""  offline::stacks.finish(wall,frame);""")
    return source
