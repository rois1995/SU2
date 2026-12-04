"""CS1 research prototype 2 (scratch only; the chain restores the clean files): longest-edge-path splitting (Rivara LEPP)
in the core's split sweeps, on top of the QC3 print probe (QC3/apply_probe.py).

When the split of edge e is refused by the spoke rule (a new edge would not be shorter than e), the refusal names the rim
vertex R of the longest new spoke and a ring cell that holds e and R. The sweep then tries the longer of the two existing
rim edges (e0, R), (e1, R) instead, and so on along the path. The path only moves to a strictly longer edge and has at most
16 steps, so it ends; every accepted split still obeys the unchanged spoke rule. The first edge is revisited in the next
sweep (deferred). Print-only row CS1_LEPP per length-work call: paths, accepted path splits, path length histogram.
Run from the repository root."""
import runpy
from pathlib import Path

runpy.run_path(str(Path(__file__).resolve().parent.parent / 'QC3/apply_probe.py'))

# ---- Changes.cpp: the spoke refusal names its blocking rim vertex and cell.
path = Path('Common/src/adaptation/native_local/CNativeLocalCore3DChanges.cpp')
t = path.read_text()
a = 'Refusal Mesh::Split(Edge edge, Slot seed, IdSequence& point_ids, uint32_t stamp, size_t cell_limit, PassStats& stats) {'
assert t.count(a) == 1, 'split anchor'
t = t.replace(a, """// CS1 LEPP prototype: the rim vertex and ring cell of the longest new spoke of the last spoke refusal.
Slot cs1_rim = NoSlot, cs1_rim_cell = NoSlot;

""" + a)
a = """    if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit) ||
        std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke)) {
      stats.Count(Refusal::Size);"""
b = """    if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit) ||
        std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke)) {
      double worst = -1;
      for (auto c : ring.cells)
        for (auto rim : cells_[c].vertices)
          if (rim != edge[0] && rim != edge[1]) {
            const double l = TrialLength(middle, points_[rim]);
            if (l > worst) {
              worst = l;
              cs1_rim = rim;
              cs1_rim_cell = c;
            }
          }
      stats.Count(Refusal::Size);"""
assert t.count(a) == 1, 'spoke anchor'
path.write_text(t.replace(a, b))

# ---- Pass.cpp: follow the path in the split sweep.
path = Path('Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp')
t = path.read_text()
t = t.replace('#include <algorithm>\n', '#include <algorithm>\n#include <cstdio>\n', 1)
a = 'size_t Mesh::SplitSweeps(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {'
assert t.count(a) == 1, 'sweeps anchor'
t = t.replace(a, """extern Slot cs1_rim, cs1_rim_cell;
unsigned long long cs1_paths = 0, cs1_path_splits = 0, cs1_depth[17] = {};

""" + a)
a = """      stats.Increment(stats.evaluated_split);
      if (Split(edge, seed, point_ids, sweep_, cell_limit, stats) == Refusal::None) ++accepted;"""
b = """      stats.Increment(stats.evaluated_split);
      // CS1 LEPP prototype: on a spoke refusal, split the longer rim edge that blocks the spoke instead.
      Edge path_edge = edge;
      Slot path_seed = seed;
      for (unsigned depth = 0; depth <= 16; ++depth) {
        cs1_rim = NoSlot;
        const auto result = Split(path_edge, path_seed, point_ids, sweep_, cell_limit, stats);
        if (result == Refusal::None) {
          ++accepted;
          if (depth) {
            ++cs1_path_splits;
            ++cs1_depth[depth];
            if (work_list) deferred.push_back(edge);
          }
          break;
        }
        if (depth == 16 || result != Refusal::Size || cs1_rim == NoSlot || !cells_[cs1_rim_cell].live) break;
        if (depth == 0) ++cs1_paths;
        const Edge ar{path_edge[0], cs1_rim}, br{path_edge[1], cs1_rim};
        const Edge next = Length(ar) >= Length(br) ? ar : br;
        if (Length(next) <= Length(path_edge)) break;  // The path only climbs, so it ends.
        path_edge = next;
        path_seed = cs1_rim_cell;
      }"""
assert t.count(a) == 1, 'split call anchor'
t = t.replace(a, b)
a = """void Mesh::LengthWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {"""
b = """void Mesh::LengthWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  struct Cs1Report {
    ~Cs1Report() {
      std::fprintf(stderr, "CS1_LEPP paths=%llu path_splits=%llu depth=", cs1_paths, cs1_path_splits);
      for (unsigned d = 1; d <= 16; ++d) std::fprintf(stderr, "%llu%s", cs1_depth[d], d < 16 ? "," : "\\n");
    }
  } cs1_report;"""
assert t.count(a) == 1, 'length anchor'
path.write_text(t.replace(a, b))
print('CS1 LEPP prototype applied')
