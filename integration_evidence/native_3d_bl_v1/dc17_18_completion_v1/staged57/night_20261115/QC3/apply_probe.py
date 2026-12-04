"""QC3 research probe (scratch only; the chain restores the clean files). Print-only stderr rows:
QC3_CORE_PASS / QC3_CORE: at the end of every local-core pass, each cell with core margin < 1.5 (centroid, margin,
surface vertex count). QC3_ENGINE: at the first engine quality census, each q- or J-bad cell (centroid, q, J, surface,
shortest metric edge). Matching the centroids tells whether the cells the engine receives are core leftovers, cells
the core measures as good, or cells made after the core. Run from the repository root."""
from pathlib import Path

core = Path('Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp')
t = core.read_text()
a = """  for (const auto& row : cells_) {
    if (!row.live) continue;
    if (std::all_of(row.vertices.begin(), row.vertices.end(), [this](Slot p) { return points_[p].surface; }))
      stats.Increment(stats.four_surface_cells);
    if (Margin(row.vertices) >= BadMargin) continue;"""
b = """  std::fprintf(stderr, "QC3_CORE_PASS cells=%zu\\n", size_t(live_cells_));
  for (const auto& row : cells_) {
    if (!row.live) continue;
    if (std::all_of(row.vertices.begin(), row.vertices.end(), [this](Slot p) { return points_[p].surface; }))
      stats.Increment(stats.four_surface_cells);
    {
      const double qc3 = Margin(row.vertices);
      if (qc3 < 1.5) {
        double c[3] = {0, 0, 0};
        int surface = 0;
        for (const auto p : row.vertices) {
          c[0] += points_[p].node.p.x / 4;
          c[1] += points_[p].node.p.y / 4;
          c[2] += points_[p].node.p.z / 4;
          surface += points_[p].surface;
        }
        std::fprintf(stderr, "QC3_CORE margin=%.9g surface=%d c=%.17g,%.17g,%.17g\\n", qc3, surface, c[0], c[1], c[2]);
      }
    }
    if (Margin(row.vertices) >= BadMargin) continue;"""
assert t.count(a) == 1, 'core anchor'
t = t.replace(a, b)
if '#include <cstdio>' not in t:
    first = t.index('#include')
    t = t[:first] + '#include <cstdio>\n' + t[first:]
core.write_text(t)

engine = Path('Common/src/adaptation/native_engine3d/EngineReports.cpp')
t = engine.read_text()
a = """  CollectQualityCensus(selection, q_location, j_location, q_features, j_features, q_hist, j_hist, geometry_hist,"""
b = """  if (quality_census_serial == 0) {
    const auto& qc3_working = *context.ownership.working;
    for (const auto& [qc3_id, qc3_row] : selection.census.cells) {
      if (!qc3_row.debt.q_bad && !qc3_row.debt.j_bad) continue;
      const auto qc3_found = qc3_working.find(qc3_id);
      if (qc3_found == qc3_working.end()) continue;
      const auto& v = qc3_found->second.cell.v;
      long double lmin = 1e300L;
      for (const auto& e : qc3_row.edges) lmin = std::min(lmin, selection.census.edges.at(e).measure.length);
      std::fprintf(stderr, "QC3_ENGINE rank=%d stage=%s q=%.9g j=%.9g surface=%d lmin=%.6Lg c=%.17g,%.17g,%.17g\\n",
                   int(context.world.rank), stage, double(qc3_row.q_value), double(qc3_row.j_value),
                   int(qc3_row.surface), lmin, double(v[0].p.x + v[1].p.x + v[2].p.x + v[3].p.x) / 4,
                   double(v[0].p.y + v[1].p.y + v[2].p.y + v[3].p.y) / 4,
                   double(v[0].p.z + v[1].p.z + v[2].p.z + v[3].p.z) / 4);
    }
  }
  CollectQualityCensus(selection, q_location, j_location, q_features, j_features, q_hist, j_hist, geometry_hist,"""
assert t.count(a) == 1, 'engine anchor'
t = t.replace(a, b)
if '#include <cstdio>' not in t:
    first = t.index('#include')
    t = t[:first] + '#include <cstdio>\n' + t[first:]
engine.write_text(t)
print('QC3 probe applied')
