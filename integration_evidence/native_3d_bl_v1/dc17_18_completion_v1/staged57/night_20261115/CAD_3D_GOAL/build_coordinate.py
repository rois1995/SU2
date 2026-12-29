"""One private M6 build from the projection candidate with the existing H8 and CAD witness observers."""
from pathlib import Path
import hashlib
import os


def pinned(file, expected):
    data = Path(file).read_bytes()
    assert hashlib.sha256(data).hexdigest() == expected, file
    return data.decode()


def change(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)


assert __debug__
projection = pinned("build_projection.py", "3cbd4d79191e2fef39f9db125164afe1df4f296b764ea54ef51e723bc2528ac3")
exec(projection.split("def tests(")[0])
prefix = pinned("hlpw5_prefix.py", "eb0bdf6af17fa2357403af951260bdfb67b8e5ddaf55e32fe3fcd8d684955525")
levels = pinned("build_levels.py", "4b95a33b1e7e72795bf37c2d2702599e58d25d982816d91f29735fc8df117aee")
trace = pinned("build_trace.py", "bc69f6fffef04ccd76a13aabef95876d74814952dc64531c4a3af8103925849f")
exec(trace.split("unit = ")[0])
surface_cpp = "native_local/CNativeLocalCore3DSurface.cpp"
collapse_cpp = "native_local/CNativeLocalCore3DCollapse.cpp"
surface = read(surface_cpp, "c6d8b9d1276de6162b75a8ae619a788854f1072e27554c27782db3249db02fa2")
collapse = read(collapse_cpp, "eb5081cbe382a9ef3d83f85e1d7f8cd9d9174dbd99080990447a59e74ab3107b")
exec(levels[levels.index("# At the unrestricted distance sweep exit"):levels.rindex("link = shlex.split(")])
cad_cpp = name
assert "const bool coarse = false" in cad and "residuals.open" in surface
study = '#include "coordinate.hpp"\n'
surface = study + "extern unsigned study_core, study_pass;\n" + surface
surface = insert(surface, "  point_ids.Take();",
                 "  study::Interpolate(ends[0].id, ends[1].id, point_ids.Peek());")
i = surface.index("Mesh::LengthChoice Mesh::ChooseLengthEdge")
j = surface.index("  if (ring.border)", i)
k = surface.index("  if (locked) return", j)
block = surface[j:k]
for var in ("edge", "side"):
    block = change(block, f"Length({var})",
                   f"study::Demand(points_[{var}[0]], points_[{var}[1]], Length({var}))")
surface = surface[:j] + block + surface[k:]
surface = change(surface, """      const double length = Length(use.edge);
      if (length > LongEdge && EdgeRing(use.edge, use.cell).surface)""", """
      const double length = study::Demand(points_[use.edge[0]], points_[use.edge[1]], Length(use.edge));
      if (length > LongEdge && EdgeRing(use.edge, use.cell).surface)""")
collapse = study + insert(collapse, "  MeasureCollapse(attempt.plan, k, incident, longest_child);", """
  for (const auto& face : children) {
    for (auto v : face) {
      if (v == k || Has(incident, v)) continue;
      if (study::Demand(points_[k], points_[v], Length({k, v})) > LongEdge) return refused(Reason::Size);
    }
  }
""")


