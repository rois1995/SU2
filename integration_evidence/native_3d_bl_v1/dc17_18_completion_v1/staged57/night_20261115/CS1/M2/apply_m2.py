"""CS1 M2 scratch prototype (CS1/CS1_FIX_RESEARCH.txt Option 2 and the derived variant RMAX). Scratch only: the chain
restores the clean files afterwards. Written against production ef1bfee226 (PORT1A, adopted at 25311aa2e4); every edit
asserts its anchor.

Behaviour switch SU2_NATIVE_CS1_SPOKE (read once per process; any other value throws):
  0 or unset : HEAD. The decision code is the HEAD code; the mesh must equal the PORT1A reference.
  RMAX       : derived rule. A split that HEAD refuses is accepted when both halves are shorter than the old edge L
               (HEAD halves rule, unchanged) and every m-rim spoke is shorter than the LONGEST edge of the old ring cells
               (ab included). The longest edge of the cavity then does not grow.
  R125       : tuned comparison. The same, with every spoke shorter than 1.25 L.
Only Mesh::Split changes. Both variants accept a superset of HEAD (their spoke bound is >= L), so a split that HEAD
accepts is unchanged. Not changed, with the reason:
  - SplitInside (quality step, CNativeLocalCore3DChanges.cpp:392-424) has no spoke rule: it accepts only cavities whose
    new edges are <= LongEdge and whose worst margin rises (ImprovedVolumeMargin, :372-390).
  - SplitSurface has the same halves+spokes structure (CNativeLocalCore3DSurface.cpp:450-458), but both production
    callers pass progress_test = false (CNativeLocalCore3DSurface.cpp:621 and :925), so that rule never runs (M1: zero
    surface refusals). It stays as it is.
Termination without the HEAD feeding argument (CNativeLocalCore3DPass.cpp at ef1bfee226): LengthWork runs at most
LengthRoundLimit = 8 rounds (:16, :297-298); each round runs CollapseSweeps and SplitSweeps, each at most
LengthSweepLimit = 50 sweeps (:16, :154, :217); a sweep builds its candidate list once and edits each candidate at most
once (cells stamped in the sweep are deferred, :242-256); Port1Splits is one SplitSweeps call (:267-271); every split
first passes Fits(ring, 2 ring, cell_limit) (CNativeLocalCore3DChanges.cpp:291), so the cell count cannot pass the
memory admission; the pass count is fixed (PassCount / PatchPassCount, NativeRemeshRun.inc:1176). A variant can only
make more sweeps productive, up to these limits; the 'limit' flag of NATIVE3D_LOCAL_CORE shows when a limit is reached.
Print-only (only in reported passes, i.e. under options.timings; no decision reads them):
  CS1M2_PASS (stderr, one row per reported pass and rank): tested (splits that reach the spoke test), head_refused,
    rescued (HEAD refuses, the variant accepts the rule), rescued_done (a rescued split that was committed),
    variant_refused, the class of the longest other ring edge at a HEAD refusal (surface: both ends on the surface;
    border: an end on the rank border; interior), collapses (accepted in CollapseSweeps) and churn (an endpoint made in
    the same LengthWork call, the CS1 definition).
  E probe (PORT1 apply_port1.py, EngineReports): port1_engine_long_r<rank>_<k>.txt, the engine-measure long edges at
    each collapse-generation boundary (k = 0 is the hand-over used for E), written in the run folder.
Usage: apply_m2.py [root]   (root = the repository root; default: the current directory)."""
from pathlib import Path
import sys

ROOT = Path(sys.argv[1]) if len(sys.argv) > 1 else Path('.')
L = ROOT / 'Common/src/adaptation/native_local'
CHANGES = L / 'CNativeLocalCore3DChanges.cpp'
PASS = L / 'CNativeLocalCore3DPass.cpp'
ENGINE = ROOT / 'Common/src/adaptation/native_engine3d/EngineReports.cpp'


def edit(path, pairs):
    text = path.read_text()
    for old, new in pairs:
        assert text.count(old) == 1, f'{path}: anchor not unique or missing:\n{old}'
        text = text.replace(old, new)
    path.write_text(text)


