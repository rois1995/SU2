"""Private 16/4/1 experiment using the exact prefix collector and STEP witness taps."""
from pathlib import Path
import hashlib
import shlex
import subprocess
import sys
import tempfile
from build_h8 import build, root, read, insert, compile_copy


def source_part(filename, sha, end):
    data = Path(filename).read_bytes()
    assert hashlib.sha256(data).hexdigest() == sha
    parts = data.decode().split(end)
    assert len(parts) == 2
    return compile(parts[0], filename, 'exec')


def change(src, old, new):
    assert src.count(old) == 1, old
    return src.replace(old, new)


assert __debug__ and sys.argv[1:] == ["--prebl"]
exec(source_part("hlpw5_prefix.py", "eb0bdf6af17fa2357403af951260bdfb67b8e5ddaf55e32fe3fcd8d684955525", "link = shlex.split("))
exec(source_part("build_trace.py", "bc69f6fffef04ccd76a13aabef95876d74814952dc64531c4a3af8103925849f", "unit = "))
surface_cpp = "native_local/CNativeLocalCore3DSurface.cpp"
surface = read(surface_cpp, "c6d8b9d1276de6162b75a8ae619a788854f1072e27554c27782db3249db02fa2")

# Restore the *input* sidecar with the same communicator, then enter the ordinary passes.
run = change(run, "        if (!loaded_prebl) {", """
        if (!loaded_prebl) throw std::runtime_error("Need a saved composition");
        {""")
run = insert(run, "          run_pre_bl_surface_adapt(checkpoint);", r"""
          if (control.timings) {
            std::ofstream out("height-" + std::to_string(workers.rank) + ".csv");
            out.exceptions(std::ios::failbit | std::ios::badbit);
            out << "x,y,z,h0\n" << std::setprecision(17);
            if (bl_wall_h0_samples)
              for (const auto& s : *bl_wall_h0_samples)
                out << s[0] << ',' << s[1] << ',' << s[2] << ',' << s[3] << '\n';
            out.close();
          }
""")
run = insert(run, '                    << " m2s_fail=" << pcert.mesh_exceeding_tol', """
                    << " s2m_sampled_max=" << pcert.cad_to_mesh_sampled_max << " ref_deflection=" << pcert.ref_deflection
""")
# Per-process state only for this single pre-BL event. Both coarse passes end in the usual border shift.
engine = "unsigned study_core = 0, study_pass = 0, study_level = 1;\n" + engine
run = insert(run, "        dump_cavity_snapshot(\"pre_pass1\");", "        study_core = 1;")
run = insert(run, "          dump_cavity_snapshot(\"pre_pass2\");", "          study_core = 2;")
run = insert(run, "          counts = pass_mesh.RunPass(point_ids, cell_limit, std::move(counts), options, surface.get(),", """
          study_pass = pass;
          study_level = study_core == 1 && pass == 1 ? 16 : study_core == 1 && pass == 2 ? 4 : 1;
""")
surface = "extern unsigned study_core, study_pass, study_level;\n" + surface
surface = insert(surface, "double ReportClock(bool report)", """
double StudyDemandLimit(const SurfaceGeometry& geometry, const SurfaceFace& face) {
  if (study_level > 1 && geometry.CADFaceForFacet(face.facet) >= 0)
    return study_level * geometry.Tolerance(face.facet);
  return geometry.Limit(face);
}
""")
# Delay fine tangential cuts on CAD only. The sensor, split placement, contact guards and floors are unchanged.
surface = change(surface, """      if (length > LongEdge && EdgeRing(use.edge, use.cell).surface)
        candidates.push_back({use, ids, -length});""", """
      if (length <= LongEdge) continue;
      const auto ring = EdgeRing(use.edge, use.cell);
      if (!ring.surface) continue;
      if (study_level > 1 && length <= LongEdge * std::sqrt(study_level)) {
        const auto parents = SurfaceParents(use.edge, ring);
        if (std::any_of(parents.begin(), parents.end(), [&](PhysicalFace p) {
          return geometry.CADFaceForFacet(SurfaceFaceAt(p).facet) >= 0;
        })) continue;
      }
      candidates.push_back({use, ids, -length});""")
