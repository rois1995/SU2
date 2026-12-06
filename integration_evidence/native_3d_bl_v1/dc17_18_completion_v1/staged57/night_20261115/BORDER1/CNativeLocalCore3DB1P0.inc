/*!
 * \file CNativeLocalCore3DB1P0.inc
 * \brief BORDER1 probe P0 (SCRATCH, PRINT-ONLY, never committed; N/BORDER1_STUDY.txt section 7). It runs at the end
 *        of the closure-pass patch step (after the QC1 seed loop), only when the worker sets CoreOptions::b1p0_rank
 *        (timings on, closure pass, stage 0). It never installs a change and takes no real point id.
 *
 *        P0a  Each feature (4 vertices, 6 edges, 4 faces) of each core-bad cell (positive hinge debt, core measure) gets
 *             a class: O = a point of the feature is a rank-border point; X = its star holds more than 64 cells;
 *             S = no star point is a border point; F = the rest (border points only in the star).
 *        P0b  A dry ladder on the S and F features in key order: the PORT1 pruned rung list (vertex: moves 1, 1/2,
 *             1/4 toward the star centroid; every feature: the optimizer with work 160), each candidate through
 *             Copy, the proposal, Relabel (private id sequence), Interface, staging, Screen and the geometry trial with
 *             the PORT1 ladder decision (2.3), then the Option 1 rule B3 (no new edge between two border points). The
 *             transaction is always undone. The first candidate that would be accepted ends the feature.
 *        P0c  Every long edge of the mesh at this point, with the reason that keeps it from a local split and, for a
 *             closed unblocked ring, the spoke test of Split and the longest other ring edge with its ring class.
 *        P0d  Every live cell (sorted point ids, bad flag) for the offline claim simulation.
 *        Files in the working directory: b1p0_{features,badcells,edges,cells,summary}_r<rank>.txt; one summary row
 *        NATIVE3D_B1P0 on stdout. Included by CNativeLocalCore3DPatch.cpp inside namespace SU2NativeLocal3D.
 *        Code of the PORT1 prototype (N/PORT1/CNativeLocalCore3DLadder.inc) is reused for the star scan, the interior
 *        move proposal and the ladder decision; every reused part is marked.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

// Probe names carry the prefix B1P0 (no anonymous namespace: the nested probe class uses these types).
constexpr size_t B1P0Candidates = 6000;   // dry candidates per rank (bound of the probe time; the row shows cap_hit)
constexpr size_t B1P0StarCells = 64;      // feature star bound (PORT1 LadderStarCells)
constexpr long double B1P0MoveSteps[] = {1.0L, 0.5L, 0.25L};
constexpr unsigned B1P0Rungs = 4;         // 0-2 moves, 3 optimizer
constexpr double B1P0DebtStep = 1e-6;     // PORT1 2.3 step 3
constexpr Id B1P0IdBase = Id(1) << 59;    // private dry ids: far above every real id, below PatchTemporaryIds

enum class B1P0Class : unsigned { S, F, O, X };
constexpr unsigned B1P0Classes = 4;
const char* const B1P0ClassNames[B1P0Classes] = {"S", "F", "O", "X"};

enum class B1P0Reason : unsigned { Proposal, Screen, Capacity, Geometry, Shape, Count, Size, Measure, B3, Error };
constexpr unsigned B1P0Reasons = 10;
const char* const B1P0ReasonNames[B1P0Reasons] = {"proposal", "screen", "capacity", "geometry", "shape",
                                                  "count",    "size",   "measure",  "b3",       "error"};
constexpr unsigned B1P0Index(B1P0Reason reason) { return static_cast<unsigned>(reason); }
constexpr unsigned B1P0Index(B1P0Class value) { return static_cast<unsigned>(value); }

/*! A feature: kind 1 vertex, 2 edge, 3 face; sorted global ids (unused ids are 0) and their slots in the same order. */
struct B1P0Feature {
  uint8_t kind = 0;
  std::array<Id, 3> ids{};
  std::array<Slot, 3> slots{NoSlot, NoSlot, NoSlot};
  bool operator<(const B1P0Feature& other) const { return std::tie(kind, ids) < std::tie(other.kind, other.ids); }
  bool operator==(const B1P0Feature& other) const { return kind == other.kind && ids == other.ids; }
};

