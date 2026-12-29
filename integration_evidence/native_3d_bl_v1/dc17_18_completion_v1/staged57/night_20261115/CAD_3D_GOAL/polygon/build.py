"""Build the exact private units of the 689823 checkpoint with the connected polygon trial."""
from pathlib import Path
import hashlib
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
from build_h8 import build, root, src, read, insert, commands

assert __debug__ and sys.argv[1:]==["--disk"]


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
        if folder.is_dir() and folder.name not in ("Common","UnitTests"): (private/folder.name).symlink_to(folder)
    shutil.copytree(src.parents[1]/"include",private/"Common/include",symlinks=True)
    fixtures=Path("UnitTests/Common/adaptation")
    shutil.copytree(src.parents[2]/fixtures,private/fixtures,ignore=shutil.ignore_patterns("*.cpp"))
    units=private/"Common/src/adaptation"
    shutil.copytree(src,units)
    for path in sorted((root / "changes").rglob("*")):
        if path.is_file():
            dest=private/path.relative_to(root/"changes")
            dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(path,dest)
    subprocess.run(["sha256sum","CNativeCADCoverage3D.inc","CNativeCADCoverageCharts3D.inc"],cwd=units,check=True)
    header="native_engine3d/NativeRemeshRun.inc"
    surface_cpp="native_local/CNativeLocalCore3DSurface.cpp"
    patch_cpp="native_local/CNativeLocalCore3DPatch.cpp"
    cpp,name="CNativeRemesher3D.cpp","CNativeCADReference3D.cpp"
    os.environ["CPLUS_INCLUDE_PATH"]=str(units/"native_engine3d")+":"+str(private/"Common/include/adaptation")
    shared=(patch_cpp,"native_local/CNativeLocalSurfaceGeometry3D.cpp","native_local/CNativeLocalCore3DShift.cpp")
    shared+=("CNativeBoundaryParameters3D.cpp","CNativeAffineReference.cpp",
             "CNativeGeometryBackend3D.cpp","CNativeCanonicalTrace3D.cpp")

    shared += ("native_local/CNativeLocalCore3DPass.cpp",surface_cpp,name)
    check=(units/patch_cpp)
    raw=check.read_text()
    assert raw.count('#include "CNativeLocalCore3DCADPatch.inc"')==1
    disk=units/"native_local/CNativeLocalCore3DCADDisk.inc"
    code=change(disk.read_text(),"    if (!candidate.Close()) return false;", """    if (targets_ && report_) {
      std::cout << "WALL_CONTOUR";
      for (const auto& entry : candidate.old)
        std::cout << " " << entry.first[0] << "," << entry.first[1] << "," << entry.first[2];
      std::cout << std::endl;
    }
    if (!candidate.Close()) return false;""")
    code=change(code,"    if (wall.empty()) return false;","""    if (targets_ && report_) {
      std::cout << "WALL_ALTERNATIVE";
      for (const auto& f : wall) std::cout << " " << f.v[0] << "," << f.v[1] << "," << f.v[2];
      std::cout << std::endl;
    }
    if (wall.empty()) return false;""")
    print("observer",hashlib.sha256(code.encode()).hexdigest())
    disk.write_text(code)
    # All participants in this standalone replay have the same decoded reference.
    attachment=change((units/name).read_text(),
        '  AssociateReference(*reference, facets, *attachment, stats, 0, 1);',
        '''  int rank=0, size=1;
  MPI_Comm_rank(MPI_COMM_WORLD,&rank);
  MPI_Comm_size(MPI_COMM_WORLD,&size);
  const auto start=MPI_Wtime();
  AssociateReference(*reference, facets, *attachment, stats, rank, size);
  std::cout << "ASSOCIATION rank=" << rank << " seconds=" << MPI_Wtime()-start
            << " trim=" << stats.facets_reassigned_by_trim << " topo=" << stats.facets_reassigned_by_topo
            << " vertices=" << stats.vtx_cad_associated << " facets=" << std::hex << stats.association_digest
            << " points=" << stats.vertex_association_digest << std::dec << std::endl;''')
    (units/name).write_text(attachment+"\n"+Path("disk.inc").read_text().replace('#include "seam.inc"',Path("seam.inc").read_text()).replace('#include "endpoint.inc"',Path("endpoint.inc").read_text()))
    parts=[]
    for f in shared:
        print("compile",f,flush=True)
        parts.append(compile_unit(src/f,units/f))
    driver=shlex.split(subprocess.check_output(
        ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
    subprocess.run([driver[0],"-o",str(root/"early"),*parts,*driver[driver.index("-Wl,--as-needed"):]],cwd=build,check=True)
