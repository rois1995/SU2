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

# QC2 surface edge flip prototype (SU2_NATIVE_QC2_FLIP=1): before the moves, for a seed cell with exactly one physical
# face, each surface edge a-b of that face (metric length descending; both ends surface, not border, not unresolved; not
# a feature or frozen seam edge) is removed: the shell of a-b (all cells with a and b) is replaced by a fan
# triangulation T of its ring polygon c=r0..rn=d (closed by the new surface edge c-d) as cells (a,t) and (b,t), t in T;
# the new physical faces are a-c-d and b-c-d (facets of a-b-c and a-b-d). Up to four fans. The pipeline after the
# proposal is the patch's (interface, staging, screen, trial, decision with the far-face bound, install).
t = p.read_text()
def rep(a, b):
    global t
    assert t.count(a) == 1, (a[:80], t.count(a)); t = t.replace(a, b)
rep("""  bool MoveRung(Slot seed);""", """  bool MoveRung(Slot seed);
  bool FlipRung(Slot seed);
  PatchRefusal RepairFlip(Slot a, Slot b, unsigned fan);
  PatchRefusal ProposeFlip(Attempt& patch, Id a, Id b, Slot sc, Slot sd, unsigned fan);
  size_t qc2_flip_tries_ = 0, qc2_flip_accepted_ = 0;
  std::array<size_t, PatchRefusalCount> qc2_flip_refused_{};""")
rep("""    if (QC2Move() && MoveRung(seed->cell)) continue;""",
    """    if (QC2Flip() && FlipRung(seed->cell)) continue;
    if (QC2Move() && MoveRung(seed->cell)) continue;""")
rep("""  if (QC2Move()) {
    std::fprintf(stderr, "QC2_MOVES closure=%d""", """  if (QC2Flip()) {
    std::fprintf(stderr, "QC2_FLIPS closure=%d tries=%zu accepted=%zu refused=", int(mesh_.options_.closure),
                 qc2_flip_tries_, qc2_flip_accepted_);
    for (auto n : qc2_flip_refused_) std::fprintf(stderr, "%zu,", n);
    std::fprintf(stderr, "\\n");
  }
  if (QC2Move()) {
    std::fprintf(stderr, "QC2_MOVES closure=%d""")