/*! Reused from PORT1 (LadderMeasure): debt sum, positive-debt cells and the metric length of each unique edge. */
struct B1P0Measure {
  long double debt = 0;
  size_t bad = 0;
  std::map<std::array<Id, 2>, double> edges;
  bool finite = true;
};

template <class CellsOf>
B1P0Measure B1P0MeasureCells(const Mesh& mesh, size_t count, const CellsOf& cell_of) {
  B1P0Measure measure;
  const auto& points = mesh.Points();
  for (size_t i = 0; i < count; ++i) {
    const Vertices v = cell_of(i);
    try {
      const auto shape = mesh.Shape(v);
      const auto debt = SU2Native3D::NormalizedShapeHingeDebt(shape.mean_ratio, shape.minimum_scaled_jacobian);
      measure.finite = measure.finite && std::isfinite(double(debt));
      measure.debt += debt;
      measure.bad += debt > 0;
    } catch (const std::runtime_error&) {
      measure.finite = false;
    }
    for (unsigned a = 0; a < 4; ++a)
      for (unsigned b = a + 1; b < 4; ++b) {
        const auto x = points[v[a]].node.id, y = points[v[b]].node.id;
        const std::array<Id, 2> key{std::min(x, y), std::max(x, y)};
        if (measure.edges.count(key)) continue;
        const double length = mesh.Length(Edge{v[a], v[b]});
        measure.finite = measure.finite && std::isfinite(length);
        measure.edges.emplace(key, length);
      }
  }
  return measure;
}

/*! Reused from PORT1 (ChangedExcess): sum max(0, L - MaximumMetricEdge)^2 over the edges of `from` not in `other`. */
double B1P0ChangedExcess(const B1P0Measure& from, const B1P0Measure& other) {
  double excess = 0;
  for (const auto& [key, length] : from.edges) {
    if (other.edges.count(key)) continue;
    const double over = std::max(0.0, length - SU2Native3D::MaximumMetricEdge);
    excess += over * over;
  }
  return excess;
}

// ---- The probe ------------------------------------------------------------------------------------------------------

/*! One probe of one closure pass on one rank. A nested class of PatchRepair, so it uses the patch pipeline. */
class PatchRepair::B1P0Probe {
 public:
  explicit B1P0Probe(PatchRepair& repair)
      : repair_(repair), mesh_(repair.mesh_), rank_(repair.mesh_.options_.b1p0_rank), ids_(B1P0IdBase) {}
  void Run();

 private:
  enum class Scan { Fits, Oversize, Gone };
  struct Row {
    B1P0Class cls = B1P0Class::S;
    size_t star = 0;
    bool evaluated = false;
    int first = -1;  // first rung that would be accepted (0-2 move, 3 optimizer), -1 none
  };

  void AppendFeatures(Slot cell, std::vector<B1P0Feature>& out) const;
  B1P0Feature Feature(uint8_t kind, std::initializer_list<Slot> points) const;
  Scan StarOf(const B1P0Feature& feature, std::vector<Slot>& star) const;
  long double CellDebt(Slot cell) const;
  bool SurfaceMovable(Slot point) const;
  bool Interior(Slot point) const { return !mesh_.points_[point].surface && !mesh_.points_[point].border; }
  bool NewBorderEdge(const Attempt& patch) const;
  B1P0Class Classify(const B1P0Feature& feature, size_t& star_size) const;
  int DryFeature(const B1P0Feature& feature, B1P0Class cls);
  bool Candidate(B1P0Class cls, unsigned rung, const std::vector<Slot>& star,
                 const std::function<PatchRefusal(Attempt&)>& propose, bool optimizer_rows);
  void WriteEdges(std::FILE* file) const;
  void WriteCells(std::FILE* file) const;
  std::FILE* Open(const char* stem) const;

  PatchRepair& repair_;
  Mesh& mesh_;
  int rank_;
  IdSequence ids_;  // private: the dry candidates never take a real id
  size_t candidates_ = 0;
  bool cap_hit_ = false;
  std::array<std::array<size_t, B1P0Rungs>, B1P0Classes> cand_{}, acc_{};
  std::array<std::array<size_t, B1P0Reasons>, B1P0Classes> ref_{};
};

void PatchRepair::B1P0Run() { B1P0Probe(*this).Run(); }

