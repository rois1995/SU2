"""QC2 combined prototype (scratch only): the QC1 staged code (focus shifts + closure pass, DecidePatch) plus the QC2
surface-vertex move rung before the optimizer in every patch pass; a move is decided with the closure rules (far-face
excess bound and debt rule), as M4. Switch: SU2_NATIVE_QC2_MOVE=1 enables the moves (0 = the QC1 staged code alone).
Run from the repository root after the seven QC1 staged files were copied into the tree."""
from pathlib import Path
import re
src = Path(__file__).resolve().parent / 'apply_move.py'
move = src.read_text()
# The member functions block of the move rung, taken verbatim from apply_move.py.
start = move.index('bool PatchRepair::MoveRung(Slot seed) {')
end = move.index('  FinalFaces(patch);\n}', start) + len('  FinalFaces(patch);\n}')
functions = move[start:end].replace('\\\\n', '\\n')
p = Path('Common/src/adaptation/native_local/CNativeLocalCore3DPatch.cpp'); t = p.read_text()
def rep(a, b):
    global t
    assert t.count(a) == 1, (a[:80], t.count(a)); t = t.replace(a, b)
rep("""    bool skin_changed = false;
  };""", """    bool skin_changed = false;
    bool move = false;  // QC2 prototype: a single surface-vertex move
  };""")
rep("""  PatchRefusal Optimize(Attempt& patch);""", """  PatchRefusal Optimize(Attempt& patch);
  // QC2 prototype
  bool MoveRung(Slot seed);
  PatchRefusal RepairMove(Slot vertex, long double step);
  PatchRefusal ProposeMove(Attempt& patch, Id vertex, long double step);
  PatchRefusal FinishProposal(Attempt& patch, const SU2Native3D::PlanarReference& context);
  void StageMoveCells(Attempt& patch, Transaction& transaction);
  size_t qc2_tries_ = 0, qc2_accepted_ = 0, qc2_seeds_ = 0, qc2_seeds_fixed_ = 0;
  double qc2_seconds_ = 0;
  std::array<size_t, PatchRefusalCount> qc2_refused_{};""")
rep("""    ++attempts;
    if (report_) ++counts_.attempts;
    Repair(seed->cell);
  }
}""", """    ++attempts;
    if (report_) ++counts_.attempts;
    if (QC2Move() && MoveRung(seed->cell)) continue;
    Repair(seed->cell);
  }
  if (QC2Move()) {
    std::fprintf(stderr, "QC2_MOVES closure=%d seeds=%zu seeds_fixed=%zu tries=%zu accepted=%zu seconds=%.3f refused=",
                 int(mesh_.options_.closure), qc2_seeds_, qc2_seeds_fixed_, qc2_tries_, qc2_accepted_, qc2_seconds_);
    for (auto n : qc2_refused_) std::fprintf(stderr, "%zu,", n);
    std::fprintf(stderr, "\\n");
  }
}

""" + functions)
rep("""      if (mesh_.options_.closure) patch.old_faces.back().excess = SampledExcess(geometry_, face);""",
    """      if (mesh_.options_.closure || patch.move) patch.old_faces.back().excess = SampledExcess(geometry_, face);""")
rep("""  const bool closure = mesh_.options_.closure;""", """  const bool closure = mesh_.options_.closure || patch.move;""")
# QC2_MOVE=2: moves use the far-face bound but not the debt rule (the M3 rules); 1 = both rules (M4 / C1).
rep("""  if (closure) {
    std::vector<Vertices> region;""", """  if (closure && !(patch.move && QC2Move() == 2)) {
    std::vector<Vertices> region;""")
rep("""// ---- Seeds (ZR1 2.5)""", """int QC2Move() {
  static const int value = [] { const char* v = std::getenv("SU2_NATIVE_QC2_MOVE"); return v ? std::atoi(v) : 0; }();
  return value;
}

// ---- Seeds (ZR1 2.5)""")
for inc in ('#include <cstdio>\n', '#include <cstdlib>\n'):
    if inc not in t:
        t = t.replace('#include <algorithm>\n', '#include <algorithm>\n' + inc, 1)
p.write_text(t); print('QC2 combined prototype applied')

# QC2 leftover probe (print-only, stderr, closure pass only): a histogram of the bad cells at the end of the closure
# patch step by (surface vertices, physical faces, feature vertices = surface vertices of dimension < 2, border vertices).
t = p.read_text()
a = """  if (QC2Move()) {
    std::fprintf(stderr, "QC2_MOVES closure=%d"""
