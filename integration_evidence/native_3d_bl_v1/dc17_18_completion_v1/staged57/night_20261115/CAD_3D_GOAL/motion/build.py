"""Insert the projected clearance solve into the sealed indexed replay and reuse both H8 audits."""
from pathlib import Path
import hashlib
import shlex
import subprocess
import sys
import tempfile

assert __debug__
def replace(s,old,new):
    assert s.count(old)==1,old
    return s.replace(old,new)

def before(s,marker,name):
    return replace(s,marker,Path(name).read_text()+"\n"+marker)

def between(s,first,last):
    assert s.count(first)==1
    i=s.index(first)
    return s[i:s.index(last,i)]

name="native_local/CNativeLocalBL3D.cpp"
code=Path("../goal_layers2/generated.cpp").read_text()
assert hashlib.sha256(code.encode()).hexdigest()=="7280a2d921d770051449281b3407ea584949e555dd592cb3780d06595d0d47a7"
code=before(code,"BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(","constraint.inc")
code=before(code,"  unsigned assembled_layer = 0;","check.inc")
code=before(code,"      std::vector<uint8_t> stop_wall_local(nv, 0);","solve.inc")
old=between(code,"      std::vector<std::string> bad_samples;","          ++bad_vol_local;")
assert old.count("if (!is_valid_pushed_tet(")==1
code=replace(code,old,replace(old,"for (size_t ci = 0; ci < vol_cells.size(); ++ci)","for (const size_t ci : rejected)"))
outer=Path("plan_outer.cpp").read_text()
audit=between(outer,"    bl::IdSequence pids(","    if (!bl::WriteBLFreeBase(")
hook="""
    SetShapeAdmission(ShapeAdmission::ValidityOnly);
    World& world = workers;
    for (const bool control : {true,false}) {
      const auto input = control ? "../goal_layers2/outer.bin" : "outer.bin";
      bl::BLFreeBase exterior;
      if (!bl::ReadBLFreeBase(workers,input,nullptr,size_t(19073)<<20,exterior,reason))
        throw std::runtime_error(reason);
      auto& cells = exterior.working;
      if (!workers.rank) std::cout << "H8_INPUT " << input << std::endl;
      Id max_point=0, max_cell=0;
      if (control) {
        if (!(std::ifstream("ids.txt") >> max_point >> max_cell)) throw std::runtime_error("ID bounds");
      } else {
        max_cell=c_base+10+ms.generated_tets;
        for (const auto& v : records.nodes) max_point=std::max(max_point,v.node.id);
        for (const auto& item : working)
          for (const auto& v : item.second.cell.v) max_point=std::max(max_point,v.id);
        max_point=workers.reduce<uint64_t>(max_point,CPassiveComm::Op::MAX);
      }
      for (const auto& item : cells) {
        if (item.first>max_cell) throw std::logic_error("Outer cell range");
        for (const auto& v : item.second.cell.v)
          if (v.id>max_point) throw std::logic_error("Outer point range");
      }
"""+audit+"""
      save(control ? "previous.bin" : "after.bin",cells);
    }
    receipt(workers,"H8",start);
"""
code=replace(code,"    active_marker_tolerance=nullptr;",hook+"    active_marker_tolerance=nullptr;")
code=replace(code,"      if (!bl::WriteBLFreeBase(workers,file,snapshot,reason)) throw std::runtime_error(reason);",
             """      if (!bl::WriteBLFreeBase(workers,file,snapshot,reason)) throw std::runtime_error(reason);
      snapshot.working.swap(rows);""")
code='#include "../../../include/adaptation/CNativeLocalCore3D.hpp"\n'+code
print(hashlib.sha256(code.encode()).hexdigest(),"generated.cpp")
Path("generated.cpp").write_text(code)
if len(sys.argv)>1: sys.exit()

from build_h8 import build,root,compile_copy
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    obj=compile_copy(name,code,Path(work))
    subprocess.run([link[0],"-o",str(root/"grow"),obj,*libraries],cwd=build,check=True)