// ---- Features and stars (the star scan and the movable predicate are PORT1's) -------------------------------------------

B1P0Feature PatchRepair::B1P0Probe::Feature(uint8_t kind, std::initializer_list<Slot> points) const {
  std::vector<std::pair<Id, Slot>> rows;
  for (auto slot : points) rows.emplace_back(mesh_.points_[slot].node.id, slot);
  std::sort(rows.begin(), rows.end());
  B1P0Feature feature;
  feature.kind = kind;
  for (size_t k = 0; k < rows.size(); ++k) {
    feature.ids[k] = rows[k].first;
    feature.slots[k] = rows[k].second;
  }
  return feature;
}

void PatchRepair::B1P0Probe::AppendFeatures(Slot cell, std::vector<B1P0Feature>& out) const {
  // The engine's RepairKeys order: 4 vertices, 6 edges, 4 faces (the face opposite each vertex).
  const auto v = mesh_.cells_[cell].vertices;
  for (unsigned i = 0; i < 4; ++i) out.push_back(Feature(1, {v[i]}));
  for (unsigned i = 0; i < 4; ++i)
    for (unsigned j = i + 1; j < 4; ++j) out.push_back(Feature(2, {v[i], v[j]}));
  for (unsigned k = 0; k < 4; ++k) out.push_back(Feature(3, {v[(k + 1) % 4], v[(k + 2) % 4], v[(k + 3) % 4]}));
}

PatchRepair::B1P0Probe::Scan PatchRepair::B1P0Probe::StarOf(const B1P0Feature& feature,
                                                             std::vector<Slot>& star) const {
  // Every live cell that holds all points of the feature, found in the local vertex star of its first point.
  star.clear();
  const unsigned count = feature.kind;
  const auto first = feature.slots[0];
  const auto start = mesh_.points_[first].incident;
  if (start == NoSlot) return Scan::Gone;
  std::vector<Slot> walk{start};
  for (size_t i = 0; i < walk.size(); ++i) {
    if (walk.size() > SU2Native3D::MaximumDirectoryScan) return Scan::Oversize;
    const auto& cell = mesh_.cells_[walk[i]];
    bool all = true;
    for (unsigned k = 1; k < count; ++k)
      all = all && std::find(cell.vertices.begin(), cell.vertices.end(), feature.slots[k]) != cell.vertices.end();
    if (all) star.push_back(walk[i]);
    for (unsigned k = 0; k < 4; ++k) {
      const auto n = cell.neighbors[k];
      if (cell.vertices[k] == first || n < 0) continue;
      if (!Contains(walk, static_cast<Slot>(n))) walk.push_back(static_cast<Slot>(n));
    }
  }
  if (star.empty()) return Scan::Gone;
  std::sort(star.begin(), star.end());
  return star.size() > B1P0StarCells ? Scan::Oversize : Scan::Fits;
}

long double PatchRepair::B1P0Probe::CellDebt(Slot cell) const {
  try {
    const auto shape = mesh_.Shape(mesh_.cells_[cell].vertices);
    return SU2Native3D::NormalizedShapeHingeDebt(shape.mean_ratio, shape.minimum_scaled_jacobian);
  } catch (const std::runtime_error&) {
    return INFINITY;
  }
}

bool PatchRepair::B1P0Probe::SurfaceMovable(Slot slot) const {
  // The MoveRung predicate (QC1 2.5): surface, not border, not unresolved, on a sheet, not a frozen seam point.
  const auto& point = mesh_.points_[slot];
  const Id id = point.node.id;
  return point.surface && !point.border && !point.unresolved && repair_.geometry_.Dimension(id) == 2 &&
         !repair_.geometry_.FrozenSeamPoint(id);
}

B1P0Class PatchRepair::B1P0Probe::Classify(const B1P0Feature& feature, size_t& star_size) const {
  star_size = 0;
  for (unsigned k = 0; k < feature.kind; ++k)
    if (mesh_.points_[feature.slots[k]].border) return B1P0Class::O;
  std::vector<Slot> star;
  const auto scan = StarOf(feature, star);
  star_size = star.size();
  if (scan != Scan::Fits) return B1P0Class::X;
  for (auto cell : star)
    for (auto p : mesh_.cells_[cell].vertices)
      if (mesh_.points_[p].border) return B1P0Class::F;
  return B1P0Class::S;
}

