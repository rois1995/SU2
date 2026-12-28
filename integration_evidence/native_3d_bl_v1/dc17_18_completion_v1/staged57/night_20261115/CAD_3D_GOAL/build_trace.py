"""Log the two directions of the frozen STEP test in a private copy of the exact CAD unit."""
from pathlib import Path
import shlex
import subprocess
import tempfile
from build_h8 import build, root, read, insert, compile_copy

name = "CNativeCADReference3D.cpp"
cad = read(name, "783971ee6dab479960e4b39dd7bbe058b3d2493bd73a0e4dfd72d4095a7e5721")
cad = insert(cad, "    uint8_t sample = 0;", """
    double vertex_err = 0, edge_err = 0;
    int max_edge = -1;
    Point target = pc.point, witness = centroid, normal = pc.normal;
""")
cad = insert(cad, "        if (pr.distance > tri_max || tri_ptype == 2) {", """
        if (sample <= 3) vertex_err = std::max(vertex_err, pr.distance);
        if (sample >= 4 && sample <= 6 && pr.distance > edge_err) {
          edge_err = pr.distance;
          max_edge = sample - 4;
        }
        if (pr.distance > tri_max || tri_ptype == 2) {
          target = pr.point;
          normal = pr.normal;
          witness = q;
        }
""")
cad = insert(cad, "    loc_m2s[i] = tri_max;", r"""
    if (tri_has_valid && (coarse || tri_max > tol_i))
      std::fprintf(forward, "%zu,%d,%u,%.17g,%.17g,%.17g,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%u,%.17g,%.17g,%.17g\n",
                   i, tri_face, unsigned(loc_winner[i]), tri_max, vertex_err, edge_err, max_edge,
                   witness.x, witness.y, witness.z, target.x, target.y, target.z, unsigned(tri_ptype),
                   normal.x, normal.y, normal.z);
""")
cad = insert(cad, "  // 2. S -> M via deterministic error-bounded UV reference sampling of every trimmed TopoDS_Face.",
             "  if (coarse) return cert; // Input chord statistics only.")
cad = insert(cad, "  auto record_s2m_sample = ", r"""
  auto inverse_hit = [&](int face, double tol, double distance, Point p, int tri) {
    std::fprintf(inverse, "%d,%.17g,%.17g,%.17g,%.17g,%.17g,%d\n", face, tol, distance, p.x, p.y, p.z, tri);
  };
""")
cad = insert(cad, "    if (d > face_tol) ++loc_s_exceed;", """
    if (d > face_tol) {
      int tri = -1;
      if (nearest_tri_out) tri = *nearest_tri_out;
      else if (dist_to_mesh(q, &tri) != d) throw std::runtime_error("Unstable inverse distance");
      inverse_hit(fid, face_tol, d, q, tri);
    }
""")
cad = insert(cad, "              loc_worst_s2m.push_back({dc, face_tol, int(fi), pc, 0});",
             "              inverse_hit(int(fi), face_tol, dc, pc, tri_out);")
cad = insert(cad, "    if (loc_s2m_dists.size() > samples_before) ++loc_covered_faces;", r"""
    std::fprintf(coverage_file, "%zu,%zu,%llu,%llu,%llu,%llu\n", fi, loc_s2m_dists.size() - samples_before,
                 (unsigned long long)loc_s_exceed, (unsigned long long)loc_depth_exh,
                 (unsigned long long)loc_unproven_s, (unsigned long long)loc_occt_exc);
""")
unit = "#include <cstdio>\nstatic FILE *forward, *inverse, *coverage_file;\nstatic bool coarse;\n" + cad
unit += "\n" + Path("trace.inc").read_text()
link = shlex.split(subprocess.check_output(
    ["../src/ninja", "-t", "commands", "UnitTests/test_driver"], cwd=build, text=True).splitlines()[-1])
with tempfile.TemporaryDirectory(dir=root) as work:
    obj = compile_copy(name, unit, Path(work))
    subprocess.run([link[0], "-o", str(root / "trace"), obj, *link[link.index("-Wl,--as-needed"):]], cwd=build, check=True)