surface = change(surface, "std::min(limit, geometry.Limit(SurfaceFaceAt(parent)))",
                 "std::min(limit, StudyDemandLimit(geometry, SurfaceFaceAt(parent)))")
for key in ("base_allowed", "allowed"):
    surface = change(surface, "const double " + key + " = geometry.Limit(face);" if key == "base_allowed" else
                     "const auto allowed = geometry.Limit(face);",
                     "const double " + key + " = StudyDemandLimit(geometry, face);")
surface = change(surface, """            auto [it, inserted] = errors.try_emplace(ids, error);
            if (!inserted) it->second = std::max(it->second, error);""", """
            const double demand = study_level > 1 ? std::sqrt(error / edge_allowed) : error;
            auto [it, inserted] = errors.try_emplace(ids, demand);
            if (!inserted) it->second = std::max(it->second, demand);""")
surface = change(surface, "      ordered.push_back({use, entry.first, -Distance(points_, use.edge)});", """
      const double length = Distance(points_, use.edge);
      const auto found = errors.find(entry.first);
      const double priority = study_level == 1 ? length :
                              found != errors.end() ? found->second : length / (1.0 + length);
      ordered.push_back({use, entry.first, -priority});""")

# At the unrestricted distance sweep exit, use already cached data for each CAD parent.
surface = insert(surface, "      ++stats.surface.left_distance;", "")
surface = insert(surface, """  if (stats.report) {
    for (const auto parent : PhysicalFaces()) {
      const auto face = SurfaceFaceAt(parent);
      const auto& row = sample(face, face.v);""", """
  std::ofstream residuals;
  if (stats.report) {
    residuals.exceptions(std::ios::badbit | std::ios::failbit);
    residuals.open("residual-" + std::to_string(study_core) + "-" + std::to_string(study_pass) + "-" +
                   std::to_string(SU2_MPI::GetRank()) + ".csv");
    residuals << "fid,v0,v1,v2,tol,error,unconverged,dihedral,reason,a,b,refusal\\n" << std::setprecision(17);
  }
""")
surface = insert(surface, """      if (!above(parent, face, row.measured.distances)) continue;

      ++stats.surface.left_distance;""", Path("residual.inc").read_text())
surface = insert(surface, "    stats.surface.seconds_distance += ReportClock(true) - begin;", "    residuals.close();")

cad = "#include <cstdio>\n" + cad
cad = insert(cad, "  std::vector<double> loc_m2s(nt, 0.0);", r"""
  const bool coarse = false;
  auto log_file = [mpi_rank](std::string prefix) {
    auto file = std::fopen((prefix + "-" + std::to_string(mpi_rank) + ".csv").c_str(), "wx");
    if (!file) throw std::runtime_error("Cannot record " + prefix);
    return file;
  };
  auto forward = log_file("witness"), inverse = log_file("inverse"), coverage_file = log_file("coverage_file");
""")
cad = insert(cad, "  cert.within_tolerance = (cert.verdict == CADHausdorffCertificate::Verdict::Passed);", """
  for (auto file : {forward, inverse, coverage_file})
    if (std::ferror(file) || std::fclose(file)) throw std::runtime_error("Incomplete certificate trace");
""")
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "SU2_CFD/src/SU2_CFD"], cwd=build, text=True).splitlines()[-1])
assert link[1:3] == ["-o", "SU2_CFD/src/SU2_CFD"]
with tempfile.TemporaryDirectory(dir=root) as work:
    tmp = Path(work)
    (tmp / "NativeRemeshRun.inc").write_text(run)
    units = [(cpp,engine), (surface_cpp,surface), (name,cad)]
    for filename, text in units + [("NativeRemeshRun.inc",run)]:
        print(hashlib.sha256(text.encode()).hexdigest(), filename)
    objects = [compile_copy(filename, text, tmp) for filename, text in units]
    subprocess.run([link[0], "-o", str(root / "prefix_cfd"), *objects, *link[3:]], cwd=build, check=True)
