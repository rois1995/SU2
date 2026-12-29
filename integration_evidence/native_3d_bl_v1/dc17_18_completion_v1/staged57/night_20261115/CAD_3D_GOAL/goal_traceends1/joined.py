"""Build the integrated CAD preparation on the sealed, prescribed initial volume."""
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
    prefix=source("hlpw5_prefix.py","eb0bdf6af17fa2357403af951260bdfb67b8e5ddaf55e32fe3fcd8d684955525")
    prefix=change(prefix,'run = read("'+header+'", "9ac5134dd15b0d393a683cd1cb4dfa8f11c7e7d6c7ff3eca4d31c0ac2c3f396b")',
                  'run = (units/header).read_text()')
    execute(prefix.split("link = shlex.split(")[0])
    engine='#include "../../include/adaptation/CNativeCurvedAtlas3D.hpp"\n#include "../../include/adaptation/CNativeLocalSurface3D.hpp"\n'+engine
    engine=insert(engine, '  SU2Native3D::WriteReference("initial.native_ref", pending, ceiling, held);', """
  if (pending.original->Parameters()->Mobility().version != 2) throw std::runtime_error("Missing crease policy");
""")
    engine=insert(engine,'  SU2Native3D::WriteReference("initial.native_ref", pending, ceiling, held);',
                  Path("recheck.inc").read_text())
    trace=source("build_trace.py","bc69f6fffef04ccd76a13aabef95876d74814952dc64531c4a3af8103925849f").split("unit = ")[0]
    trace=change(trace,'cad = read(name, "783971ee6dab479960e4b39dd7bbe058b3d2493bd73a0e4dfd72d4095a7e5721")',
                 'cad = (units/name).read_text()')
    execute(trace)
    execute(section(levels,'run = change(run, "        if (!loaded_prebl) {",',"# Per-process state only"))
    sheet=source("sheet.py","da46d5a4cc4fad4ec4813b19d3d3b75e3483dfe3e208dde35c813f8de0bef382")
    execute(section(sheet,"def once(","exec(template[:"))
    execute(section(sheet,"def record(","main=once(template["))
    surface=record((units/surface_cpp).read_text())
    execute(section(levels,'cad = "#include <cstdio>',"link = shlex.split("))
    cad=change(cad,'auto log_file = [mpi_rank](std::string prefix) {',
               'auto log_file = [mpi_rank,samples](std::string prefix) { if (samples) return static_cast<FILE*>(nullptr);')
    cad=change(cad,'if (tri_has_valid && (coarse || tri_max > tol_i))','if (forward && tri_has_valid && (coarse || tri_max > tol_i))')
    cad=change(cad,'std::fprintf(coverage_file,','if (coverage_file) std::fprintf(coverage_file,')
    source_text=(root/"build_direct.py").read_text()
    source_text=source_text.replace("    Check(atlas.inside.size() > before);","    if (!samples) Check(atlas.inside.size() > before);")
    execute(section(source_text,'def trace_proof(path):','main=template['))
    os.environ["CPLUS_INCLUDE_PATH"]=str(units/"native_engine3d")+":"+str(private/"Common/include/adaptation")
    shared=(patch_cpp,"native_local/CNativeLocalSurfaceGeometry3D.cpp","native_local/CNativeLocalCore3DShift.cpp")
    shared+=("CNativeBoundaryParameters3D.cpp","CNativeAffineReference.cpp",
             "CNativeGeometryBackend3D.cpp","CNativeCanonicalTrace3D.cpp")
    shared+=("native_local/CNativeLocalCore3DPass.cpp",)
    parts=[compile_unit(src/f,units/f) for f in shared]
    for file in (cpp,name,surface_cpp,*shared):
        entry,=[e for e in commands if e["file"].endswith("/"+(src/file).name)]
        flags=shlex.split(entry["command"])
        print("syntax without OCCT", file,flush=True)
        subprocess.run(flags[:flags.index("-MD")]+["-iquote",str((src/file).parent),"-UHAVE_OCCT","-fsyntax-only",str(units/file)],cwd=build,check=True)
    for file in sorted((private/"UnitTests").rglob("*.cpp")):
        unit=src.parents[2]/file.relative_to(private)
        parts_test=compile_unit(unit,file)
        print("compiled",unit,flush=True)
        if "GeometryBackend" in file.name:
            backend=parts_test
        else:
            assert file.name=="CNativeLocalCore3DSurface_tests.cpp"
            trim=parts_test
    # Link the same units without witness taps or the forced pre-BL stop for the existing regression groups.
    checks=[compile_unit(src/f,units/f) for f in (cpp,name,surface_cpp)]
    driver=shlex.split(subprocess.check_output(
        ["../src/ninja","-f","candidate.ninja","-t","commands","UnitTests/test_driver"],cwd=build,text=True).splitlines()[-1])
    inputs=["UnitTests/test_driver.p/test_driver.cpp.o"]
    subprocess.run(["sha256sum",*inputs],cwd=build,check=True)
    for suite in ("CADPatch3D","LocalCore3DShift","LocalBL3D"):
        # The inlined fixture accessors must resolve the overloads of the same candidate.
        relative=fixtures/("CNative"+suite+"_tests.cpp")
        unit=src.parents[2]/relative
        dest=private/relative
        shutil.copyfile(unit,dest)
        print(hashlib.sha256(dest.read_bytes()).hexdigest(),relative,flush=True)
        inputs.append(compile_unit(unit,dest))
    subprocess.run([driver[0],"-o",str(root/"cadcheck"),*inputs,backend,trim,*checks,*parts,
                    *driver[driver.index("-Wl,--as-needed"):]],cwd=build,check=True)
    (units/"NativeRemeshRun.inc").write_text(run)
    (units/cpp).write_text(engine)
    trace_proof(units/"CNativeCADCoverage3D.inc")
    (units/name).write_text(cad)
    (units/surface_cpp).write_text(surface)
    witness=units/"native_local/CNativeLocalCore3DCADWitness.inc"
    code=insert(witness.read_text(),'    if (queue.empty()) return;',r"""
    if (stats.report)
      std::cout << "WALL_REPAIR round=" << round << " local=" << rows.size() << " edges=" << queue.size()
                << " witnesses=" << samples.size() << " max=" << std::setprecision(17)
                << *std::max_element(error.begin(),error.end()) << std::endl;
""")
    code=insert(code,'      if (result == SurfaceRefusal::None) {',r"""
      if (stats.report)
        std::cout << "WALL_OFFER round=" << round << " a=" << offer.key[0] << " b=" << offer.key[1]
                  << " frac=" << offer.fraction << " before=" << offer.before << " after=" << offer.after
                  << " reason=" << static_cast<int>(result) << std::endl;
""")
    witness.write_text(code)
    print(hashlib.sha256(code.encode()).hexdigest(),witness.name)

    link=shlex.split(subprocess.check_output(
        ["../src/ninja","-f","candidate.ninja","-t","commands","SU2_CFD/src/SU2_CFD"],cwd=build,text=True).splitlines()[-1])
    assert link[1:3]==["-o","SU2_CFD/src/SU2_CFD"]
    rebuild=(cpp,name,surface_cpp)
    for filename in (*rebuild,*shared,"NativeRemeshRun.inc"):
        print(hashlib.sha256((units/filename).read_bytes()).hexdigest(),filename)
    objects=[compile_unit(src/f,units/f) for f in rebuild]
    subprocess.run([link[0],"-o",str(root/"prefix_cfd"),*objects,*parts,*matched(link[3:])],cwd=build,check=True)
