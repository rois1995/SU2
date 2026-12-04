"""CS1 research probe 2 (print-only, scratch only; the chain restores the clean files). Production behaviour of build 696
plus stderr rows (every row carries the core length-work call number 'call' of this rank and the round):
  CS1_COLLAPSE : an ACCEPTED collapse (sampled 1 in 4): edge length, whether each endpoint was made in this call
                 (node id >= first id of the call), mean endpoint tensor, edge vector.
  CS1_SPLITREF : a split refused by the spoke rule (split_progress; sampled 1 in 4): old length, longest new edge, which new
                 edge (half or spoke), mean tensor, edge vector, longest-spoke vector.
  CS1_LONG     : at each pass end, every edge still longer than LongEdge: length, ring closed / surface / border / blocked,
                 mean tensor, edge vector.
Offline (analyse_probe2.py): anisotropy sqrt(lmax/lmin) of the tensor and |cos| between the edge and the long (smallest
eigenvalue) direction. Run from the repository root."""
from pathlib import Path

# ---- Pass.cpp: call counter, accepted collapses, long edges at pass end.
path = Path('Common/src/adaptation/native_local/CNativeLocalCore3DPass.cpp')
t = path.read_text()
t = t.replace('#include <algorithm>\n', '#include <algorithm>\n#include <cstdio>\n', 1)
anchor = 'size_t Mesh::CollapseSweeps(PassStats& stats) {'
assert t.count(anchor) == 1
# Shared probe state lives in Pass.cpp; Changes.cpp declares it extern.
t = t.replace(anchor, """// CS1 probe 2 state (print-only).
unsigned long long cs1_call = 0, cs1_first_id = 0, cs1_round = 0, cs1_sample = 0;
void Cs1Tensor(std::FILE* f, const Tensor& a, const Tensor& b) {
  std::fprintf(f, " m=%.9g,%.9g,%.9g,%.9g,%.9g,%.9g", 0.5 * (a.xx + b.xx), 0.5 * (a.xy + b.xy), 0.5 * (a.xz + b.xz),
               0.5 * (a.yy + b.yy), 0.5 * (a.yz + b.yz), 0.5 * (a.zz + b.zz));
}
void Cs1Vector(std::FILE* f, const char* name, Point a, Point b) {
  std::fprintf(f, " %s=%.9g,%.9g,%.9g", name, b.x - a.x, b.y - a.y, b.z - a.z);
}

""" + anchor, 1)
a = """      stats.Increment(stats.evaluated_collapse);
      if (Collapse(edge, sweep_, stats) == Refusal::None) {
        ++accepted;"""
b = """      stats.Increment(stats.evaluated_collapse);
      const auto cs1_a = points_[edge[0]], cs1_b = points_[edge[1]];
      const auto cs1_length = candidate.order;
      if (Collapse(edge, sweep_, stats) == Refusal::None) {
        if (++cs1_sample % 4 == 0) {
          std::fprintf(stderr, "CS1_COLLAPSE call=%llu round=%llu len=%.6g new=%d,%d", cs1_call, cs1_round, cs1_length,
                       int(cs1_a.node.id >= cs1_first_id), int(cs1_b.node.id >= cs1_first_id));
          Cs1Tensor(stderr, cs1_a.tensor, cs1_b.tensor);
          Cs1Vector(stderr, "d", cs1_a.node.p, cs1_b.node.p);
          std::fprintf(stderr, "\\n");
        }
        ++accepted;"""
assert t.count(a) == 1, 'collapse anchor'
t = t.replace(a, b)
a = """void Mesh::LengthWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  for (unsigned round = 0; round < LengthRoundLimit; ++round) {"""
b = """void Mesh::LengthWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  ++cs1_call;
  cs1_first_id = point_ids.Peek();
  for (unsigned round = 0; round < LengthRoundLimit; ++round) {
    cs1_round = round;"""
assert t.count(a) == 1, 'length anchor'
t = t.replace(a, b)
a = """    if (length > LongEdge) {
      const auto ring = EdgeRing(use.edge, use.cell);"""
b = """    if (length > LongEdge) {
      const auto ring = EdgeRing(use.edge, use.cell);
      {
        const auto& pa = points_[use.edge[0]];
        const auto& pb = points_[use.edge[1]];
        std::fprintf(stderr, "CS1_LONG call=%llu len=%.6g closed=%d surface=%d border=%d oversize=%d blocked=%d", cs1_call,
                     length, int(ring.Closed()), int(ring.surface), int(ring.border), int(ring.oversize),
                     int(!ring.cells.empty() && Blocked(ring.cells)));
        Cs1Tensor(stderr, pa.tensor, pb.tensor);
        Cs1Vector(stderr, "d", pa.node.p, pb.node.p);
        std::fprintf(stderr, "\\n");
      }"""
assert t.count(a) == 1, 'long anchor'
t = t.replace(a, b)
path.write_text(t)

# ---- Changes.cpp: split refusals by the spoke rule.
path = Path('Common/src/adaptation/native_local/CNativeLocalCore3DChanges.cpp')
t = path.read_text()
t = t.replace('#include <cmath>\n', '#include <cmath>\n#include <cstdio>\n', 1)
a = 'Refusal Mesh::Split(Edge edge, Slot seed, IdSequence& point_ids, uint32_t stamp, size_t cell_limit, PassStats& stats) {'
assert t.count(a) == 1, 'split anchor'
t = t.replace(a, """extern unsigned long long cs1_call, cs1_round, cs1_sample;
void Cs1Tensor(std::FILE* f, const Tensor& a, const Tensor& b);
void Cs1Vector(std::FILE* f, const char* name, Point a, Point b);

""" + a)
a = """    if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit) ||
        std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke)) {
      stats.Count(Refusal::Size);"""
b = """    if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit) ||
        std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke)) {
      if (++cs1_sample % 4 == 0) {
        double worst = std::max(TrialLength(a, middle), TrialLength(middle, b));
        int kind = 0;  // 0 = a half, 1 = a spoke
        Point far = middle.node.p;
        for (auto c : ring.cells)
          for (auto rim : cells_[c].vertices)
            if (rim != edge[0] && rim != edge[1]) {
              const double l = TrialLength(middle, points_[rim]);
              if (l > worst) {
                worst = l;
                kind = 1;
                far = points_[rim].node.p;
              }
            }
        std::fprintf(stderr, "CS1_SPLITREF call=%llu round=%llu len=%.6g worst=%.6g kind=%d ring=%zu", cs1_call, cs1_round,
                     old_length, worst, kind, ring.cells.size());
        Cs1Tensor(stderr, a.tensor, b.tensor);
        Cs1Vector(stderr, "d", a.node.p, b.node.p);
        Cs1Vector(stderr, "s", middle.node.p, far);
        std::fprintf(stderr, "\\n");
      }
      stats.Count(Refusal::Size);"""
assert t.count(a) == 1, 'spoke anchor'
t = t.replace(a, b)
path.write_text(t)
print('CS1 probe 2 applied')
