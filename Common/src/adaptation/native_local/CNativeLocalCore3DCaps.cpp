/*!
 * \file CNativeLocalCore3DCaps.cpp
 * \brief Repair of flat boundary cells ("caps") by an interior chord split at an optimised point (design CAP1).
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 *
 * A cap is a cell with exactly two physical faces that are nearly coplanar and face the same side. Its four vertices
 * lie on the boundary, so smoothing cannot reach it, and its shape comes only from the metric. The two vertices
 * opposite the physical faces span an interior chord. Splitting that chord at a point inside the domain replaces the
 * cap by two cells with one physical face each and keeps every boundary face, binding and frozen value unchanged.
 */
#include "../../../include/adaptation/CNativeLocalCore3D.hpp"
#include "../../../include/adaptation/CNativeMesh3D.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <tuple>

namespace SU2NativeLocal3D {
namespace {
constexpr double Infinity = std::numeric_limits<double>::infinity();

Point Cross(Point u, Point v) { return {u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x}; }
Point Minus(Point a, Point b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double Dot(Point a, Point b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

Vertices Replace(Vertices vertices, Slot from, Slot to) {
  *std::find(vertices.begin(), vertices.end(), from) = to;
  return vertices;
}

/*! Upper Cholesky factor R of a tensor (t = R^T R), as the frame of the placement search. */
struct Frame {
  bool ok = false;
  double r00 = 0, r01 = 0, r02 = 0, r11 = 0, r12 = 0, r22 = 0;

  explicit Frame(const Tensor& t) {
    r00 = std::sqrt(t.xx);
    if (!(r00 > 0) || !std::isfinite(r00)) return;
    r01 = t.xy / r00;
    r02 = t.xz / r00;
    const double p11 = t.yy - r01 * r01;
    if (!(p11 > 0)) return;
    r11 = std::sqrt(p11);
    r12 = (t.yz - r01 * r02) / r11;
    const double p22 = t.zz - r02 * r02 - r12 * r12;
    if (!(p22 > 0)) return;
    r22 = std::sqrt(p22);
    ok = std::isfinite(r11) && std::isfinite(r12) && std::isfinite(r22);
  }
  /*! The direction of unit metric length d = R^{-1} e. */
  Point Direction(double e0, double e1, double e2) const {
    const double z = e2 / r22, y = (e1 - r12 * z) / r11, x = (e0 - r01 * y - r02 * z) / r00;
    return {x, y, z};
  }
};

/*! A cheap double test that rejects a sampled tensor that is not positive definite. */
bool PositiveTensor(const Tensor& t) {
  const double values[] = {t.xx, t.xy, t.xz, t.yy, t.yz, t.zz};
  if (!std::all_of(std::begin(values), std::end(values), [](double v) { return std::isfinite(v); })) return false;
  const double minor2 = t.xx * t.yy - t.xy * t.xy;
  const double det = t.xx * (t.yy * t.zz - t.yz * t.yz) - t.xy * (t.xy * t.zz - t.xz * t.yz) +
                     t.xz * (t.xy * t.yz - t.xz * t.yy);
  return t.xx > 0 && minor2 > 0 && det > 0;
}

/*! The 14 search directions of PlaceCone: 6 axes and 8 diagonals of unit metric length. */
std::vector<Point> SearchDirections(const Frame& frame) {
  std::vector<Point> directions;
  for (int axis = 0; axis < 3; ++axis)
    for (int sign : {-1, 1}) {
      double e[3] = {0, 0, 0};
      e[axis] = sign;
      directions.push_back(frame.Direction(e[0], e[1], e[2]));
    }
  const double r3 = 1 / std::sqrt(3.);
  for (int sx : {-1, 1})
    for (int sy : {-1, 1})
      for (int sz : {-1, 1}) directions.push_back(frame.Direction(sx * r3, sy * r3, sz * r3));
  return directions;
}

/*! A cap candidate, ordered by margin and then by the sorted global ids of its vertices. */
struct CapCandidate {
  double margin;
  std::array<Id, 4> ids;
  Slot cell;

  bool operator<(const CapCandidate& other) const { return std::tie(margin, ids) < std::tie(other.margin, other.ids); }
};

/*! An oriented face written by global ids and rotated to start at its least id (orientation kept). */
std::array<Id, 3> CanonicalFace(std::array<Id, 3> face) {
  const auto least = std::min_element(face.begin(), face.end()) - face.begin();
  std::rotate(face.begin(), face.begin() + least, face.end());
  return face;
}
}  // namespace

size_t Mesh::PhysicalFaceCount(Slot cell) const {
  const auto& row = cells_[cell];
  return std::count(row.neighbors.begin(), row.neighbors.end(), Physical);
}

bool Mesh::FlatCap(Slot cell, std::array<unsigned, 2>* physical) const {
  const auto& row = cells_[cell];
  if (!row.live) return false;
  std::array<unsigned, 2> slots{};
  unsigned count = 0;
  for (unsigned k = 0; k < 4; ++k)
    if (row.neighbors[k] == Physical) {
      if (count == 2) return false;
      slots[count++] = k;
    }
  if (count != 2) return false;
  // Both normals use the same vertex order of OrientedFace, so their sign agrees with the outward normals.
  std::array<Point, 2> normals;
  for (unsigned i = 0; i < 2; ++i) {
    const auto face = OrientedFace(row.vertices, slots[i]);
    const auto& p0 = points_[face[0]].node.p;
    normals[i] = Cross(Minus(points_[face[1]].node.p, p0), Minus(points_[face[2]].node.p, p0));
  }
  const double scale = std::sqrt(Dot(normals[0], normals[0]) * Dot(normals[1], normals[1]));
  if (!(Dot(normals[0], normals[1]) > CapCosine * scale)) return false;
  if (physical) *physical = slots;
  return true;
}

std::vector<Mesh::BoundaryRow> Mesh::BoundarySignature() const {
  std::vector<BoundaryRow> rows;
  for (Slot cell = 0; cell < cells_.size(); ++cell) {
    const auto& row = cells_[cell];
    if (!row.live) continue;
    const auto bindings = Bindings(cell);
    for (unsigned k = 0; k < 4; ++k) {
      if (row.neighbors[k] != Physical && row.neighbors[k] != Border) continue;
      const auto face = OrientedFace(row.vertices, k);
      const std::array<Id, 3> ids{points_[face[0]].node.id, points_[face[1]].node.id, points_[face[2]].node.id};
      rows.push_back({CanonicalFace(ids), row.neighbors[k], bindings[k]});
    }
  }
  const auto key = [](const BoundaryRow& r) { return std::make_tuple(r.face, r.kind, r.binding.present, r.binding.facet); };
  std::sort(rows.begin(), rows.end(), [&](const BoundaryRow& a, const BoundaryRow& b) { return key(a) < key(b); });
  return rows;
}

CapOutcome Mesh::SplitCap(Slot cell, IdSequence& point_ids, size_t cell_limit, PassStats& stats, bool dry) {
  std::array<unsigned, 2> faces{};
  FlatCap(cell, &faces);
  const auto cap = cells_[cell].vertices;
  const double cap_margin = Margin(cap);
  const auto chord = ById(Edge{cap[faces[0]], cap[faces[1]]});

  // 1. The chord ring: closed, bounded and editable.
  auto ring = EdgeRing(chord, cell, CapRingLimit);
  if (ring.oversize) return CapOutcome::Oversize;
  if (!ring.Closed()) return CapOutcome::Open;
  if (Blocked(ring.cells) ||
      (!dry && std::any_of(ring.cells.begin(), ring.cells.end(), [this](Slot c) { return cells_[c].stamp == sweep_; })))
    return CapOutcome::Blocked;
  const auto n = ring.cells.size();
  if (!Fits(n, 2 * n + 2 * CapRingLimit, cell_limit)) return CapOutcome::Memory;
  std::sort(ring.cells.begin(), ring.cells.end(),
            [this](Slot a, Slot b) { return Key(cells_[a].vertices) < Key(cells_[b].vertices); });
  const double old_worst = Worst(ring.cells);

  // 2. Donors and the ring vertices that the new point connects to.
  std::vector<DonorCell> donors;
  std::vector<Slot> spokes;
  for (auto c : ring.cells) {
    DonorCell donor;
    donor.cell.id = cells_[c].id;
    for (unsigned k = 0; k < 4; ++k) {
      const auto p = cells_[c].vertices[k];
      donor.cell.v[k] = points_[p].node;
      donor.sensor[k] = points_[p].tensor;
      spokes.push_back(p);
    }
    donors.push_back(donor);
  }
  std::sort(spokes.begin(), spokes.end());
  spokes.erase(std::unique(spokes.begin(), spokes.end()), spokes.end());

  // 3. Stage the trial point reversibly, exactly as Split does.
  if (free_points_.empty() && points_.size() == NoSlot) throw std::length_error("Too many native local core points.");
  const bool append = free_points_.empty();
  const auto slot = append ? static_cast<Slot>(points_.size()) : free_points_.back();
  const auto& a = points_[chord[0]].node.p;
  const auto& b = points_[chord[1]].node.p;
  const Point middle{0.5 * (a.x + b.x), 0.5 * (a.y + b.y), 0.5 * (a.z + b.z)};
  PointRow trial{{point_ids.Peek(), middle}, points_[chord[0]].tensor};
  PointRow previous;
  if (append) {
    points_.push_back(trial);
  } else {
    previous = points_[slot];
    points_[slot] = trial;
  }
  const auto restore = [&] {
    if (append)
      points_.pop_back();
    else
      points_[slot] = previous;
  };
  std::vector<Vertices> fresh;
  fresh.reserve(2 * n);
  for (auto c : ring.cells) {
    fresh.push_back(Replace(cells_[c].vertices, chord[0], slot));
    fresh.push_back(Replace(cells_[c].vertices, chord[1], slot));
  }

  // 4. The signed objective: the worst fresh margin, below -1 when a new edge is too long, -inf when undefined.
  const auto score = [&](Point x) {
    auto& point = points_[slot];
    point.node.p = x;
    if (!SampleMovedTensorFloat(donors, x, point.tensor) || !PositiveTensor(point.tensor)) return -Infinity;
    double worst = Infinity;
    try {
      for (const auto& vertices : fresh) worst = std::min(worst, Margin(vertices));
    } catch (const std::exception&) {
      return -Infinity;
    }
    if (!std::isfinite(worst)) return -Infinity;
    double longest = 0;
    for (auto s : spokes) {
      const double length = TrialLength(point, points_[s]);
      if (!std::isfinite(length) || !(length > 0)) return -Infinity;
      longest = std::max(longest, length);
    }
    if (longest > LongEdge) worst = std::min(worst, -1 - (longest - LongEdge));
    return worst;
  };

  // 5. Deterministic compass search from the midpoint in the metric frame of the midpoint tensor.
  Tensor start_tensor;
  if (!SampleMovedTensorFloat(donors, middle, start_tensor) || !Frame(start_tensor).ok) {
    const auto& tc = points_[chord[0]].tensor;
    const auto& td = points_[chord[1]].tensor;
    start_tensor = {0.5 * (tc.xx + td.xx), 0.5 * (tc.xy + td.xy), 0.5 * (tc.xz + td.xz),
                    0.5 * (tc.yy + td.yy), 0.5 * (tc.yz + td.yz), 0.5 * (tc.zz + td.zz)};
  }
  const Frame frame(start_tensor);
  const auto directions = frame.ok ? SearchDirections(frame) : std::vector<Point>{};
  if (!frame.ok || std::any_of(directions.begin(), directions.end(), [](Point d) {
        return !std::isfinite(d.x) || !std::isfinite(d.y) || !std::isfinite(d.z);
      })) {
    restore();
    return CapOutcome::Tensor;
  }
  Point x = middle;
  double best = score(x);
  size_t evaluations = 1;
  for (double h = .25; h >= 1e-3 && evaluations < CapEvaluations;) {
    Point best_x = x;
    double best_step = best;
    for (const auto& d : directions) {
      const Point y{x.x + h * d.x, x.y + h * d.y, x.z + h * d.z};
      const double s = score(y);
      ++evaluations;
      if (s > best_step) {
        best_step = s;
        best_x = y;
      }
      if (evaluations >= CapEvaluations) break;
    }
    if (best_step > best) {
      best = best_step;
      x = best_x;
    } else {
      h /= 2;
    }
  }

  // 6. Admission at the best point.
  const double final_score = score(x);
  auto outcome = CapOutcome::Split;
  try {
    SU2Native3D::ValidateTensor(points_[slot].tensor);
  } catch (const std::invalid_argument&) {
    outcome = CapOutcome::Tensor;
  }
  Plan plan;
  if (outcome == CapOutcome::Split && !(final_score > 0 && final_score > old_worst)) outcome = CapOutcome::Progress;
  if (outcome == CapOutcome::Split) {
    plan = Prepare(ring.cells, fresh);
    if (!plan.Accepted()) outcome = CapOutcome::Prepare;
  }
  if (outcome == CapOutcome::Split && !ExactlyPositive(plan)) {
    if (!dry) stats.CountExact();
    outcome = CapOutcome::Exact;
  }
  if (dry || outcome != CapOutcome::Split) {
    restore();
    return outcome;
  }
  RememberWorkPoints(plan);
  if (!append) free_points_.pop_back();
  const auto point_id = point_ids.Take();
  Commit(plan, sweep_);
  auto& counters = stats.caps;
  ++counters.splits;
  CapSplitRow row;
  row.chord = {points_[chord[0]].node.id, points_[chord[1]].node.id};
  for (unsigned k = 0; k < 4; ++k) row.cap[k] = points_[cap[k]].node.id;
  std::sort(row.cap.begin(), row.cap.end());
  if (!counters.first) {
    counters.first = true;
    counters.first_point = point_id;
    counters.first_cap = row.cap;
  }
  if (stats.report && stats.cap_sink) {
    row.margin = cap_margin;
    row.old_worst = old_worst;
    row.new_worst = final_score;
    row.ring = n;
    row.point = point_id;
    row.x = x;
    stats.cap_sink(row);
  }
  return CapOutcome::Split;
}

bool Mesh::CapSweep(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  ++sweep_;
  std::vector<CapCandidate> candidates;
  for (Slot cell = 0; cell < cells_.size(); ++cell) {
    if (!cells_[cell].live || !FlatCap(cell)) continue;
    const auto margin = Margin(cells_[cell].vertices);
    if (margin >= CapMargin || Blocked(cells_[cell].vertices)) continue;
    candidates.push_back({margin, Key(cells_[cell].vertices), cell});
  }
  std::sort(candidates.begin(), candidates.end());
  bool changed = false;
  for (const auto& candidate : candidates) {
    const auto& row = cells_[candidate.cell];
    // Commit recycles slots, so a stored slot must still hold the same cell.
    if (!row.live || row.stamp == sweep_ || Key(row.vertices) != candidate.ids || !FlatCap(candidate.cell)) continue;
    changed |= SplitCap(candidate.cell, point_ids, cell_limit, stats, false) == CapOutcome::Split;
  }
  return changed;
}

void Mesh::CapWork(IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  auto& counters = stats.caps;
  const auto count_caps = [this] {
    size_t caps = 0;
    for (Slot cell = 0; cell < cells_.size(); ++cell)
      if (cells_[cell].live && FlatCap(cell) && Margin(cells_[cell].vertices) < CapMargin) ++caps;
    return caps;
  };
  if (stats.report) counters.caps_in = count_caps();
  const auto before = BoundarySignature();
  const auto splits_before = counters.splits;
  for (unsigned sweep = 0; sweep < CapSweepLimit; ++sweep)
    if (!CapSweep(point_ids, cell_limit, stats)) break;
  if (counters.splits != splits_before) {
    const auto after = BoundarySignature();
    const auto same = [](const BoundaryRow& x, const BoundaryRow& y) {
      return x.face == y.face && x.kind == y.kind && x.binding.present == y.binding.present &&
             x.binding.facet == y.binding.facet;
    };
    if (before.size() != after.size() || !std::equal(before.begin(), before.end(), after.begin(), same))
      throw std::logic_error("Native local core cap repair changed the boundary.");
  }
  if (!stats.report) return;
  // Classify every remaining cap once on the final mesh by a dry trial that ignores the sweep stamps.
  for (Slot cell = 0; cell < cells_.size(); ++cell) {
    const auto& row = cells_[cell];
    if (!row.live) continue;
    const auto physical = PhysicalFaceCount(cell);
    if (physical > 2) {
      ++counters.skipped;
      continue;
    }
    if (physical != 2 || !(Margin(row.vertices) < CapMargin)) continue;
    if (!FlatCap(cell)) {
      ++counters.junction_low;
      continue;
    }
    ++counters.caps_out;
    const auto outcome = Blocked(row.vertices) ? CapOutcome::Blocked : SplitCap(cell, point_ids, cell_limit, stats, true);
    ++counters.left[static_cast<size_t>(outcome)];
  }
}

void PrintCapFields(std::ostream& out, const CapCounters& caps) {
  static const char* const names[CapOutcomeCount] = {"deferred", "open",     "oversize", "blocked", "memory",
                                                     "tensor",   "progress", "prepare",  "exact"};
  out << " caps_in=" << caps.caps_in << " caps_out=" << caps.caps_out << " cap_splits=" << caps.splits
      << " caps_skipped=" << caps.skipped << " junction_low=" << caps.junction_low;
  for (size_t k = 0; k < CapOutcomeCount; ++k) out << " cap_left_" << names[k] << '=' << caps.left[k];
}

void CheckCapWriteBack(const Owned& owned, const CapCounters& caps) {
  if (!caps.first) return;
  bool point = false, cap = false;
  for (const auto& entry : owned) {
    std::array<Id, 4> ids{};
    for (unsigned k = 0; k < 4; ++k) {
      ids[k] = entry.second.cell.v[k].id;
      point |= ids[k] == caps.first_point;
    }
    std::sort(ids.begin(), ids.end());
    cap |= ids == caps.first_cap;
  }
  if (!point || cap) throw std::logic_error("Native local core cap repair was not written back.");
}
}  // namespace SU2NativeLocal3D
