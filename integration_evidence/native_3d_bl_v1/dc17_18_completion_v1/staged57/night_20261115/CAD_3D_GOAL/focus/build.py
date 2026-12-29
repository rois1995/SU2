"""Insert an explicit fixed-face set at the request boundary of the existing volume focus."""
import hashlib
from pathlib import Path
import shlex
import subprocess as sp
import sys
import tempfile

name = "native_local/CNativeLocalCore3DShift.cpp"
if len(sys.argv)==2:
    src=Path(sys.argv[1])
else:
    from build_h8 import build, root, src, compile_copy
code=(src/name).read_text()
def replace(a,b):
    global code
    assert code.count(a)==1,a
    code=code.replace(a,b)
replace("#include <cmath>","#include <cmath>\n#include <set>")
replace("namespace SU2NativeLocal3D {\nnamespace {",
        "namespace SU2NativeLocal3D {\nusing FixedFaces = std::set<std::array<Id, 3>>;\nnamespace {")
replace("LocalBorder(const Owned& owned, int rank)", "LocalBorder(const Owned& owned, int rank, const FixedFaces& fixed)")
replace("      auto& ids = face.physical ?", """      if (fixed.count(face.key)) {
        if (face.physical) throw std::invalid_argument("Physical binding on a fixed interior face.");
        i = last;
        continue;
      }
      auto& ids = face.physical ?""")
replace("LocalBorder(owned, world.rank)", "LocalBorder(owned, world.rank, fixed)")
replace("size_t retained, bool report) {", "size_t retained, bool report, const FixedFaces& fixed) {")
replace("void Mesh::MarkBorderSurface(", """BorderMeeting MeetBorderPoints(World& world, const Owned& owned, MemoryBudget& budget, size_t retained, bool report) {
  return MeetBorderPoints(world, owned, budget, retained, report, {});
}

void Mesh::MarkBorderSurface(""")
replace("bool pull_short_surface, bool pull_all_surface) {",
        "bool pull_short_surface, bool pull_all_surface, const FixedFaces& fixed) {")
replace("MeetBorderPoints(world, owned, budget, 0, report)", "MeetBorderPoints(world, owned, budget, 0, report, fixed)")
replace('#include "CNativeLocalCore3DCADShift.inc"', '''FocusStats FocusBorders(World& world, Owned& owned, MemoryBudget& budget, bool report, size_t exchange_ceiling,
                        bool pull_long, bool pull_short_surface, bool pull_all_surface) {
  return FocusBorders(world, owned, budget, report, exchange_ceiling, pull_long, pull_short_surface, pull_all_surface, {});
}

#include "CNativeLocalCore3DCADShift.inc"''')
code+="\n"+Path("plan_outer.cpp").read_text().replace('#include "','#include "../../../include/')
replace('    bl::IdSequence pids',Path('focus.inc').read_text()+'    bl::IdSequence pids')
replace('      opts.cap_repair=true;', '''      opts.patch_only=true;
      opts.port1_split=true;
      opts.closure=true;''')
replace('      const auto limit=cells.size()*4+1000;','')
replace('      mesh.Check();\n      mesh.WriteBack', '''      const auto& s=stats.port1;
      std::cout << "SPLIT rank=" << world.rank << " tried=" << s.split_tried << " done=" << s.split_done
                << " size=" << s.spoke << " sign=" << s.positivity << " other=" << s.split_other
                << " physical=" << s.left_physical << " border=" << s.left_border << " blocked=" << s.left_blocked
                << " refused=" << s.left_refused << " limit=" << stats.limit << std::endl;
      mesh.Check();
      mesh.WriteBack''')
replace('    audit("after");','''    audit("after");
    std::cout << "WORK rank=" << world.rank << " modeled=" << budget.maximum_bytes
              << " elapsed=" << world.seconds()-entry << std::endl;''')
assert code.count("const FixedFaces& fixed")==3
print(hashlib.sha256(code.encode()).hexdigest()," focus.cpp",flush=True)
if len(sys.argv)==2: sys.exit()
Path("focus.cpp").write_text(code)
link=shlex.split(sp.check_output(["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],
                                 cwd=build,universal_newlines=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    obj=compile_copy(name,code,Path(work))
    sp.run([link[0],"-o",str(root/"focus"),obj,str(root.parent/"goal_condition1/CNativeLocalCore3DMeasures.cpp.o"),
            *libraries],cwd=build,check=True)