bool PatchRepair::B1P0Probe::NewBorderEdge(const Attempt& patch) const {
  // Option 1 rule B3: a new edge (not an edge of the old cells) whose two ends are rank-border points.
  std::set<std::pair<Slot, Slot>> old_edges;
  for (auto cell : patch.region) {
    const auto& v = mesh_.cells_[cell].vertices;
    for (unsigned i = 0; i < 4; ++i)
      for (unsigned j = i + 1; j < 4; ++j) old_edges.insert(std::minmax(v[i], v[j]));
  }
  for (const auto& v : patch.fresh)
    for (unsigned i = 0; i < 4; ++i)
      for (unsigned j = i + 1; j < 4; ++j)
        if (!old_edges.count(std::minmax(v[i], v[j])) && mesh_.points_[v[i]].border && mesh_.points_[v[j]].border)
          return true;
  return false;
}

// ---- Dry candidates ---------------------------------------------------------------------------------------------------

bool PatchRepair::B1P0Probe::Candidate(B1P0Class cls, unsigned rung, const std::vector<Slot>& star,
                                       const std::function<PatchRefusal(Attempt&)>& propose, bool optimizer_rows) {
  // The PORT1 LadderAttempt pipeline without Install: the transaction is undone in every case.
  ++candidates_;
  ++cand_[B1P0Index(cls)][rung];
  auto reason = B1P0Reason::Proposal;
  bool accepted = false;
  try {
    Attempt patch;
    patch.dry = true;
    patch.dry_ids = &ids_;
    patch.region = star;
    unsigned stage = 0;
    const auto scope = repair_.geometry_.OpenPatchScope(repair_.LiveBytes());
    Transaction transaction(mesh_, repair_.geometry_);
    auto refusal = repair_.Copy(patch);
    if (refusal == PatchRefusal::None) refusal = propose(patch);
    if (refusal == PatchRefusal::None) refusal = repair_.Relabel(patch);
    if (refusal == PatchRefusal::None) refusal = repair_.Interface(patch);
    if (refusal == PatchRefusal::None) {
      stage = 1;
      transaction.OpenPoints();
      if (optimizer_rows)
        repair_.StageCells(patch, transaction);
      else
        repair_.StageSurfaceCells(patch, transaction);
      refusal = repair_.Screen(patch);
    }
    if (refusal == PatchRefusal::None) {
      stage = 2;
      patch.dry_reason = B1P0Index(B1P0Reason::Geometry);
      refusal = repair_.Trial(patch, transaction);
    }
    if (refusal == PatchRefusal::None) {
      accepted = !NewBorderEdge(patch);
      if (!accepted) reason = B1P0Reason::B3;
    } else if (stage == 1) {
      reason = refusal == PatchRefusal::Memory ? B1P0Reason::Capacity : B1P0Reason::Screen;
    } else if (stage == 2) {
      reason = static_cast<B1P0Reason>(patch.dry_reason);
    }
    transaction.Undo();
  } catch (const std::exception&) {
    accepted = false;
    reason = B1P0Reason::Error;  // the transaction destructor has undone the candidate
  }
  if (accepted)
    ++acc_[B1P0Index(cls)][rung];
  else
    ++ref_[B1P0Index(cls)][B1P0Index(reason)];
  return accepted;
}

int PatchRepair::B1P0Probe::DryFeature(const B1P0Feature& feature, B1P0Class cls) {
  std::vector<Slot> star;
  if (StarOf(feature, star) != Scan::Fits) return -1;
  if (feature.kind == 1) {
    const Slot v = feature.slots[0];
    const Id vid = feature.ids[0];
    const bool interior = Interior(v);
    if (interior || SurfaceMovable(v))
      for (unsigned rung = 0; rung < 3; ++rung) {
        const long double step = B1P0MoveSteps[rung];
        const auto propose = [&](Attempt& p) {
          return interior ? repair_.ProposeInteriorMove(p, vid, step) : repair_.ProposeMove(p, vid, step);
        };
        if (Candidate(cls, rung, star, propose, false)) return int(rung);
      }
  }
  const auto optimize = [&](Attempt& p) { return repair_.Optimize(p); };  // work 160 for a dry attempt
  return Candidate(cls, 3, star, optimize, true) ? 3 : -1;
}

// ---- P0c and P0d ----------------------------------------------------------------------------------------------------