HELPERS = r"""// ---- CS1 M2 scratch prototype: the spoke-rule variant and its print-only counters. ----
enum class M2Spoke { Head, RingMax, Ratio125 };

M2Spoke M2Variant() {
  static const M2Spoke variant = [] {
    const char* value = std::getenv("SU2_NATIVE_CS1_SPOKE");
    if (!value || !std::strcmp(value, "0")) return M2Spoke::Head;
    if (!std::strcmp(value, "RMAX")) return M2Spoke::RingMax;
    if (!std::strcmp(value, "R125")) return M2Spoke::Ratio125;
    throw std::invalid_argument("SU2_NATIVE_CS1_SPOKE must be 0, RMAX or R125.");
  }();
  return variant;
}

const char* M2Name() {
  switch (M2Variant()) {
    case M2Spoke::RingMax: return "RMAX";
    case M2Spoke::Ratio125: return "R125";
    default: return "0";
  }
}

struct M2Counts {
  unsigned long long tested = 0, head_refused = 0, rescued = 0, rescued_done = 0, variant_refused = 0;
  unsigned long long ringmax_surface = 0, ringmax_border = 0, ringmax_interior = 0, collapses = 0, churn = 0;
};
M2Counts m2_counts;
unsigned long long m2_sequence = 0, m2_first_id = 0;

void M2StartLengthWork(unsigned long long first_id) { m2_first_id = first_id; }

void M2NoteCollapse(unsigned long long a, unsigned long long b) {
  ++m2_counts.collapses;
  m2_counts.churn += a >= m2_first_id || b >= m2_first_id;
}

void M2PrintPass() {
  const auto& c = m2_counts;
  std::fprintf(stderr,
               "CS1M2_PASS seq=%llu variant=%s tested=%llu head_refused=%llu rescued=%llu rescued_done=%llu "
               "variant_refused=%llu ringmax_surface=%llu ringmax_border=%llu ringmax_interior=%llu collapses=%llu "
               "churn=%llu\n",
               m2_sequence, M2Name(), c.tested, c.head_refused, c.rescued, c.rescued_done, c.variant_refused,
               c.ringmax_surface, c.ringmax_border, c.ringmax_interior, c.collapses, c.churn);
  m2_counts = M2Counts{};
  ++m2_sequence;
}
// ---- end of the CS1 M2 helpers. ----

"""

SPLIT = 'Refusal Mesh::Split(Edge edge, Slot seed, IdSequence& point_ids, uint32_t stamp, size_t cell_limit, PassStats& stats) {'
HEAD_RULE = """  if (options_.split_progress) {
    // The split removes only ab, so every added edge must be shorter to keep splits from feeding themselves.
    const auto limit = old_length * (1 - 1e-12);
    const auto long_spoke = [&](Slot cell) {
      for (auto rim : cells_[cell].vertices)
        if (rim != edge[0] && rim != edge[1] && !TrialEdgeShorter(middle, points_[rim], limit)) return true;
      return false;
    };
    if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit) ||
        std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke)) {
      stats.Count(Refusal::Size);
      return Refusal::Size;
    }
  }"""
M2_RULE = """  bool m2_rescued = false;
  if (options_.split_progress) {
    // The split removes only ab, so every added edge must be shorter to keep splits from feeding themselves.
    const auto limit = old_length * (1 - 1e-12);
    const auto long_spoke = [&](Slot cell) {
      for (auto rim : cells_[cell].vertices)
        if (rim != edge[0] && rim != edge[1] && !TrialEdgeShorter(middle, points_[rim], limit)) return true;
      return false;
    };
    const bool head_refused = !TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit) ||
                              std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke);
    bool refused = head_refused;
    // CS1 M2: the halves keep the HEAD rule; the spokes are compared with the bound of the variant.
    if (head_refused && M2Variant() != M2Spoke::Head) {
      double spoke_limit = 1.25 * limit;
      if (M2Variant() == M2Spoke::RingMax) {
        double ring_max = old_length;  // the longest edge of the old ring cells, ab included
        for (auto m2_cell : ring.cells) {
          const auto& m2_v = cells_[m2_cell].vertices;
          for (unsigned i = 0; i < 4; ++i)
            for (unsigned j = i + 1; j < 4; ++j) {
              const double length = TrialLength(points_[m2_v[i]], points_[m2_v[j]]);
              if (std::isfinite(length)) ring_max = std::max(ring_max, length);
            }
        }
        spoke_limit = ring_max * (1 - 1e-12);
      }
      const auto long_spoke_variant = [&](Slot cell) {
        for (auto rim : cells_[cell].vertices)
          if (rim != edge[0] && rim != edge[1] && !TrialEdgeShorter(middle, points_[rim], spoke_limit)) return true;
        return false;
      };
      refused = !TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit) ||
                std::any_of(ring.cells.begin(), ring.cells.end(), long_spoke_variant);
      m2_rescued = !refused;
    }
    if (stats.report) {  // CS1 M2 print-only counters
      ++m2_counts.tested;
      if (head_refused) {
        ++m2_counts.head_refused;
        double longest = -1;
        Slot far_a = NoSlot, far_b = NoSlot;
        for (auto m2_cell : ring.cells) {
          const auto& m2_v = cells_[m2_cell].vertices;
          for (unsigned i = 0; i < 4; ++i)
            for (unsigned j = i + 1; j < 4; ++j) {
              const bool is_ab = (m2_v[i] == edge[0] && m2_v[j] == edge[1]) || (m2_v[i] == edge[1] && m2_v[j] == edge[0]);
              const double length = TrialLength(points_[m2_v[i]], points_[m2_v[j]]);
              if (!is_ab && length > longest) {
                longest = length;
                far_a = m2_v[i];
                far_b = m2_v[j];
              }
            }
        }
        if (far_a != NoSlot) {
          const auto& pa = points_[far_a];
          const auto& pb = points_[far_b];
          if (pa.border || pb.border)
            ++m2_counts.ringmax_border;
          else if (pa.surface && pb.surface)
            ++m2_counts.ringmax_surface;
          else
            ++m2_counts.ringmax_interior;
        }
      }
      m2_counts.rescued += m2_rescued;
      m2_counts.variant_refused += refused && M2Variant() != M2Spoke::Head;
    }
    if (refused) {
      stats.Count(Refusal::Size);
      return Refusal::Size;
    }
  }"""
