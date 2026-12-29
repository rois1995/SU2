"""Add the common column plan to the pinned 10-degree observer and preserve its CFD objects."""
import hashlib
from pathlib import Path

script = Path("observe_matched.py").read_bytes()
assert __debug__ and hashlib.sha256(script).hexdigest()=="465b423d7ed3c7e725c97ff2b2da40efe0d498abe9ef507c75c45e064ed930c8"
exec(compile(script.decode().rsplit("observer.main()",1)[0],"observe_matched.py","exec"))
# Reuse the two surface hooks, the directional H8 projection and the exact boundary observers.
predictor = prior.decode()
exec(compile(predictor[predictor.index("study = "):predictor.index("observer.read = ")],"build_coordinate.py","exec"))
study = '#include "collar.hpp"\n'


def coupled(unit, sha):
    text = coordinated(unit,sha)
    if unit == run:
        # The candidate pass already enforces the physical bound for a CAD stage.
        text = change(text, "surface->HasCAD() && study_core ? 0. : SU2_TYPE::", "SU2_TYPE::")
        line = "          surface->Exchange(workers, budget, caller_bytes);"
        text = change(text,line,line+"\n          if (cad_wall != core::CADWallStage::Off) core::study::Share(workers, budget, caller_bytes);")
        return change(text, "const auto normal = bl::study::Normals(wall, frame);", """
    bl::study::height_tolerance = h_tol;
    const auto normal = bl::study::Normals(wall, frame, specs);""")
    if unit != bl:
        return text
    # The uncoupled extruder and first-row mode keep their original decomposition.
    start = text.index("BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(")
    before, body = text[:start], text[start:]
    body = insert(body, "  // Detect open wall boundary edges", """
  const study::Growth forecast(wall, frame, specs, options.max_layers);
  const auto order = study::FirstOrder(wall, frame, v_tris);
""")
    body = change(body, "      if (rem <= 1e-15 || rem < 0.25 * next_step[v]) {", """
      const bool limit = layer > forecast.end[v] ||
          std::any_of(v_neighbors[v].begin(), v_neighbors[v].end(),
                      [&](auto w) { return res.vertex_layers[w] + 1 < layer; });
      if (limit || rem <= 1e-15 || rem < 0.25 * next_step[v]) {""")
    split = "BuildLayerTriangleTets(bot, top, act, layer_tets, cnt)"
    assert body.count(split)==2
    body = body.replace(split,"study::Advance(t, layer, order, height_so_far, actual_step, bot, top, act, layer_tets, cnt)")
    body = insert(body, "  result.generated_tets = size_t(next_cid - cell_id_base);", """
  for (size_t v = 0; v < nv; ++v) {
    if (res.vertex_layers[v] > forecast.end[v])
      throw std::runtime_error("BL exceeded available thickness");
    for (auto w : v_neighbors[v])
      if (res.vertex_layers[v] > res.vertex_layers[w] + 1)
        throw std::runtime_error("BL column crossed more than one transition interval");
  }
""")
    body = change(body, "static thread_local std::unordered_map<Id, Vector> shift;", "")
    body = change(body, "static Vector Offset(const BLWallFrame& frame, size_t i)",
                  "static Vector Offset(const BLWallFrame& frame, const Growth& plan, size_t i)")
    body = change(body, "const double h = frame.h0_loc.at(i), miter",
                  "const double h = std::min(plan.height[i], frame.h0_loc.at(i)), miter")
    body = change(body, "(frame.t_loc.at(i) - h)", "(plan.height[i] - h)")
    body = change(body, "  shift.clear();", """  shift.clear();
  created.clear();
  const Growth plan(wall, frame, specs, 48);""")
    body = change(body, "void Release() {", "void Release() { decltype(created)().swap(created);")
    body = change(body, """  if (left != shift.end() && right != shift.end())
    shift[point] = Scale(Add(left->second, right->second), 0.5);""", """  if (left != shift.end() && right != shift.end()) {
    const auto value = Scale(Add(left->second, right->second), 0.5);
    shift[point] = value;
    created.push_back({point, value});
  }""")
    body = change(body, "Normals(const WallSurfaceMesh& wall, const BLWallFrame& frame) {", """
Normals(const WallSurfaceMesh& wall, const BLWallFrame& frame, const std::vector<BLWallSpec>& specs) {
  const Growth plan(wall, frame, specs, 48);""")
    assert body.count("Offset(frame, i)")==2
    body = body.replace("Offset(frame, i)", "Offset(frame, plan, i)")
    return before + Path("collar.inc").read_text() + "\n" + body


observer.read = coupled
observer.compile_copy = compile_all
observer.main()
