"""Reopen the six-rank wall with the same CAD model. Recheck both directions after editing."""
from pathlib import Path
import hashlib

template = Path("advance.py").read_text()
assert __debug__ and hashlib.sha256(template.encode()).hexdigest() == "4f6c038d9b5138ff6b758b20cddf22879f97053c8875d507bde6375ca51e1e3d"
exec(template[:template.index("early=checked(")])
exec(template[template.index("def compile_unit("):template.index("link=shlex.split(")])
setup=checked("sheet.py","da46d5a4cc4fad4ec4813b19d3d3b75e3483dfe3e208dde35c813f8de0bef382")
exec(setup[setup.index('def once('):setup.index('exec(template[:')])
exec(setup[setup.index('def distributed('):setup.index('def record(')])
trace=checked("build_trace.py","bc69f6fffef04ccd76a13aabef95876d74814952dc64531c4a3af8103925849f")
levels=checked("build_levels.py","4b95a33b1e7e72795bf37c2d2702599e58d25d982816d91f29735fc8df117aee")


def prediction():
    # Build exactly the worker-ordered frame from the restored volume, including CAD derivatives and symmetry.
    body=checked("frames.cpp","4c334675b902bb7ccefb1486a5957092f1481b797ac04d597a0e0e74679a961f")
    run=checked(src/"native_engine3d/NativeRemeshRun.inc","e51625145ee4f66ff0fed896607258f763c147d033f3319cd4e18948fd74ac47")
    def part(start,end):
        i=run.index(start)
        return run[i:run.index(end,i)]
    scan=part("    // 2. Scan distributed BL-free working mesh","    // Opt-in reusable pre-BL")
    diff=part("    // CAD-3D / CAD-4A: populate exact OCCT","    const double h_tol =")
    index=part("    const std::array<std::array<unsigned, 3>, 4> fidx",";")+";"
    plan=body[body.index("using namespace SU2Native3D;"):body.index("void Chords(")]
    plan+=body[body.index("void Measure("):body.index("int main(")]
    plan=once(plan,"const std::string& name, size_t ceiling","const std::string& name, const bl::BLFreeBase& base")
    plan=block(plan,"  bl::BLFreeBase base;", "  if (wall.triangles.size()", """
  if (!bl::ValidateBLWallSpecs(specs, reason)) throw std::runtime_error(reason);
  const auto& working = base.working;
""" + index+"\n"+scan+diff.replace("preparation.pending->state.original","base.reference"))
    return "\nnamespace forecast {\n"+plan+"\n}\n"


def assemble(units):
    # Keep traces on the full wall only. A preview uses just the original forward part.
    scope={"cad":distributed((units/"CNativeCADReference3D.cpp").read_text())}
    from build_h8 import insert
    scope["insert"]=insert
    exec(trace[trace.index("cad = insert("):trace.index("unit = ")],scope)
    exec(levels[levels.index('cad = "#include <cstdio>'):levels.rindex("link = shlex.split(")],scope)
    s=once(scope["cad"],"const bool coarse = false;", "const bool coarse = comm == MPI_COMM_SELF;")
    s=once(s,"auto file = std::fopen", "if (comm == MPI_COMM_SELF) return static_cast<FILE*>(nullptr);\n    auto file = std::fopen")
    s=once(s,"auto log_file = [mpi_rank]", "auto log_file = [mpi_rank,comm]")
    s=once(s,"tri_has_valid && (coarse || tri_max > tol_i)", "!coarse && tri_has_valid && tri_max > tol_i")
    s=once(s,"if (coarse) return cert;", "if (coarse) { ::values=glob_m2s; return cert; }")
    driver=Path("direct.inc").read_text()
    driver=once(driver,"namespace SU2NativeLocal3D {", prediction()+"namespace SU2NativeLocal3D {")
    driver=once(driver,'    announce("RESTORED");','    announce("RESTORED");\n    if (!pending) { forecast::Measure(world,state,"goal_curve1",base); announce("FRAME"); }')
    return "#include <vector>\n#include <climits>\nstatic std::vector<double> values;\n"+s+"\n"+driver


def trace_proof(path):
    # Log the first unproved box/triangle without changing any coverage predicate or work limit.
    s=once(path.read_text(),"void Check(bool ok) {\n  if (!ok) throw Incomplete{};",
           '''void Check(bool ok, int line=__builtin_LINE()) {
  if (!ok) {
    std::fprintf(stderr, "UNPROVED line=%d\\n",line);
    throw Incomplete{};
  }''')
    s=once(s,"      Check(!stop && depth < 48);",'''      if (stop || depth>=48) {
        const auto p=pair[0].t[0];
        std::fprintf(stderr,"UNCOVERED depth=%d kind=%d xyz=%.17g %.17g %.17g error=%.17g\\n",depth,kind,
                     p[0]/grid.scale,p[1]/grid.scale,p[2]/grid.scale,error/grid.scale);
      }
      Check(!stop && depth < 48);''')
    s=once(s,"    Check(atlas.inside.size() > before);",'''    std::fprintf(stderr,"CHART face=%zu leaves=%zu targets=%zu visits=%zu\\n",
                 i,atlas.tiles,atlas.inside.size(),atlas.inverse.visits);
    Check(atlas.inside.size() > before);''')
    s=once(s,"++i) Check(forward.prove(wall(i), tri_tol(i)));",'''++i) {
    try {
      Check(forward.prove(wall(i),tri_tol(i)));
    } catch (const Incomplete&) {
      std::fprintf(stderr,"UNPROVED triangle=%zu visits=%zu\\n",i,forward.visits);
      throw;
    }
  }''')
    path.write_text(s)


main=template[template.index("link=shlex.split("):]
main=once(main,'shutil.copytree(src/"native_local",local)','shutil.copytree(src,local.parent)')
main=block(main,'    subprocess.run(["patch"','    objs=[compile_unit(','''    for name in ("joined","continuous","targeted","rim"):
        subprocess.run(["patch","-p1","--fuzz=0","-i",str(root/(name+".patch"))],cwd=private,check=True)
    trace_proof(local.parent/"CNativeCADCoverage3D.inc")
    unit=local.parent/"replay.cpp"
    unit.write_text(assemble(local.parent))
    (root/"generated.cpp").write_text(unit.read_text())
''')
main=once(main,'("CNativeLocalCore3DSurface.cpp","CNativeLocalCore3DPatch.cpp")',
          '("CNativeLocalCore3DSurface.cpp","CNativeLocalCore3DPatch.cpp","CNativeLocalSurfaceGeometry3D.cpp","CNativeLocalCore3DShift.cpp")')
exec(once(main,'        if name.endswith("Surface.cpp"): path.write_text(instrument(path.read_text()))',''))