b = """  if (mesh_.options_.closure) {
    std::map<std::array<int, 4>, size_t> classes;
    for (Slot cell = 0; cell < mesh_.cells_.size(); ++cell) {
      const auto& row = mesh_.cells_[cell];
      if (!row.live || !(mesh_.Margin(row.vertices) < BadMargin)) continue;
      std::array<int, 4> key{};
      for (auto v : row.vertices) {
        const auto& point = mesh_.points_[v];
        key[0] += point.surface;
        key[2] += point.surface && geometry_.Dimension(point.node.id) < 2;
        key[3] += point.border;
      }
      for (unsigned k = 0; k < 4; ++k) key[1] += row.neighbors[k] == Physical;
      ++classes[key];
    }
    std::fprintf(stderr, "QC2_LEFTOVER");
    for (const auto& [key, n] : classes) std::fprintf(stderr, " s%dp%df%db%d=%zu", key[0], key[1], key[2], key[3], n);
    std::fprintf(stderr, "\\n");
  }
""" + a
assert t.count(a) == 1; t = t.replace(a, b, 1)
if '#include <map>' not in t:
    t = t.replace('#include <algorithm>\n', '#include <algorithm>\n#include <map>\n', 1)
p.write_text(t); print('QC2 leftover probe applied')

# QC2 leftover probe 2 (print-only): for the bad cells with exactly one physical face, the metric shape of that surface
# triangle (q_tri = 4 sqrt(3) A / (a^2+b^2+c^2) from the metric edge lengths, Heron) in buckets, the apex state
# (free / wall_near), and the cell margin.
t = p.read_text()
a = """    std::fprintf(stderr, "QC2_LEFTOVER");"""
b = """    {
      std::map<std::string, size_t> faces;
      for (Slot cell = 0; cell < mesh_.cells_.size(); ++cell) {
        const auto& row = mesh_.cells_[cell];
        if (!row.live || !(mesh_.Margin(row.vertices) < BadMargin)) continue;
        int physical = -1, count = 0;
        for (unsigned k = 0; k < 4; ++k)
          if (row.neighbors[k] == Physical) physical = k, ++count;
        if (count != 1) continue;
        const auto face = OrientedFace(row.vertices, physical);
        const auto& apex = mesh_.points_[row.vertices[physical]];
        const double la = Mesh::Length(mesh_.points_[face[0]], mesh_.points_[face[1]]);
        const double lb = Mesh::Length(mesh_.points_[face[1]], mesh_.points_[face[2]]);
        const double lc = Mesh::Length(mesh_.points_[face[2]], mesh_.points_[face[0]]);
        const double s = (la + lb + lc) / 2, area2 = std::max(0.0, s * (s - la) * (s - lb) * (s - lc));
        const double q = 4 * std::sqrt(3.0) * std::sqrt(area2) / (la * la + lb * lb + lc * lc);
        const double margin = mesh_.Margin(row.vertices);
        const char* qb = q < 0.3 ? "q<0.3" : q < 0.5 ? "q0.3-0.5" : q < 0.7 ? "q0.5-0.7" : q < 0.9 ? "q0.7-0.9" : "q>=0.9";
        const char* ab = apex.surface ? "apex_surface" : apex.border ? "apex_border" : apex.wall_near ? "apex_wallnear" : "apex_free";
        const char* mb = margin < 0.5 ? "m<0.5" : margin < 0.8 ? "m0.5-0.8" : "m0.8-1";
        ++faces[std::string(qb) + "/" + ab + "/" + mb];
        const double lmax = std::max({la, lb, lc}), lmin = std::min({la, lb, lc});
        ++faces[std::string("edges ") + (lmin < 0.5 ? "min<0.5" : lmin < 0.7 ? "min0.5-0.7" : "min>=0.7") + "/" +
                (lmax > 1.4 ? "max>1.4" : lmax > 1.2 ? "max1.2-1.4" : "max<=1.2")];
      }
      std::fprintf(stderr, "QC2_FACECELLS");
      for (const auto& [key, n] : faces) std::fprintf(stderr, " %s=%zu", key.c_str(), n);
      std::fprintf(stderr, "\\n");
    }
""" + a
assert t.count(a) == 1; t = t.replace(a, b, 1)
for inc in ('#include <cmath>\n', '#include <string>\n'):
    if inc not in t:
        t = t.replace('#include <algorithm>\n', '#include <algorithm>\n' + inc, 1)
p.write_text(t); print('QC2 leftover probe 2 applied')