rep("""bool PatchRepair::MoveRung(Slot seed) {""", """bool PatchRepair::FlipRung(Slot seed) {
  const auto& row = mesh_.cells_[seed];
  int physical = -1, count = 0;
  for (unsigned k = 0; k < 4; ++k)
    if (row.neighbors[k] == Physical) physical = k, ++count;
  if (count != 1) return false;
  const auto face = OrientedFace(row.vertices, physical);
  std::vector<std::pair<double, std::pair<Slot, Slot>>> edges;
  for (unsigned k = 0; k < 3; ++k) {
    const Slot a = face[k], b = face[(k + 1) % 3];
    const auto& pa = mesh_.points_[a];
    const auto& pb = mesh_.points_[b];
    if (!pa.surface || !pb.surface || pa.border || pb.border || pa.unresolved || pb.unresolved) continue;
    const auto edge = EdgeOf(pa.node.id, pb.node.id);
    if (geometry_.Feature(edge) || geometry_.FrozenSeamEdge(edge)) continue;
    edges.push_back({-Mesh::Length(pa, pb), {a, b}});
  }
  std::sort(edges.begin(), edges.end());
  for (const auto& [length, edge] : edges)
    for (unsigned fan = 0; fan < 4; ++fan) {
      if (mesh_.points_[edge.first].removed || mesh_.points_[edge.second].removed) break;
      ++qc2_flip_tries_;
      const auto refusal = RepairFlip(edge.first, edge.second, fan);
      ++qc2_flip_refused_[static_cast<size_t>(refusal)];
      if (refusal == PatchRefusal::None) {
        ++qc2_flip_accepted_;
        return true;
      }
      if (refusal == PatchRefusal::NoChange) break;  // no such fan: the ring is shorter
    }
  return false;
}

PatchRefusal PatchRepair::RepairFlip(Slot a, Slot b, unsigned fan) {
  Attempt patch;
  patch.move = true;  // decided with the move rules (far-face bound, no debt for QC2_MOVE=2)
  std::vector<Slot> star;
  if (!CollectStars({a}, PatchMaximumCells, star)) return PatchRefusal::TooBig;
  for (auto cell : star) {
    const auto& v = mesh_.cells_[cell].vertices;
    if (std::find(v.begin(), v.end(), b) != v.end()) patch.region.push_back(cell);
  }
  if (patch.region.empty()) return PatchRefusal::TooBig;
  std::sort(patch.region.begin(), patch.region.end());
  // The two surface faces at a-b give c and d; the new edge c-d must not exist yet.
  Slot sc = NoSlot, sd = NoSlot;
  for (auto cell : patch.region)
    for (unsigned k = 0; k < 4; ++k) {
      if (mesh_.cells_[cell].neighbors[k] != Physical) continue;
      const auto f = OrientedFace(mesh_.cells_[cell].vertices, k);
      if (std::find(f.begin(), f.end(), a) == f.end() || std::find(f.begin(), f.end(), b) == f.end()) continue;
      const Slot third = f[0] != a && f[0] != b ? f[0] : f[1] != a && f[1] != b ? f[1] : f[2];
      (sc == NoSlot ? sc : sd) = third;
    }
  if (sc == NoSlot || sd == NoSlot || sc == sd) return PatchRefusal::Prepare;
  std::vector<Slot> cstar;
  if (!CollectStars({sc}, SIZE_MAX, cstar)) return PatchRefusal::TooBig;
  for (auto cell : cstar) {
    const auto& v = mesh_.cells_[cell].vertices;
    if (std::find(v.begin(), v.end(), sd) != v.end()) return PatchRefusal::Interface;  // c-d exists
  }
  const auto scope = geometry_.OpenPatchScope(LiveBytes());
  Transaction transaction(mesh_, geometry_);
  auto refusal = Copy(patch);
  if (refusal == PatchRefusal::None)
    refusal = ProposeFlip(patch, mesh_.points_[a].node.id, mesh_.points_[b].node.id, sc, sd, fan);
  if (refusal == PatchRefusal::None) refusal = Relabel(patch);
  if (refusal == PatchRefusal::None) refusal = Interface(patch);
  if (refusal == PatchRefusal::None) {
    transaction.OpenPoints();
    StageMoveCells(patch, transaction);
    refusal = Screen(patch);
  }
  if (refusal == PatchRefusal::None) refusal = Trial(patch, transaction);
  if (refusal == PatchRefusal::None) Install(patch, transaction);
  transaction.Undo();
  return refusal;
}

PatchRefusal PatchRepair::ProposeFlip(Attempt& patch, Id a, Id b, Slot sc, Slot sd, unsigned fan) {
  const Id c = mesh_.points_[sc].node.id, d = mesh_.points_[sd].node.id;
  std::map<Id, Node> nodes;
  std::map<Id, std::vector<Id>> adjacency;
  for (const auto& cell : patch.input.cells) {
    std::vector<Id> others;
    for (const auto& n : cell.v) {
      nodes[n.id] = n;
      if (n.id != a && n.id != b) others.push_back(n.id);
    }
    if (others.size() != 2) return PatchRefusal::Prepare;
    adjacency[others[0]].push_back(others[1]);
    adjacency[others[1]].push_back(others[0]);
  }
  std::vector<Id> ring{c};
  Id previous = 0;
  bool first = true;
  while (ring.back() != d && ring.size() <= patch.input.cells.size() + 1) {
    bool found = false;
    Id step = 0;
    for (auto n : adjacency[ring.back()])
      if (first || n != previous) {
        step = n, found = true;
        break;
      }
    if (!found) return PatchRefusal::Prepare;
    previous = ring.back();
    ring.push_back(step);
    first = false;
  }
  if (ring.back() != d || ring.size() != patch.input.cells.size() + 1 || ring.size() < 3) return PatchRefusal::Prepare;
  const size_t m = ring.size();
  if (fan >= m) return PatchRefusal::NoChange;
  std::map<std::array<Id, 3>, Id> kept;  // other physical faces of the shell keep their facets
  Id facet_c = 0, facet_d = 0;
  for (const auto& face : patch.input.surface) {
    std::array<Id, 3> key{face.v[0], face.v[1], face.v[2]};
    std::sort(key.begin(), key.end());
    const bool ab = std::count(key.begin(), key.end(), a) && std::count(key.begin(), key.end(), b);
    if (ab && std::count(key.begin(), key.end(), c)) facet_c = face.facet;
    else if (ab && std::count(key.begin(), key.end(), d)) facet_d = face.facet;
    else kept.emplace(key, face.facet);
  }
  auto& proposal = patch.proposal;
  Id next = patch.region.size();
  for (size_t i = 1; i + 1 < m; ++i) {
    const std::array<Id, 3> tri{ring[fan], ring[(fan + i) % m], ring[(fan + i + 1) % m]};
    for (const Id apex : {a, b}) {
      Cell cell;
      cell.id = next++;
      cell.v = {nodes.at(apex), nodes.at(tri[0]), nodes.at(tri[1]), nodes.at(tri[2])};
      const auto o = SU2Native3D::Orientation(cell.v[0].p, cell.v[1].p, cell.v[2].p, cell.v[3].p);
      if (o == 0) return PatchRefusal::Exact;
      if (o < 0) std::swap(cell.v[2], cell.v[3]);
      proposal.cells.push_back(cell);
      for (unsigned k = 0; k < 4; ++k) {
        const auto f = OrientedFace({0, 1, 2, 3}, k);
        const std::array<Id, 3> ids{cell.v[f[0]].id, cell.v[f[1]].id, cell.v[f[2]].id};
        std::array<Id, 3> key = ids;
        std::sort(key.begin(), key.end());
        const bool cd = std::count(key.begin(), key.end(), c) && std::count(key.begin(), key.end(), d);
        if (cd && std::count(key.begin(), key.end(), a))
          proposal.surface.push_back({ids, facet_c});
        else if (cd && std::count(key.begin(), key.end(), b))
          proposal.surface.push_back({ids, facet_d});
        else if (const auto found = kept.find(key); found != kept.end())
          proposal.surface.push_back({ids, found->second});
      }
    }
  }
  proposal.parameters = patch.input.parameters;
  proposal.coverage = patch.input.coverage;
  std::unique_ptr<SU2Native3D::PlanarReference> context;
  if (!CandidateCall([&] { context = geometry_.PatchParameters(patch.input); })) return PatchRefusal::SubError;
  if (!context) return PatchRefusal::NoGeometry;
  return FinishProposal(patch, *context);
}

bool PatchRepair::MoveRung(Slot seed) {""")
rep("""int QC2Move() {""", """int QC2Flip() {
  static const int value = [] { const char* v = std::getenv("SU2_NATIVE_QC2_FLIP"); return v ? std::atoi(v) : 0; }();
  return value;
}

int QC2Move() {""")
p.write_text(t); print('QC2 flip prototype applied')
