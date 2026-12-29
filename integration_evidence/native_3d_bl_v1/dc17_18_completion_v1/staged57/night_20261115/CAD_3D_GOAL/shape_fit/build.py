"""Compile the two wall frames from the signed OCCT reader and the unmodified candidate."""
from pathlib import Path
import tempfile, hashlib, subprocess, shlex, sys

def replace(source,old,new):
    assert source.count(old)==1,old
    return source.replace(old,new)

def read(name,sha):
    data=Path(name).read_bytes()
    assert hashlib.sha256(data).hexdigest()==sha
    return data.decode()

def block(source,begin,end):
    a=source.index(begin)
    return source[a:source.index(end,a)]

assert __debug__
if len(sys.argv)>1:
    src=Path(sys.argv[1])
else:
    from build_h8 import src,root,build,compile_copy
file="native_local/CNativeLocalBL3D.cpp"
original=(src/file).read_text()
model=read("../qualified_steps/step.cpp" if len(sys.argv)>1 else "../goal_qualified1/step.cpp","547e701f09bc7330e9f8424c559dcbda65f57f2643ffc7f5a71b624e77a4851e")
begin="BLWallFrame BuildBLWallFrame("
frame=block(original,begin,"BLSurfaceTarget BuildBLSurfaceTarget(")
assert frame in model
stencil=block(frame,"    // Fit 2x2 symmetric shape operator","    // Decision 4(a)")
updated=replace(frame,stencil,Path("stencil.inc").read_text())
prior=replace(frame,begin,"static BLWallFrame PriorFrame(")
code=replace(original,frame,Path("fit.inc").read_text()+Path("check.inc").read_text()+prior+updated)
prefix=block(model,'#include "../../../include/adaptation/CNativeCADReference3D.hpp"\n#include "../../../include/adaptation/CNativeReferenceIO3D.hpp"',"namespace SU2NativeLocal3D {\nnamespace study {\n// Labels")
control=block(model,'static void receipt(World& world,','    const auto normal=bl::study::Normals(wall,frame,specs);')
control=replace(control,'    bl::study::interior.control=std::getenv("LAYER_EXPANDED")!=nullptr;', '    bl::CheckDerivative();')
control=replace(control,block(control,'    // The incidence of a chart', '    bl::BLFreeBase base;'),'')
control=replace(control,'      if (workers.rank==0) {\n        std::ifstream saved','      if (workers.rank==0 && !metric) {\n        std::ifstream saved')
control=replace(control,block(control,'      receipt(workers,"restored",start);','    // CAD-3D / CAD-4A: populate exact OCCT'), '      receipt(workers,"restored",start);\n')
control=replace(control,'      const auto fixed=bl::BuildBLWallFrame(wall,specs);\n      std::ofstream out("plan-','      const auto fixed=bl::PriorFrame(wall,specs,nullptr,nullptr);\n      const auto prior=bl::PriorFrame(wall,specs,&all_h0_samples,&altitudes);\n      std::ofstream out("plan-')
a=control.index('      std::ofstream out("plan-')
control=control[:a]+control[a:].replace('frame.','prior.')
control=replace(control,'      out.close();\n    }\n','      out.close();\n'+Path('export.inc').read_text()+'    }\n')
code='#include <sys/resource.h>\n#include <cstring>\n#include <fstream>\n#include "../../../include/adaptation/CNativeLocalCore3D.hpp"\n'+code+prefix+control+"""
    receipt(workers,"compared",start);
    active_marker_tolerance=nullptr;
"""+model[model.rindex("  } catch (const std::exception& e) {"):]
print(hashlib.sha256(code.encode()).hexdigest(),"frames.cpp",flush=True)
Path("frames.cpp").write_text(code)
if len(sys.argv)>1:sys.exit()
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
libraries=link[link.index("-Wl,--as-needed"):]
with tempfile.TemporaryDirectory(dir=root) as work:
    obj=compile_copy(file,code,Path(work))
    subprocess.run([link[0],"-o",str(root/"frames"),obj,*libraries],cwd=build,check=True)
