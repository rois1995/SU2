"""Private replay of geometry-driven coarse scheduling with contact and cavity checks."""
from pathlib import Path
import hashlib
import shlex
import shutil
import subprocess
import tempfile
from build_h8 import build, root, src, commands

assert __debug__
def checked(path,digest):
    raw=Path(path).read_bytes()
    assert hashlib.sha256(raw).hexdigest()==digest
    return raw.decode()

def block(s,start,end,part):
    assert s.count(start)==1
    i=s.index(start)
    j=s.index(end,i+1)
    return s[:i]+part+s[j:]

early=checked("early.inc","760ce9f126f90611644d1cbc778d674ed08fee4e1e4aa696dae78d47d24a13f2")
driver="""#include "../../include/adaptation/CNativeCADReference3D.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
"""+block(early,"    budget.caller_bytes=geometry.ResidentBytes();","  }\n};",Path("advance.inc").read_text())
driver=block(driver,'    auto raw=','    double maximum=0;', '''    ReferenceState next;
    if (!LoadReference("../goal_early2/initial.native_ref",next,loaded,reason,ceiling,0,peak,true) || !loaded)
      throw std::runtime_error("New authority "+reason);
    auto ref=SU2NativeCAD::AttachCADToExistingReference(next.original,next.facets,planes,argv[1],"IN",excluded);
''')
driver=block(driver,"      SU2NativeGeometry::AtlasBudget setup;","    SU2NativeGeometry::AtlasBudget budget;",'''      const auto& policy2=next->Mobility();
      if (policy2.roles!=policy.roles || policy2.bodies!=policy.bodies || policy2.angle!=policy.angle ||
          next->GeometryTolerance()!=old->GeometryTolerance()) throw std::runtime_error("Configuration changed");
      state.original=base.reference=ref;
    }
    if (!bl::WriteBLFreeBase(world,"prepared.bin",base,reason)) throw std::runtime_error(reason);
''')
driver=driver.replace("    geometry.Exchange(world,mem,OwnedStorageBytes(base.working));","")
driver=driver.replace('    if (rebuilt.state) base.reference', '    if (!rebuilt.state) throw std::runtime_error("Unpublished");\n    if (rebuilt.state) base.reference')

def instrument(s):
    anchor="  std::map<SurfaceEdge, Candidate> marks;"
    assert s.count(anchor)==1
    s=s.replace(anchor,'''  std::ofstream out("chords-"+std::to_string(SU2_MPI::GetRank())+".csv",
                      factor==16 ? std::ios::out : std::ios::app);
  out.exceptions(std::ios::badbit | std::ios::failbit);
  if (factor==16) out << "level,a,b,ratio,feature,result,id,x,y,z\\n";
  out << std::setprecision(17);
'''+anchor)
    anchor='      if (result == SurfaceRefusal::None) stats.Increment(stats.surface.splits_distance);'
    assert s.count(anchor)==1
    s=s.replace(anchor,anchor+'''
      out << factor << ',' << candidate.ids[0] << ',' << candidate.ids[1] << ',' << -factor*candidate.order
          << ',' << geometry.Feature(candidate.ids) << ',' << int(result);
      if (result==SurfaceRefusal::None) {
        const auto& n=points_.back().node;
        out << ',' << n.id << ',' << n.p.x << ',' << n.p.y << ',' << n.p.z;
      } else out << ",-1,0,0,0";
      out << '\\n';''')
    anchor="      if (alternate.Accepted()) {"
    assert s.count(anchor)==1
    return s.replace(anchor,'''      std::ostringstream log;
      log << "REFILL " << ends[0].id << " " << ends[1].id << " in=" << ring.cells.size()
          << " prepared=" << prep_valid_fail << " exact=" << exact_pos_fail << " out=" << alternate.fresh.size()
          << " x=" << std::setprecision(17) << point.node.p.x << "," << point.node.p.y << "," << point.node.p.z;
      std::cout << log.str() << std::endl;
'''+anchor)

def compile_unit(unit,source):
    entry,=[e for e in commands if e["file"].endswith("/"+unit.name)]
    assert (build/entry["file"]).samefile(unit)
    flags=shlex.split(entry["command"])
    obj=str(source.with_suffix(".o"))
    subprocess.run(flags[:flags.index("-MD")]+["-iquote",str(unit.parent),"-c",str(source),"-o",obj],cwd=build,check=True)
    return obj

link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    private=Path(work)
    for folder in src.parents[2].iterdir():
        if folder.is_dir() and folder.name!="Common": (private/folder.name).symlink_to(folder)
    shutil.copytree(src.parents[1]/"include",private/"Common/include",symlinks=True)
    local=private/"Common/src/adaptation/native_local"
    shutil.copytree(src/"native_local",local)
    subprocess.run(["patch","-p1","--fuzz=0","-i",str(root/"advance.patch")],cwd=private,check=True)
    unit=local.parent/"replay.cpp"
    unit.write_text(driver)
    objs=[compile_unit(src/"CNativeCADReference3D.cpp",unit)]
    for name in ("CNativeLocalCore3DSurface.cpp","CNativeLocalCore3DPatch.cpp"):
        path=local/name
        if name.endswith("Surface.cpp"): path.write_text(instrument(path.read_text()))
        objs.append(compile_unit(src/"native_local"/name,path))
    subprocess.run([link[0],"-o",str(root/"early"),*objs,*libraries],cwd=build,check=True)