void PatchRepair::B1P0Probe::WriteEdges(std::FILE* file) const {
  // reason: physical | border | oversize | blocked | refused. For refused: spoke (1 when the spoke test of Split
  // refuses), the longest other edge of the ring cells, its length, its ring class (local|border|physical|oversize),
  // and rim_border (1 when a ring point other than a and b is a border point).
  const auto& points = mesh_.points_;
  for (const auto& use : mesh_.Edges()) {
    const double length = mesh_.Length(use.edge);
    if (!(length > LongEdge)) continue;
    const auto& a = points[use.edge[0]];
    const auto& b = points[use.edge[1]];
    const auto ring = mesh_.EdgeRing(use.edge, use.cell);
    const char* reason = ring.surface ? "physical" : ring.border ? "border" : ring.oversize ? "oversize"
                         : mesh_.Blocked(ring.cells) ? "blocked" : "refused";
    std::fprintf(file, "%llu %llu %.9g %s", (unsigned long long)a.node.id, (unsigned long long)b.node.id, length,
                 reason);
    if (std::string(reason) != "refused") {
      std::fprintf(file, "\n");
      continue;
    }
    // The spoke test of Split (split_progress): every new edge from the midpoint is shorter than the split edge.
    PointRow middle;
    middle.node = {0, {0.5 * (a.node.p.x + b.node.p.x), 0.5 * (a.node.p.y + b.node.p.y), 0.5 * (a.node.p.z + b.node.p.z)}};
    middle.tensor = {0.5 * (a.tensor.xx + b.tensor.xx), 0.5 * (a.tensor.xy + b.tensor.xy), 0.5 * (a.tensor.xz + b.tensor.xz),
                     0.5 * (a.tensor.yy + b.tensor.yy), 0.5 * (a.tensor.yz + b.tensor.yz), 0.5 * (a.tensor.zz + b.tensor.zz)};
    const double limit = length * (1 - 1e-12);
    bool spoke = !(Mesh::Length(a, middle) < limit) || !(Mesh::Length(middle, b) < limit);
    bool rim_border = false;
    Edge blocker{NoSlot, NoSlot};
    Slot blocker_cell = NoSlot;
    double blocker_length = -1;
    for (auto cell : ring.cells) {
      const auto& v = mesh_.cells_[cell].vertices;
      for (auto rim : v) {
        if (rim == use.edge[0] || rim == use.edge[1]) continue;
        rim_border = rim_border || points[rim].border;
        spoke = spoke || !(Mesh::Length(middle, points[rim]) < limit);
      }
      for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = i + 1; j < 4; ++j) {
          const Edge edge{std::min(v[i], v[j]), std::max(v[i], v[j])};
          if ((edge[0] == use.edge[0] && edge[1] == use.edge[1]) || (edge[0] == use.edge[1] && edge[1] == use.edge[0]))
            continue;
          const double other = mesh_.Length(edge);
          if (other > blocker_length) {
            blocker_length = other;
            blocker = edge;
            blocker_cell = cell;
          }
        }
    }
    const char* blocker_ring = "none";
    if (blocker_cell != NoSlot) {
      const auto other = mesh_.EdgeRing(blocker, blocker_cell);
      blocker_ring = other.surface ? "physical" : other.border ? "border" : other.oversize ? "oversize" : "local";
    }
    std::fprintf(file, " %d %llu %llu %.9g %s %d\n", int(spoke),
                 (unsigned long long)(blocker_cell != NoSlot ? points[blocker[0]].node.id : 0),
                 (unsigned long long)(blocker_cell != NoSlot ? points[blocker[1]].node.id : 0), blocker_length,
                 blocker_ring, int(rim_border));
  }
}

void PatchRepair::B1P0Probe::WriteCells(std::FILE* file) const {
  for (Slot cell = 0; cell < mesh_.cells_.size(); ++cell) {
    if (!mesh_.cells_[cell].live) continue;
    const auto key = mesh_.Key(mesh_.cells_[cell].vertices);
    std::fprintf(file, "%llu %llu %llu %llu %d\n", (unsigned long long)key[0], (unsigned long long)key[1],
                 (unsigned long long)key[2], (unsigned long long)key[3], int(CellDebt(cell) > 0));
  }
}

