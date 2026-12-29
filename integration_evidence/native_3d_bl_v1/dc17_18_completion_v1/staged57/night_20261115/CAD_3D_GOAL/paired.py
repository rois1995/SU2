"""Private common build of the direct and staged CAD construction on a prescribed initial volume."""
from pathlib import Path
import hashlib
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
from build_h8 import build, root, src, read, insert, commands

assert __debug__ and sys.argv[1:]==["--prebl"]


def source(path,sha):
    raw=Path(path).read_bytes()
    assert hashlib.sha256(raw).hexdigest()==sha,path
    return raw.decode()


def section(text,start,end):
    assert text.count(start)==1,start
    i=text.index(start)
    return text[i:text.index(end,i+1)]


def execute(text):
    exec(compile(text,"private observer","exec"),globals())


levels=source("build_levels.py","4b95a33b1e7e72795bf37c2d2702599e58d25d982816d91f29735fc8df117aee")
advance=source("advance.py","4f6c038d9b5138ff6b758b20cddf22879f97053c8875d507bde6375ca51e1e3d")
linker=source("observe_matched.py","465b423d7ed3c7e725c97ff2b2da40efe0d498abe9ef507c75c45e064ed930c8")
execute(section(levels,"def change(","assert __debug__"))
execute(section(advance,"def instrument(","link=shlex.split("))
execute(section(linker,'legacy = Path(',"main = change("))
with tempfile.TemporaryDirectory(dir=root) as work:
    private=Path(work)
    for folder in src.parents[2].iterdir():
        if folder.is_dir() and folder.name!="Common": (private/folder.name).symlink_to(folder)
    shutil.copytree(src.parents[1]/"include",private/"Common/include",symlinks=True)
    units=private/"Common/src/adaptation"
    shutil.copytree(src,units)
    for diff in ("advance.patch","schedule.patch"):
        subprocess.run(["patch","-p1","--fuzz=0","-i",str(root/diff)],cwd=private,check=True)
    header="native_engine3d/NativeRemeshRun.inc"
    surface_cpp="native_local/CNativeLocalCore3DSurface.cpp"
    patch_cpp="native_local/CNativeLocalCore3DPatch.cpp"
    prefix=source("hlpw5_prefix.py","eb0bdf6af17fa2357403af951260bdfb67b8e5ddaf55e32fe3fcd8d684955525")
    prefix=change(prefix,'run = read("'+header+'", "9ac5134dd15b0d393a683cd1cb4dfa8f11c7e7d6c7ff3eca4d31c0ac2c3f396b")',
                  'run = (units/header).read_text()')
    execute(prefix.split("link = shlex.split(")[0])
    execute(source("build_trace.py","bc69f6fffef04ccd76a13aabef95876d74814952dc64531c4a3af8103925849f").split("unit = ")[0])
    surface=instrument((units/surface_cpp).read_text())
    execute(section(levels,"# Restore the *input*","# Per-process state only"))
    run=change(run,"    const bool staged = cad_wall == core::CADWallStage::Adapt ||\n                        (passes == 1 && cad_wall == core::CADWallStage::Close);",
               """    const bool staged = !std::getenv("DIRECT_CONTROL") &&
                        (cad_wall == core::CADWallStage::Adapt || (passes == 1 && cad_wall == core::CADWallStage::Close));""")
    surface=insert(surface,'  return !queue.empty();',r"""
  if (stats.report) {
    std::ofstream skin("wall-"+std::to_string(int(factor))+"-"+std::to_string(SU2_MPI::GetRank())+".csv");
    skin.exceptions(std::ios::badbit | std::ios::failbit);
    skin << std::setprecision(17);
    for (const auto f : PhysicalFaces()) {
      const auto face = SurfaceFaceAt(f);
      const int cf = geometry.CADFaceForFacet(face.facet);
      if (cf < 0) continue;
      skin << cf << ',' << face.facet;
      for (auto v : face.v) skin << ',' << v;
      for (const auto v : OrientedFace(cells_[f.cell].vertices, f.face)) {
        const auto& node = points_[v].node;
        skin << ',' << node.id << ',' << node.p.x << ',' << node.p.y << ',' << node.p.z;
      }
      skin << ',' << geometry.Tolerance(face.facet) << '\n';
    }
    skin.close();
  }
""")
    execute(section(levels,'cad = "#include <cstdio>',"link = shlex.split("))
    cad='#include <fstream>\n#include <iomanip>\n'+insert(cad,'  if (mpi_rank == 0 && std::getenv("SU2_NATIVE_CAD2_DIAG")) {\n    size_t n_cross',Path("refit.inc").read_text())
    (units/"NativeRemeshRun.inc").write_text(run)
    (units/cpp).write_text(engine)
    (units/name).write_text(cad)
    (units/surface_cpp).write_text(surface)
    link=shlex.split(subprocess.check_output(
        ["../src/ninja","-f","candidate.ninja","-t","commands","SU2_CFD/src/SU2_CFD"],cwd=build,text=True).splitlines()[-1])
    assert link[1:3]==["-o","SU2_CFD/src/SU2_CFD"]
    os.environ["CPLUS_INCLUDE_PATH"]=str(units/"native_engine3d")+":"+str(private/"Common/include/adaptation")
    for filename in (cpp,"NativeRemeshRun.inc",name,surface_cpp,patch_cpp):
        print(hashlib.sha256((units/filename).read_bytes()).hexdigest(),filename)
    objects=[compile_unit(src/f,units/f) for f in (cpp,name,surface_cpp,patch_cpp)]
    subprocess.run([link[0],"-o",str(root/"prefix_cfd"),*objects,*matched(link[3:])],cwd=build,check=True)
