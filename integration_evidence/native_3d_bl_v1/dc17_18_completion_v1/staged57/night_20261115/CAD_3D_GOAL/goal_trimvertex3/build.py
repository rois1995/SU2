"""Build the exact private units of the 689823 checkpoint with the binding changes and one offline test."""
from pathlib import Path
import hashlib
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
from build_h8 import build, root, src, read, insert, commands

assert __debug__ and sys.argv[1:]==["--bridge"]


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
    surface=private/fixtures/"CNativeLocalCore3DSurface_tests.cpp"
    original=surface.read_text()
    split=section(original,'void SplitOnRank(', 'local::MemoryBudget ExchangeBudget()')
    split=change(split,'void SplitOnRank(', 'void SplitBridge(')
    split=change(split,'local::IdSequence& cells) {','local::IdSequence& cells, local::RemoteSurface& remote) {')
    split=change(split,'      const auto result = mesh.SplitSurface(', '      local::LocalContactIndex index(mesh);\n      local::ContactContext contact{index,&remote};\n      const auto result = mesh.SplitSurface(')
    split=change(split,'SIZE_MAX, stats, false);','SIZE_MAX, stats, false, true, nullptr, local::HandoverMetricEdge, &contact);')
    split=change(split,'  INFO(reason);','  if (!ok) std::cerr << "BRIDGE_REFUSED " << reason << std::endl;\n  INFO(reason);')
    split=change(split,'local::Mesh mesh(working, true);',"""local::CoreOptions settings;
      settings.surface_splits=true;
      settings.surface_hausd_aniso=true;
      settings.surface_geom_angle_deg=0.;
      settings.min_euclidean_tet_ratio=1./(50.*5.);
      local::Mesh mesh(working,true,settings);""")
    surface.write_text(original+"\nnamespace {\n"+split+"}\n"+Path("bridge.inc").read_text())
    print("test",hashlib.sha256(surface.read_bytes()).hexdigest())
    os.environ["CPLUS_INCLUDE_PATH"]=str(units/"native_engine3d")+":"+str(private/"Common/include/adaptation")
    shared=(patch_cpp,"native_local/CNativeLocalSurfaceGeometry3D.cpp","native_local/CNativeLocalCore3DShift.cpp")
    shared+=("CNativeBoundaryParameters3D.cpp","CNativeAffineReference.cpp",
             "CNativeGeometryBackend3D.cpp","CNativeCanonicalTrace3D.cpp")
    parts=[compile_unit(src/f,units/f) for f in shared]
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
    suites=["CADPatch3D","LocalCore3DShift","LocalBL3D"]
    inputs=["UnitTests/test_driver.p/test_driver.cpp.o"]+[
        "UnitTests/test_driver.p/Common_adaptation_CNative"+s+"_tests.cpp.o" for s in suites]
    subprocess.run(["sha256sum",*inputs],cwd=build,check=True)
    subprocess.run([driver[0],"-o",str(root/"cadcheck"),*inputs,backend,trim,*checks,*parts,
                    *driver[driver.index("-Wl,--as-needed"):]],cwd=build,check=True)