std::FILE* PatchRepair::B1P0Probe::Open(const char* stem) const {
  char name[96];
  std::snprintf(name, sizeof name, "b1p0_%s_r%d.txt", stem, rank_);
  return std::fopen(name, "w");
}

// ---- The run ----------------------------------------------------------------------------------------------------------

void PatchRepair::B1P0Probe::Run() {
  const double start = SU2_MPI::Wtime();
  // P0a: the bad cells and their features, classified on the live mesh.
  std::vector<Slot> bad;
  std::vector<B1P0Feature> features;
  for (Slot cell = 0; cell < mesh_.cells_.size(); ++cell) {
    if (!mesh_.cells_[cell].live || !(CellDebt(cell) > 0)) continue;
    bad.push_back(cell);
    AppendFeatures(cell, features);
  }
  std::sort(features.begin(), features.end());
  features.erase(std::unique(features.begin(), features.end()), features.end());
  std::vector<Row> rows(features.size());
  std::array<size_t, B1P0Classes> classes{};
  for (size_t i = 0; i < features.size(); ++i) {
    rows[i].cls = Classify(features[i], rows[i].star);
    ++classes[B1P0Index(rows[i].cls)];
  }
  // P0b: the dry ladder on the S and F features, in key order, until the candidate bound.
  for (size_t i = 0; i < features.size(); ++i) {
    if (rows[i].cls != B1P0Class::S && rows[i].cls != B1P0Class::F) continue;
    if (candidates_ >= B1P0Candidates) {
      cap_hit_ = true;
      continue;
    }
    rows[i].evaluated = true;
    rows[i].first = DryFeature(features[i], rows[i].cls);
  }
  // Per bad cell: its feature classes and whether an S or an F feature would be repaired.
  const auto index_of = [&](const B1P0Feature& feature) {
    return size_t(std::lower_bound(features.begin(), features.end(), feature) - features.begin());
  };
  if (auto* file = Open("features")) {
    for (size_t i = 0; i < features.size(); ++i)
      std::fprintf(file, "%u %llu %llu %llu %s %zu %d %d\n", unsigned(features[i].kind),
                   (unsigned long long)features[i].ids[0], (unsigned long long)features[i].ids[1],
                   (unsigned long long)features[i].ids[2], B1P0ClassNames[B1P0Index(rows[i].cls)], rows[i].star,
                   int(rows[i].evaluated), rows[i].first);
    std::fclose(file);
  }
  if (auto* file = Open("badcells")) {
    for (auto cell : bad) {
      std::vector<B1P0Feature> own;
      AppendFeatures(cell, own);
      std::array<size_t, B1P0Classes> count{};
      bool reach_s = false, reach_f = false, all_s = true, all_f = true;
      for (const auto& feature : own) {
        const auto& row = rows[index_of(feature)];
        ++count[B1P0Index(row.cls)];
        if (row.cls == B1P0Class::S) {
          reach_s = reach_s || row.first >= 0;
          all_s = all_s && row.evaluated;
        } else if (row.cls == B1P0Class::F) {
          reach_f = reach_f || row.first >= 0;
          all_f = all_f && row.evaluated;
        }
      }
      const auto key = mesh_.Key(mesh_.cells_[cell].vertices);
      std::fprintf(file, "%llu %llu %llu %llu %.9Lg %zu %zu %zu %zu %d %d %d %d\n", (unsigned long long)key[0],
                   (unsigned long long)key[1], (unsigned long long)key[2], (unsigned long long)key[3], CellDebt(cell),
                   count[0], count[1], count[2], count[3], int(reach_s), int(reach_f), int(all_s), int(all_f));
    }
    std::fclose(file);
  }
  // P0c and P0d.
  if (auto* file = Open("edges")) {
    WriteEdges(file);
    std::fclose(file);
  }
  if (auto* file = Open("cells")) {
    WriteCells(file);
    std::fclose(file);
  }
  // The summary row (stdout and a file, so an interleaved stdout line cannot lose it).
  std::ostringstream out;
  out << "NATIVE3D_B1P0 rank=" << rank_ << " bad=" << bad.size() << " features=" << features.size();
  for (unsigned c = 0; c < B1P0Classes; ++c) out << " class_" << B1P0ClassNames[c] << '=' << classes[c];
  out << " candidates=" << candidates_ << " cap_hit=" << int(cap_hit_);
  for (unsigned c = 0; c < 2; ++c) {
    out << " cand_" << B1P0ClassNames[c] << '=';
    for (unsigned r = 0; r < B1P0Rungs; ++r) out << (r ? "," : "") << cand_[c][r];
    out << " acc_" << B1P0ClassNames[c] << '=';
    for (unsigned r = 0; r < B1P0Rungs; ++r) out << (r ? "," : "") << acc_[c][r];
    for (unsigned k = 0; k < B1P0Reasons; ++k) out << " ref_" << B1P0ClassNames[c] << '_' << B1P0ReasonNames[k] << '=' << ref_[c][k];
  }
  out << " seconds=" << SU2_MPI::Wtime() - start;
  std::cout << out.str() << '\n' << std::flush;
  if (auto* file = Open("summary")) {
    std::fprintf(file, "%s\n", out.str().c_str());
    std::fclose(file);
  }
}