COMMIT = """  Commit(plan, stamp);
  stats.Increment(stats.splits);
  return Refusal::None;
}"""
edit(CHANGES, [
    ('#include <algorithm>\n#include <cmath>\n',
     '#include <algorithm>\n#include <cmath>\n#include <cstdio>\n#include <cstdlib>\n#include <cstring>\n'),
    (SPLIT, HELPERS + SPLIT),
    (HEAD_RULE, M2_RULE),
    (COMMIT, """  Commit(plan, stamp);
  stats.Increment(stats.splits);
  if (stats.report && m2_rescued) ++m2_counts.rescued_done;  // CS1 M2 print-only
  return Refusal::None;
}"""),
])

# ---- Pass.cpp: churn (collapses in CollapseSweeps), the first id of each LengthWork call, the per-pass row. ---------
edit(PASS, [
    ('size_t Mesh::CollapseSweeps(PassStats& stats) {',
     '// CS1 M2 scratch prototype (print-only counters): defined in CNativeLocalCore3DChanges.cpp.\n'
     'void M2StartLengthWork(unsigned long long first_id);\n'
     'void M2NoteCollapse(unsigned long long a, unsigned long long b);\n'
     'void M2PrintPass();\n\n'
     'size_t Mesh::CollapseSweeps(PassStats& stats) {'),
    ("""      stats.Increment(stats.evaluated_collapse);
      if (Collapse(edge, sweep_, stats) == Refusal::None) {
        ++accepted;""",
     """      stats.Increment(stats.evaluated_collapse);
      const unsigned long long m2_a = points_[edge[0]].node.id, m2_b = points_[edge[1]].node.id;
      if (Collapse(edge, sweep_, stats) == Refusal::None) {
        if (stats.report) M2NoteCollapse(m2_a, m2_b);  // CS1 M2 print-only
        ++accepted;"""),
    ("""void Mesh::LengthWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  for (unsigned round = 0; round < LengthRoundLimit; ++round) {""",
     """void Mesh::LengthWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  M2StartLengthWork(point_ids.Peek());  // CS1 M2 print-only (churn reference)
  for (unsigned round = 0; round < LengthRoundLimit; ++round) {"""),
    ("""    ReportResult(stats);
    stats.seconds_quality = check_start - quality_start;""",
     """    ReportResult(stats);
    M2PrintPass();  // CS1 M2 print-only
    stats.seconds_quality = check_start - quality_start;"""),
])

# ---- EngineReports.cpp: the PORT1 E probe (copied from PORT1/apply_port1.py; the file is #included by
# CNativeEngine3D.cpp, so no #include lines are added here, as in PORT1). ----------------------------------------------
edit(ENGINE, [
    ("""// Prints the existing per-rank length-pass row at the generation boundary.
void EngineReports::EmitLengthPass(""",
     """// PORT1 scratch probe (print-only): the sorted endpoint pairs of the edges above MaximumMetricEdge at each
// collapse-generation boundary (the hand-over before the split generation); one file per call and rank.
template <class Edges>
static void Port1WriteEngineLongEdges(int rank, const Edges& edges) {
  static unsigned serial = 0;
  std::vector<std::pair<unsigned long long, unsigned long long>> rows;
  for (const auto& edge : edges) {
    if (!(edge.second.measure.length > MaximumMetricEdge)) continue;
    const unsigned long long a = edge.first[0], b = edge.first[1];
    rows.emplace_back(std::min(a, b), std::max(a, b));
  }
  std::sort(rows.begin(), rows.end());
  char name[64];
  std::snprintf(name, sizeof name, "port1_engine_long_r%d_%u.txt", rank, serial++);
  if (std::FILE* file = std::fopen(name, "w")) {
    for (const auto& [a, b] : rows) std::fprintf(file, "%llu %llu\\n", a, b);
    std::fclose(file);
  }
}

// Prints the existing per-rank length-pass row at the generation boundary.
void EngineReports::EmitLengthPass("""),
    ("""      maximum = std::max(maximum, length);
    }
    std::cout << std::setprecision(17) << "NATIVE3D_LENGTH rank=\"""",
     """      maximum = std::max(maximum, length);
    }
    if (coarsening) Port1WriteEngineLongEdges(world.rank, selection.census.edges);
    std::cout << std::setprecision(17) << "NATIVE3D_LENGTH rank=\""""),
])
print('CS1 M2 prototype applied')