def coordinated(unit, sha):
    text = instrument(unit, sha)
    if unit == bl:
        return study + text + "\n" + Path("coordinate.inc").read_text()
    if unit != run:
        return text
    # Reuse the saved-input writer, with the original memory ceiling and the stricter application limit.
    capture = prefix.split('          auto checkpoint = ')[1].split('""")')[0]
    capture = change(capture, "!control.job_memory_limit || peak > control.job_memory_limit",
                     "peak > (uint64_t(19073) << 20) || (control.job_memory_limit && peak > control.job_memory_limit)")
    text = insert(text, "          run_pre_bl_surface_adapt();\n          if (const auto* pre_params",
                  "          auto checkpoint = " + capture)
    for stage, space in [(1, "        "), (2, "          ")]:
        text = insert(text, space + f'dump_cavity_snapshot("pre_pass{stage}");',
                      space + f"study_core = {stage};\n" + space +
                      "bl::study::Plan(workers, working, *preparation.pending->state.original, marker_to_spec, specs, samples);")
    text = insert(text, "      t_pre_bl += workers.seconds() - t_sb;", "      bl::study::Release();")
    text = insert(text, "          counts = pass_mesh.RunPass(point_ids, cell_limit, std::move(counts), options, surface.get(),",
                  "          study_pass = pass;")
    text = change(text, "options.surface_geom_angle_deg = SU2_TYPE::GetValue(config.GetAdap_Geom_Angle());",
                  "options.surface_geom_angle_deg = surface->HasCAD() && study_core ? 0. : SU2_TYPE::GetValue(config.GetAdap_Geom_Angle());")
    text = insert(text, "    if (const char* bl_diag_env = ", """
    const auto normal = bl::study::Normals(wall, frame);
    std::unordered_map<Id, size_t> root_column;
""")
    text = insert(text, "        outer_skin_h.emplace(ms.extrusion.outer_skin.vertex_ids[v], h_skin);",
                  "        root_column.emplace(ms.extrusion.outer_skin.vertex_ids[v], v);")
    text = change(text, "        std::unordered_map<Id, double> h_node;", """
        std::unordered_map<Id, double> h_node;
        std::unordered_map<Id, Id> origin;
        for (auto [pid, h] : outer_skin_h) {
          h_node.emplace(pid, std::clamp(h, hmin, hmax));
          origin.emplace(pid, pid);
        }
        auto relax = [&](Id dst, double offered, Id src) {
          double& h = h_node.at(dst);
          if (offered < h || (offered == h && h < hmax && src < origin.at(dst))) {
            h = offered;
            origin[dst] = src;
          }
        };
""")
    text = change(text, "              const double hi = h_node.at(v[i].id);","")
    text = change(text, """                double& hj = h_node.at(v[j].id);
                if (hi + slope * L < hj) hj = hi + slope * L;
                if (hj + slope * L < hi) h_node.at(v[i].id) = hj + slope * L;""", """
                const Id u = v[i].id, w = v[j].id;
                if (h_node.at(u) < hmax) relax(w, h_node.at(u) + slope * L, origin.at(u));
                if (h_node.at(w) < hmax) relax(u, h_node.at(w) + slope * L, origin.at(w));""")
    text = change(text, "struct HNodePair { uint64_t id; double h; };",
                  "struct HNodePair { uint64_t id; double h; Id src; };")
    text = change(text, "if (hv < hmax * 0.999) loc_h.push_back({uint64_t(pid), hv});",
                  "if (hv < hmax) loc_h.push_back({uint64_t(pid), hv, origin.at(pid)});")
    text = change(text, "if (it != h_node.end() && hp.h < it->second) it->second = hp.h;",
                  "if (it != h_node.end()) relax(it->first, hp.h, hp.src);")
    i = text.index("              const double lreq =", text.index("auto apply_h_node = "))
    j = text.index("\n            }\n          }\n        };",i)
    text = text[:i] + """              bl::study::Constrain(row.sensor[k], normal.at(root_column.at(origin.at(hit->first))), h);""" + text[j:]
    return text


def compile_all(unit, text, tmp):
    if unit == "CNativeRemesher3D.cpp":
        text = include(text, "../../include/adaptation/")
        text = study + "unsigned study_core = 0, study_pass = 0;\n" + text
        text = insert(text, "  *reference=std::move(pending);",
                      prefix.split('engine = insert(engine, "  *reference=std::move(pending);", """')[1].split('""")')[0])
        extra = []
        for obj, cpp in [(cad_cpp,cad), (surface_cpp,surface), (collapse_cpp,collapse)]:
            extra.append(compile_unit(obj, cpp, tmp))
        result = compile_unit(unit, text, tmp)
        # Keep the existing observer's link command and include all private objects once.
        subprocess.run(["ld","-r",result,*extra,"-o",str(tmp/"coordinate.o")], check=True)
        return str(tmp/"coordinate.o")
    return compile_unit(unit, text, tmp)


os.environ["CPLUS_INCLUDE_PATH"] = os.pathsep.join(map(str, (root, overlay, build.parent/"src/Common/include/adaptation")))
observer.read = coordinated
observer.compile_copy = compile_all
observer.main()