// ---- Reused PORT1 code: the interior move proposal and the ladder decision ------------------------------------------

PatchRefusal PatchRepair::ProposeInteriorMove(Attempt& patch, Id vertex, long double step) {
  // PORT1: the engine's interior move toward the centroid of all other star nodes. The moved vertex takes a temporary
  // id (Relabel gives it an id and samples its tensor on the patch donors); the skin is unchanged.
  std::map<Id, Point> nodes;
  for (const auto& cell : patch.input.cells)
    for (const auto& node : cell.v) nodes.emplace(node.id, node.p);
  if (!nodes.count(vertex) || nodes.size() < 2) return PatchRefusal::NoChange;
  long double x = 0, y = 0, z = 0;
  for (const auto& [id, q] : nodes) {
    if (id == vertex) continue;
    x += q.x, y += q.y, z += q.z;
  }
  const long double count = nodes.size() - 1;
  const auto p = nodes.at(vertex);
  const Node moved{PatchTemporaryIds, {double(p.x + step * (x / count - p.x)), double(p.y + step * (y / count - p.y)),
                                       double(p.z + step * (z / count - p.z))}};
  auto& proposal = patch.proposal;
  Id next_cell = patch.region.size();
  for (auto cell : patch.input.cells) {
    cell.id = next_cell++;
    for (auto& node : cell.v)
      if (node.id == vertex) node = moved;
    proposal.cells.push_back(cell);
  }
  proposal.surface = patch.input.surface;
  proposal.parameters = patch.input.parameters;
  proposal.coverage = patch.input.coverage;
  std::unique_ptr<SU2Native3D::PlanarReference> context;
  if (!CandidateCall([&] { context = geometry_.PatchParameters(patch.input); })) return PatchRefusal::SubError;
  if (!context) return PatchRefusal::NoGeometry;
  return FinishProposal(patch, *context);
}

PatchRefusal PatchRepair::B1P0Decision(Attempt& patch) {
  // PORT1 2.3 (LadderDecision) for a dry candidate; the refusal class goes to patch.dry_reason.
  const auto refuse = [&patch](B1P0Reason reason, PatchRefusal refusal) {
    patch.dry_reason = B1P0Index(reason);
    return refusal;
  };
  if (patch.off_after > patch.off_before) return refuse(B1P0Reason::Geometry, PatchRefusal::Geometry);
  const auto old = B1P0MeasureCells(mesh_, patch.region.size(), [&](size_t i) { return mesh_.cells_[patch.region[i]].vertices; });
  const auto fresh = B1P0MeasureCells(mesh_, patch.fresh.size(), [&](size_t i) { return patch.fresh[i]; });
  if (!old.finite || !fresh.finite) return refuse(B1P0Reason::Measure, PatchRefusal::NoGain);
  if (!(fresh.debt < old.debt * (1 - B1P0DebtStep))) return refuse(B1P0Reason::Shape, PatchRefusal::NoGain);
  if (fresh.bad > old.bad) return refuse(B1P0Reason::Count, PatchRefusal::WorseBad);
  if (B1P0ChangedExcess(fresh, old) > B1P0ChangedExcess(old, fresh)) return refuse(B1P0Reason::Size, PatchRefusal::NoGain);
  if (patch.fresh.size() > PatchMaximumCells) return refuse(B1P0Reason::Count, PatchRefusal::WorseBad);
  return PatchRefusal::None;
}
