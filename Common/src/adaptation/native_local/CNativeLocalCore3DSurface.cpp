/*!
 * \file CNativeLocalCore3DSurface.cpp
 * \brief Validity-first native surface edge splits and deterministic sweeps.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "../../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../../include/adaptation/CNativeLocalContact3D.hpp"
#include "../../../include/adaptation/CNativeGeometryCertificates3D.hpp"
#include "../../../include/adaptation/CNativeMarkerTolerance3D.hpp"
#include <algorithm>
#include <cmath>
#include <exception>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <ostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <typeinfo>

namespace SU2NativeLocal3D {
namespace {
constexpr unsigned SurfaceLengthLimit = 50, SurfaceDistanceLimit = 40, SurfaceCollapseLimit = 50;
using EdgeSet = std::set<SurfaceEdge>;
using EdgeUses = std::map<SurfaceEdge, EdgeUse>;

template <class T, size_t N>
std::array<T, N> Sorted(std::array<T, N> key) {
  std::sort(key.begin(), key.end());
  return key;
}

template <class V, class P>
bool Has(const V& vertices, P point) {
  return std::find(vertices.begin(), vertices.end(), point) != vertices.end();
}

double ReportClock(bool report) { return report ? SU2_MPI::Wtime() : 0.; }

constexpr std::pair<const char*, size_t SurfaceCounters::*> Counts[] = {
    {"faces_in", &SurfaceCounters::faces_in}, {"faces_out", &SurfaceCounters::faces_out},
    {"points_in", &SurfaceCounters::points_in}, {"points_out", &SurfaceCounters::points_out},
    {"splits_length", &SurfaceCounters::splits_length}, {"splits_distance", &SurfaceCounters::splits_distance},
    {"splits_feature", &SurfaceCounters::splits_feature}, {"sweeps_length", &SurfaceCounters::sweeps_length},
    {"sweeps_distance", &SurfaceCounters::sweeps_distance}, {"left_long", &SurfaceCounters::left_long},
    {"left_border", &SurfaceCounters::left_border}, {"left_distance", &SurfaceCounters::left_distance},
    {"left_all_feature", &SurfaceCounters::left_all_feature}, {"left_refused", &SurfaceCounters::left_refused},
    {"left_limit", &SurfaceCounters::left_limit}, {"left_short", &SurfaceCounters::left_short},
    {"left_neighbor_locked", &SurfaceCounters::left_neighbor_locked},
    {"waits_neighbor", &SurfaceCounters::waits_neighbor}, {"path_splits", &SurfaceCounters::path_splits},
    {"path_max", &SurfaceCounters::path_max},
    {"left_long_neighbor", &SurfaceCounters::left_long_neighbor}, {"waits_length", &SurfaceCounters::waits_length},
    {"star_max", &SurfaceCounters::star_max}, {"star_gt100", &SurfaceCounters::star_gt100},
    {"star_gt1000", &SurfaceCounters::star_gt1000},
    {"refused_walk", &SurfaceCounters::refused_walk}, {"refused_protected", &SurfaceCounters::refused_protected},
    {"refused_feature", &SurfaceCounters::refused_feature}, {"refused_trace", &SurfaceCounters::refused_trace},
    {"refused_duplicate", &SurfaceCounters::refused_duplicate}, {"refused_outward", &SurfaceCounters::refused_outward},
    {"refused_size", &SurfaceCounters::refused_size}, {"refused_valid", &SurfaceCounters::refused_valid},
    {"refused_topology", &SurfaceCounters::refused_topology}, {"refused_memory", &SurfaceCounters::refused_memory},
    {"refused_entity", &SurfaceCounters::refused_entity}, {"refused_near", &SurfaceCounters::refused_near},
    {"walk_tol8", &SurfaceCounters::walk_tol8}, {"walk_far", &SurfaceCounters::walk_far},
    {"walk_no_start", &SurfaceCounters::walk_no_start}, {"walk_exception", &SurfaceCounters::walk_exception},
    {"chord_unknown", &SurfaceCounters::chord_unknown},
    {"samples", &SurfaceCounters::samples}, {"samples_unconverged", &SurfaceCounters::samples_unconverged}};

using Counter = size_t SurfaceCounters::*;
Counter RefusalCount(SurfaceRefusal refusal) {
  switch (refusal) {
    case SurfaceRefusal::None: return nullptr;
    case SurfaceRefusal::Border: return &SurfaceCounters::left_border;
    case SurfaceRefusal::Walk: return &SurfaceCounters::refused_walk;
    case SurfaceRefusal::Protected: return &SurfaceCounters::refused_protected;
    case SurfaceRefusal::Feature: return &SurfaceCounters::refused_feature;
    case SurfaceRefusal::Trace: return &SurfaceCounters::refused_trace;
    case SurfaceRefusal::Duplicate: return &SurfaceCounters::refused_duplicate;
    case SurfaceRefusal::Outward: return &SurfaceCounters::refused_outward;
    case SurfaceRefusal::Size: return &SurfaceCounters::refused_size;
    case SurfaceRefusal::Validity: return &SurfaceCounters::refused_valid;
    case SurfaceRefusal::Memory: return &SurfaceCounters::refused_memory;
    case SurfaceRefusal::Entity: return &SurfaceCounters::refused_entity;
    case SurfaceRefusal::Near: return &SurfaceCounters::refused_near;
    case SurfaceRefusal::Ineligible:
    case SurfaceRefusal::Topology: return &SurfaceCounters::refused_topology;
  }
  return nullptr;
}

size_t OutcomeIndex(SurfaceRefusal refusal) { return static_cast<size_t>(refusal); }

struct SurfaceSweepWatch {
  SurfaceSweepWatch(const PassStats& stats, const char* kind, unsigned sweep)
      : row{kind, 0, sweep, 0, 0, 0, 0., {}}, start(ReportClock(stats.report && bool(stats.sink))) {
    if (stats.report && stats.sink) row.surface.emplace();
  }

  void Record(const PassStats& stats, const SurfaceEdge& edge, SurfaceRefusal refusal) {
    if (row.surface) ++(*row.surface)[OutcomeIndex(refusal)];
    if (stats.report && stats.surface_refusal_sink && refusal != SurfaceRefusal::None)
      stats.surface_refusal_sink(row.kind, edge, refusal);
  }

  void Defer() {
    if (row.surface) ++row.counters.deferred;
  }

  void Emit(const PassStats& stats, size_t candidates, size_t live_cells) {
    if (!row.surface) return;
    const auto count = [&](SurfaceRefusal reason) { return (*row.surface)[OutcomeIndex(reason)]; };
    row.candidates = candidates;
    row.live_cells = live_cells;
    row.counters.splits = count(SurfaceRefusal::None);
    row.counters.evaluated_split = candidates - row.counters.deferred - row.counters.blocked;
    row.counters.refused_valid = count(SurfaceRefusal::Validity);
    row.counters.refused_size = count(SurfaceRefusal::Size);
    row.counters.refused_topology = count(SurfaceRefusal::Topology);
    row.counters.refused_memory = count(SurfaceRefusal::Memory);
    row.seconds = ReportClock(true) - start;
    stats.sink(row);
  }

  SweepRow row;
  double start;
};

struct Candidate {
  EdgeUse use;
  SurfaceEdge ids;
  double order;
  bool operator<(const Candidate& other) const { return std::tie(order, ids) < std::tie(other.order, other.ids); }
};

SurfaceEdge Ids(const std::vector<PointRow>& points, Edge edge) {
  return Sorted(SurfaceEdge{points[edge[0]].node.id, points[edge[1]].node.id});
}

double Distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

double Distance(const std::vector<PointRow>& points, Edge edge) {
  return Distance(points[edge[0]].node.p, points[edge[1]].node.p);
}

std::array<Edge, 3> FaceEdges(Face face) {
  return {{{face[0], face[1]}, {face[1], face[2]}, {face[2], face[0]}}};
}

double Height(Point a, Point b, Point c, Point m) {
  const Point ab{b.x - a.x, b.y - a.y, b.z - a.z}, ac{c.x - a.x, c.y - a.y, c.z - a.z};
  const Point n{ab.y * ac.z - ab.z * ac.y, ab.z * ac.x - ab.x * ac.z, ab.x * ac.y - ab.y * ac.x};
  return -(n.x * (m.x - a.x) + n.y * (m.y - a.y) + n.z * (m.z - a.z)) / std::hypot(n.x, n.y, n.z);
}

Tensor Mean(const Tensor& a, const Tensor& b) {
  return {0.5 * (a.xx + b.xx), 0.5 * (a.xy + b.xy), 0.5 * (a.xz + b.xz),
          0.5 * (a.yy + b.yy), 0.5 * (a.yz + b.yz), 0.5 * (a.zz + b.zz)};
}

template <class V, class P>
V Replace(V vertices, P old, P next) {
  *std::find(vertices.begin(), vertices.end(), old) = next;
  return vertices;
}

struct SampleRow {
  SurfaceSamples measured;
  SurfaceRemaining reason = SurfaceRemaining::Limit;
};

struct DistanceMark {
  SurfaceRemaining reason = SurfaceRemaining::Limit;
  bool path_only = true;
};
}  // namespace

double Mesh::SmallestAltitude(Point a, Point b, Point c) {
  const Point ab{b.x - a.x, b.y - a.y, b.z - a.z}, ac{c.x - a.x, c.y - a.y, c.z - a.z};
  const Point cross{ab.y * ac.z - ab.z * ac.y, ab.z * ac.x - ab.x * ac.z, ab.x * ac.y - ab.y * ac.x};
  return std::hypot(cross.x, cross.y, cross.z) / std::max({Distance(a, b), Distance(a, c), Distance(b, c)});
}

void PrintSurfaceSweepFields(std::ostream& out, const SweepRow& row) {
  if (!row.surface) return;
  const std::pair<const char*, SurfaceRefusal> fields[] = {
      {"border_edges", SurfaceRefusal::Border}, {"refused_ineligible", SurfaceRefusal::Ineligible},
      {"refused_walk", SurfaceRefusal::Walk}, {"refused_protected", SurfaceRefusal::Protected},
      {"refused_feature", SurfaceRefusal::Feature}, {"refused_trace", SurfaceRefusal::Trace},
      {"refused_duplicate", SurfaceRefusal::Duplicate}, {"refused_outward", SurfaceRefusal::Outward},
      {"refused_entity", SurfaceRefusal::Entity}, {"refused_near", SurfaceRefusal::Near}};
  for (const auto& [name, reason] : fields) out << ' ' << name << '=' << (*row.surface)[OutcomeIndex(reason)];
}

void PrintSurfaceFields(std::ostream& out, const SurfaceCounters& s) {
  for (const auto& field : Counts) out << ' ' << field.first << '=' << s.*field.second;
  out << " outward_max=" << s.outward_max << " seconds_length=" << s.seconds_length
      << " seconds_distance=" << s.seconds_distance << " seconds_samples=" << s.seconds_samples
      << " seconds_place=" << s.seconds_place << " seconds_entity=" << s.seconds_entity;
  out << " v_rounds=" << s.v_rounds << " v_limit=" << s.v_limit << " v_collapses=" << s.v_collapses
      << " v_splits=" << s.v_splits << " v_changes=" << s.v_changes << " bad_before_v=" << s.bad_before_v
      << " seconds_v=" << s.seconds_v;
  out << " collapses_surface=" << s.collapses_surface << " c_sweeps=" << s.c_sweeps
      << " c_candidates=" << s.c_candidates << " c_deferred=" << s.c_deferred;
  constexpr std::array<const char*, static_cast<size_t>(SurfaceCollapseRefusal::Bound)> reasons = {
      "protected", "border", "ineligible", "border_keeper", "feature_chord", "link", "near", "outward",
      "reverse", "topology", "size", "shape", "validity", "distance", "entity", "bound"};
  for (size_t i = 0; i < reasons.size(); ++i) out << " c_refused_" << reasons[i] << '=' << s.c_refusals[i + 1];
  out << " c_reverse_max=" << s.c_reverse_max << " seconds_c=" << s.seconds_c
      << " seconds_c_samples=" << s.seconds_c_samples << " seconds_c_entity=" << s.seconds_c_entity
      << " seconds_c_bound=" << s.seconds_c_bound << " c_bound_queries=" << s.c_bound_queries
      << " faces_before_c=" << s.faces_before_c << " points_before_c=" << s.points_before_c;
  out << " d_error_edges=" << s.d_error_edges << " d_marks_error=" << s.d_marks_error
      << " d_marks_longest=" << s.d_marks_longest << " d_centroid_only=" << s.d_centroid_only
      << " d_nonfinite=" << s.d_nonfinite << " d_short_metric=" << s.d_short_metric
      << " d_refused_metric=" << s.d_refused_metric;
  out << " c_outward_tried=" << s.c_outward_tried << " collapses_outward=" << s.collapses_outward
      << " c_refused_contact_remote=" << s.c_refusals[static_cast<size_t>(SurfaceCollapseRefusal::ContactRemote)]
      << " c_refused_contact=" << s.c_refusals[static_cast<size_t>(SurfaceCollapseRefusal::Contact)]
      << " c_contact_directions=" << s.c_contact_directions
      << " c_contact_candidates=" << s.c_contact_candidates << " c_contact_calls=" << s.c_contact_calls
      << " c_contact_rebuilds=" << s.c_contact_rebuilds << " c_contact_fresh_max=" << s.c_contact_fresh_max
      << " c_refused_metric=" << s.c_refused_metric;
  const auto print_short = [&](const char* name, const std::optional<size_t>& count) {
    out << ' ' << name << '=';
    if (count) out << *count;
    else out << "unavailable";
  };
  print_short("short_after_l", s.short_after_l);
  print_short("short_after_d", s.short_after_d);
  print_short("short_after_c", s.short_after_c);
  out << " seconds_c_contact=" << s.seconds_c_contact
      << " seconds_c_contact_build=" << s.seconds_c_contact_build;
  if (!s.c_changes.empty()) out << " c_changes=" << std::quoted(s.c_changes);
  if (!s.first_feature_reason.empty()) out << " first_feature_reason=" << std::quoted(s.first_feature_reason);
  if (!s.first_trace_reason.empty()) out << " first_trace_reason=" << std::quoted(s.first_trace_reason);
}

size_t Mesh::SurfaceArrayBytes(size_t cells, bool error_table, bool contact_index) {
  using transfer_memory::Add;
  using transfer_memory::Mul;
  constexpr size_t links = 4 * sizeof(void*);
  // Each split visits four child faces and adds at least one live cell. Bound retained sample
  // and chord keys by four historical faces and twelve historical edges per live cell.
  constexpr size_t face = sizeof(std::pair<const SurfaceFaceKey, SampleRow>) + links +
                          3 * (sizeof(PhysicalFace) + sizeof(std::pair<SampleRow*, SurfaceEdge>));
  constexpr size_t edge = sizeof(EdgeUses::value_type) + links + 2 * (sizeof(SurfaceEdge) + links) +
                          sizeof(std::pair<const SurfaceEdge, std::optional<double>>) + links +
                          sizeof(std::pair<const SurfaceEdge, DistanceMark>) + links +
                          3 * (sizeof(Candidate) + sizeof(EdgeUse) + sizeof(Edge));
  const size_t error = error_table ? sizeof(SurfaceErrors::value_type) + links : 0;
  const auto surface = Mul(cells, Add(Mul(4, face), Mul(12, Add(edge, error))));
  return Add(surface, contact_index ? LocalContactIndex::EntryBytes(cells) : 0);
}

std::vector<Mesh::PhysicalFace> Mesh::SurfaceParents(Edge edge, const Ring& ring) const {
  std::vector<PhysicalFace> parents;
  for (auto cell : ring.cells)
    for (unsigned k = 0; k < 4; ++k)
      if (cells_[cell].neighbors[k] == Physical && cells_[cell].vertices[k] != edge[0] &&
          cells_[cell].vertices[k] != edge[1])
        parents.push_back({cell, k});
  return parents;
}

std::vector<Mesh::PhysicalFace> Mesh::PhysicalFaces() const {
  std::vector<PhysicalFace> faces;
  for (Slot cell = 0; cell < cells_.size(); ++cell) {
    const auto& row = cells_[cell];
    if (!row.live || row.binding < 0) continue;
    for (unsigned k = 0; k < 4; ++k)
      if (row.neighbors[k] == Physical) faces.push_back({cell, k});
  }
  return faces;
}

SurfaceFace Mesh::SurfaceFaceAt(PhysicalFace parent) const {
  const auto vertices = OrientedFace(cells_[parent.cell].vertices, parent.face);
  return {{{points_[vertices[0]].node.id, points_[vertices[1]].node.id, points_[vertices[2]].node.id}},
          Bindings(parent.cell)[parent.face].facet};
}

void Mesh::WriteSurfaceNear(Edge edge, Slot slot, const SurfaceGeometry& geometry,
                            const std::array<SurfaceFace, 2>& old_faces, bool feature, std::string& row) const noexcept {
  row.clear();
  try {
    const auto star = Star(slot);
    std::vector<Slot> vertices;
    vertices.reserve(4 * star.size());
    for (auto cell : star) {
      const auto& cell_vertices = cells_[cell].vertices;
      vertices.insert(vertices.end(), cell_vertices.begin(), cell_vertices.end());
    }
    std::sort(vertices.begin(), vertices.end());
    vertices.erase(std::unique(vertices.begin(), vertices.end()), vertices.end());

    Slot nearest = NoSlot;
    double distance = std::numeric_limits<double>::infinity();
    double min_metric = std::numeric_limits<double>::infinity();
    const auto& middle = points_[slot].node.p;
    for (auto vertex : vertices) {
      if (vertex == slot) continue;
      min_metric = std::min(min_metric, Length({slot, vertex}));
      if (vertex == edge[0] || vertex == edge[1]) continue;
      const double space = Distance(middle, points_[vertex].node.p);
      if (nearest == NoSlot || space < distance ||
          (space == distance && points_[vertex].node.id < points_[nearest].node.id)) {
        nearest = vertex;
        distance = space;
      }
    }
    const double limit = geometry.Limit();
    if (nearest == NoSlot || !(distance < limit || min_metric < 1e-2)) return;

    std::ostringstream out;
    out << std::setprecision(17);
    const auto point = [&](const char* name, Slot vertex) {
      const auto& node = points_[vertex].node;
      out << name << '=' << node.id << ' ' << name << "_xyz=" << node.p.x << ',' << node.p.y << ',' << node.p.z;
    };
    point("a", edge[0]);
    out << ' ';
    point("b", edge[1]);
    out << ' ';
    point("m", slot);
    out << " feature=" << feature << ' ';
    point("nearest", nearest);
    const auto nearest_id = points_[nearest].node.id;
    const bool nearest_in_parents = Has(old_faces[0].v, nearest_id) || Has(old_faces[1].v, nearest_id);
    out << " nearest_surface=" << points_[nearest].surface << " nearest_border=" << points_[nearest].border
        << " nearest_in_parents=" << nearest_in_parents << " distance=" << distance << " limit=" << limit
        << " ab_space=" << Distance(points_, edge) << " ab_metric=" << Length(edge) << " min_metric=" << min_metric;
    for (size_t i = 0; i < old_faces.size(); ++i) {
      const auto& face = old_faces[i];
      out << " face" << i << '=' << face.v[0] << ',' << face.v[1] << ',' << face.v[2]
          << " facet" << i << '=' << face.facet;
    }
    row = out.str();
  } catch (...) {
    row.clear();
  }
}

SurfaceRefusal Mesh::SplitSurface(Edge edge, Slot seed, SurfaceGeometry& geometry, IdSequence& point_ids,
                                  uint32_t stamp, size_t cell_limit, SurfaceCounters& stats, bool progress_test,
                                  bool report, std::string* near_row, double metric_floor) {
  const auto refuse = [&](SurfaceRefusal code) {
    if (report) ++(stats.*RefusalCount(code));
    return code;
  };
  edge = ById(edge);
  auto ring = EdgeRing(edge, seed);
  if (ring.border) return refuse(SurfaceRefusal::Border);
  const auto parents = SurfaceParents(edge, ring);
  if (parents.size() != 2) return refuse(SurfaceRefusal::Ineligible);
  if (!Fits(ring.cells.size(), 2 * ring.cells.size(), cell_limit)) return refuse(SurfaceRefusal::Memory);

  const auto& a = points_[edge[0]];
  const auto& b = points_[edge[1]];
  const std::array<Node, 2> ends{a.node, b.node};
  const std::array<SurfaceFace, 2> old_faces{SurfaceFaceAt(parents[0]), SurfaceFaceAt(parents[1])};
  const double place_start = ReportClock(report);
  auto placement = geometry.Place(ends, old_faces, point_ids.Peek());
  if (report) {
    stats.seconds_place += ReportClock(report) - place_start;
    switch (placement.walk) {
      case SurfaceWalk::None: break;
      case SurfaceWalk::Tolerance: ++stats.walk_tol8; break;
      case SurfaceWalk::Far: ++stats.walk_far; break;
      case SurfaceWalk::NoStart: ++stats.walk_no_start; break;
      case SurfaceWalk::Exception: ++stats.walk_exception; break;
    }
  }
  if (!placement.Accepted()) {
    if (report && placement.refusal == SurfaceRefusal::Feature && stats.first_feature_reason.empty())
      stats.first_feature_reason = placement.reason;
    if (report && placement.refusal == SurfaceRefusal::Trace && stats.first_trace_reason.empty())
      stats.first_trace_reason = placement.reason;
    return refuse(placement.refusal);
  }

  const auto& point = placement.point;
  double outward = 0;
  // Inside both parent half-spaces, positive children lie in the old cavity. An outward cap thinner
  // than tol cannot reach another resolved body part. The engine handles larger steps with contact checks.
  for (const auto& parent : parents) {
    const auto face = OrientedFace(cells_[parent.cell].vertices, parent.face);
    const double h = Height(points_[face[0]].node.p, points_[face[1]].node.p, points_[face[2]].node.p, point.node.p);
    if (!std::isfinite(h)) return refuse(SurfaceRefusal::Validity);
    if (h < -geometry.Tolerance()) return refuse(SurfaceRefusal::Outward);
    outward = std::max(outward, -h);
  }

  // Rule 2 keeps physical children resolved. A child thinner than the resolution is a line to geometry.
  // Longest-edge splitting prevents repeated flattening. An already flat parent stays for the engine
  // when its children cannot be resolved.
  const double resolution = geometry.Limit();
  for (const auto& parent : parents) {
    const auto face = OrientedFace(cells_[parent.cell].vertices, parent.face);
    const auto third = std::find_if(face.begin(), face.end(), [&](Slot vertex) {
      return vertex != edge[0] && vertex != edge[1];
    });
    const Point c = points_[*third].node.p;
    const double first = SmallestAltitude(a.node.p, point.node.p, c);
    const double second = SmallestAltitude(point.node.p, b.node.p, c);
    if (!std::isfinite(first) || !std::isfinite(second) || first < resolution || second < resolution)
      return refuse(SurfaceRefusal::Near);
  }

  PointRow middle{point.node, Mean(a.tensor, b.tensor)};
  middle.surface = true;
  if (metric_floor > 0) {
    // Rule 2 bounds physical altitude. Bound every proposed edge with the hand-over census metric.
    // A later collapse or volume edit can still make a short edge, so the final census stays the gate.
    const auto refuse_metric = [&](SurfaceRefusal code) {
      if (report) ++stats.d_refused_metric;
      return refuse(code);
    };
    std::set<Slot> vertices;
    for (const auto cell : ring.cells)
      vertices.insert(cells_[cell].vertices.begin(), cells_[cell].vertices.end());
    Slot blocker = NoSlot;
    double blocked_length = 0;
    for (const auto vertex : vertices) {
      double length;
      try {
        length = Length(middle, points_[vertex]);
      } catch (const std::runtime_error&) {
        return refuse_metric(SurfaceRefusal::Validity);
      }
      if (!std::isfinite(length)) return refuse_metric(SurfaceRefusal::Validity);
      if (length < metric_floor && blocker == NoSlot) {
        blocker = vertex;
        blocked_length = length;
      }
    }
    if (blocker != NoSlot) {
      if (report && near_row) {
        try {
          const auto& p = middle.node.p;
          std::ostringstream out;
          out << std::setprecision(17) << "outcome=refused reason=metric_floor"
              << " m=" << middle.node.id << " blocker=" << points_[blocker].node.id
              << " m_xyz=" << p.x << ',' << p.y << ',' << p.z << " length=" << blocked_length;
          *near_row = out.str();
        } catch (...) {
          near_row->clear();
        }
      }
      return refuse_metric(SurfaceRefusal::Near);
    }
  }
  if (progress_test && options_.split_progress) {
    const auto limit = Length(edge) * (1 - 1e-12);
    if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit))
      return refuse(SurfaceRefusal::Size);
    for (auto cell : ring.cells)
      for (auto p : cells_[cell].vertices)
        if (p != edge[0] && p != edge[1] && !TrialEdgeShorter(middle, points_[p], limit))
          return refuse(SurfaceRefusal::Size);
  }
  std::sort(ring.cells.begin(), ring.cells.end(),
            [this](Slot l, Slot r) { return Key(cells_[l].vertices) < Key(cells_[r].vertices); });
  const bool append = free_points_.empty();
  if (append && points_.size() == NoSlot) throw std::length_error("Too many native local core points.");
  const Slot slot = append ? static_cast<Slot>(points_.size()) : free_points_.back();
  std::vector<Vertices> fresh;
  fresh.reserve(2 * ring.cells.size());
  for (auto c : ring.cells)
    for (auto end : edge) fresh.push_back(Replace(cells_[c].vertices, end, slot));
  std::vector<ReplacedFace> replaced;
  for (const auto& parent : parents) replaced.push_back({parent.cell, parent.face, edge[0], edge[1], slot});

  PointRow previous;
  if (append) {
    points_.push_back(middle);
  } else {
    previous = points_[slot];
    points_[slot] = middle;
  }
  const auto restore = [&] {
    if (append) points_.pop_back();
    else points_[slot] = previous;
  };
  Plan plan;
  try {
    plan = Prepare(ring.cells, fresh, replaced);
    if (plan.refusal == Refusal::Validity || (plan.Accepted() && !ExactlyPositive(plan))) {
      restore();
      return refuse(SurfaceRefusal::Validity);
    }
    if (!plan.Accepted()) {
      restore();
      return refuse(SurfaceRefusal::Topology);
    }
    const auto entity_start = ReportClock(report);
    for (auto face : old_faces)
      for (const auto& end : ends) {
        auto child = face;
        child.v = Replace(child.v, end.id, point.node.id);
        if (!geometry.OnEntity(child, point)) {
          if (report) stats.seconds_entity += ReportClock(report) - entity_start;
          restore();
          return refuse(SurfaceRefusal::Entity);
        }
      }
    if (report) stats.seconds_entity += ReportClock(report) - entity_start;
  } catch (...) {
    restore();
    throw;
  }

  const bool feature = placement.parent.has_value();
  RememberWorkPoints(plan);
  if (!append) free_points_.pop_back();
  point_ids.Take();
  Commit(plan, stamp);
  geometry.Accept(std::move(placement));
  frozen_.push_back({slot, middle.node, middle.tensor});
  if (report && near_row) WriteSurfaceNear(edge, slot, geometry, old_faces, feature, *near_row);
  if (report) {
    stats.splits_feature += feature;
    stats.outward_max = std::max(stats.outward_max, outward);
  }
  return SurfaceRefusal::None;
}

Mesh::LengthChoice Mesh::ChooseLengthEdge(Edge edge, const Ring& ring, const SurfaceEdgeSet& refused,
                                         const SurfaceEdgeSet& border, const SurfaceEdgeSet& neighbor_locked,
                                         size_t ring_limit, bool* truncated) const {
  // Rule 1 cuts each physical face on its longest edge. Cutting beside a locked longest edge instead leaves
  // 2/3 of its length and drives new points to the 1/3 and 2/3 positions (D1 separations down to 1.2e-9).
  if (ring.border) return LengthChoice::Split;
  const auto ids = Ids(points_, edge);
  const double length = Length(edge);
  bool waiting = false, locked = false;
  for (const auto parent : SurfaceParents(edge, ring)) {
    auto longest = edge;
    auto longest_ids = ids;
    double longest_length = length;
    const auto face = OrientedFace(cells_[parent.cell].vertices, parent.face);
    for (const auto side : FaceEdges(face)) {
      const auto side_ids = Ids(points_, side);
      const double side_length = Length(side);
      if (side_length > longest_length || (side_length == longest_length && side_ids < longest_ids)) {
        longest = side;
        longest_ids = side_ids;
        longest_length = side_length;
      }
    }
    if (longest_ids == ids) continue;
    waiting = true;
    if (refused.count(longest_ids) || border.count(longest_ids) || neighbor_locked.count(longest_ids)) {
      locked = true;
      continue;
    }
    // A bounded caller (SURF1A) counts a neighbour ring that reaches its limit as locked and learns of it; with the
    // default limit no ring is truncated.
    const auto neighbor = EdgeRing(longest, parent.cell, ring_limit);
    if (neighbor.oversize && truncated) *truncated = true;
    if (neighbor.border || neighbor.oversize) locked = true;
  }
  if (locked) return LengthChoice::Locked;
  return waiting ? LengthChoice::Wait : LengthChoice::Split;
}

void Mesh::SurfaceLength(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  const auto begin = ReportClock(stats.report);
  const bool work_list = options_.work_list && options_.memory;
  std::vector<Edge> deferred;
  EdgeSet refused, border, neighbor_locked;
  for (unsigned sweep = 0; sweep < SurfaceLengthLimit; ++sweep) {
    SurfaceSweepWatch watch(stats, "surface_length", sweep + 1);
    ++sweep_;
    std::vector<EdgeUse> uses;
    if (work_list && sweep) {
      uses = NextEdges(deferred);
    } else {
      EdgeUses physical;
      for (const auto face : PhysicalFaces())
        for (const auto edge : FaceEdges(OrientedFace(cells_[face.cell].vertices, face.face)))
          physical.try_emplace(Ids(points_, edge), EdgeUse{ById(edge), face.cell});
      for (const auto& entry : physical) uses.push_back(entry.second);
    }

    std::vector<Candidate> candidates;
    for (const auto& use : uses) {
      const auto ids = Ids(points_, use.edge);
      if (refused.count(ids) || border.count(ids) || neighbor_locked.count(ids)) continue;
      const double length = Length(use.edge);
      if (length > LongEdge && EdgeRing(use.edge, use.cell).surface)
        candidates.push_back({use, ids, -length});
    }
    if (candidates.empty()) {
      watch.Emit(stats, 0, live_cells_);
      break;
    }
    stats.Increment(stats.surface.sweeps_length);
    deferred.clear();
    work_points_.clear();
    work_start_ = work_list ? change_ : 0;
    std::sort(candidates.begin(), candidates.end());
    size_t accepted = 0;
    for (const auto& candidate : candidates) {
      const auto& [edge, seed] = candidate.use;
      const auto& row = cells_[seed];
      if (!row.live || row.stamp == sweep_ || !Has(row.vertices, edge[0]) || !Has(row.vertices, edge[1])) {
        watch.Defer();
        if (work_list) deferred.push_back(edge);
        continue;
      }
      const auto ring = EdgeRing(edge, seed);
      if (std::any_of(ring.cells.begin(), ring.cells.end(), [this](Slot c) { return cells_[c].stamp == sweep_; })) {
        watch.Defer();
        if (work_list) deferred.push_back(edge);
        continue;
      }
      const auto choice = ChooseLengthEdge(edge, ring, refused, border, neighbor_locked);
      if (choice == LengthChoice::Locked) {
        neighbor_locked.insert(candidate.ids);
        if (watch.row.surface) ++watch.row.counters.blocked;
        continue;
      }
      if (choice == LengthChoice::Wait) {
        watch.Defer();
        if (work_list) deferred.push_back(edge);
        stats.Increment(stats.surface.waits_length);
        continue;
      }
      std::string near_row;
      const auto result = SplitSurface(edge, seed, geometry, point_ids, sweep_, cell_limit, stats.surface, false,
                                       stats.report, stats.report && stats.surface_near_sink ? &near_row : nullptr);
      watch.Record(stats, candidate.ids, result);
      if (result == SurfaceRefusal::None) {
        ++accepted;
        stats.Increment(stats.surface.splits_length);
        if (!near_row.empty()) {
          try {
            stats.surface_near_sink('L', near_row);
          } catch (...) {
          }
        }
      } else {
        (result == SurfaceRefusal::Border ? border : refused).insert(candidate.ids);
      }
    }
    work_start_ = 0;
    watch.Emit(stats, candidates.size(), live_cells_);
    if (!accepted) break;
  }
  if (stats.report) {
    stats.surface.left_long_neighbor = neighbor_locked.size();
    stats.surface.seconds_length = ReportClock(true) - begin;
  }
}

std::pair<Edge, double> Mesh::LongestSurfaceEdge(const std::array<Edge, 3>& edges) const {
  auto longest = edges.front();
  double length = Distance(points_, longest);
  for (size_t k = 1; k < edges.size(); ++k) {
    const auto edge = edges[k];
    const double measure = Distance(points_, edge);
    if (measure > length || (measure == length && Ids(points_, edge) < Ids(points_, longest))) {
      longest = edge;
      length = measure;
    }
  }
  return {ById(longest), length};
}

Edge Mesh::LongestSurfaceEdge(PhysicalFace face) const {
  return LongestSurfaceEdge(FaceEdges(OrientedFace(cells_[face.cell].vertices, face.face))).first;
}

std::pair<Edge, double> Mesh::ChosenSurfaceEdge(PhysicalFace face, const SurfaceErrors& errors) const {
  const auto edges = FaceEdges(OrientedFace(cells_[face.cell].vertices, face.face));
  if (errors.empty()) return LongestSurfaceEdge(edges);

  // Across a singly curved surface, the edge with the greatest midpoint error drives the cut.
  // A longer edge in the straight direction can leave that error unchanged. Centroid and chord tests still apply.
  auto chosen = edges.front();
  double length = 0;
  std::tuple<bool, double, double> best{};
  auto best_ids = Ids(points_, chosen);
  for (const auto edge : edges) {
    const auto ids = Ids(points_, edge);
    const auto error = errors.find(ids);
    const double measure = Distance(points_, edge);
    const auto key = std::make_tuple(error != errors.end(), error == errors.end() ? 0.0 : error->second, measure);
    if (key > best || (key == best && ids < best_ids)) {
      chosen = edge;
      length = measure;
      best = key;
      best_ids = ids;
    }
  }
  return {ById(chosen), length};
}

bool Mesh::DistanceMetricTooShort(Edge edge, PassStats& stats) const {
  // Halves can be near or below the hand-over limit. A placed point can leave the chord,
  // and its new edges need not be equal. SplitSurface tests their actual lengths.
  const bool short_metric = options_.distance_error_cut && Length(edge) < 2 * HandoverMetricEdge;
  if (short_metric) stats.Increment(stats.surface.d_short_metric);
  return short_metric;
}

Mesh::DistancePath Mesh::FollowDistancePath(Edge edge, PhysicalFace face, const SurfaceGeometry& geometry,
                                            const SurfaceEdgeSet& refused,
                                            const SurfaceEdgeSet& border, const SurfaceErrors& errors, double floor,
                                            size_t face_count, bool check_first, PassStats& stats) const {
  // A nonfeature error edge carries an above-limit midpoint sample on at least one face. Mark it
  // directly so independent cuts are not serialized (N1 build656 concentrated requests on few ends
  // and took 40 sweeps). The pooled sample guarantees neither a decrease nor a sweep count. The
  // length floor and rule 2 still apply. A feature edge still needs each parent to choose it.
  // When the walk continues, both faces use the same edge key and each advance strictly increases
  // that key, so the walk terminates before the guard.
  size_t steps = 0;
  for (;;) {
    const auto ring = EdgeRing(edge, face.cell);
    if (steps != 0 || check_first) {
      const auto ids = Ids(points_, edge);
      if (refused.count(ids) || border.count(ids) || ring.border) return {edge, steps, true};
      // The error key can lead to a shorter edge, so apply the floor at each lock check.
      if (options_.distance_error_cut && Distance(points_, edge) < floor) return {edge, steps, true};
      if (DistanceMetricTooShort(edge, stats)) return {edge, steps, true};
    }
    if (!errors.empty()) {
      const auto ids = Ids(points_, edge);
      if (errors.count(ids) && !geometry.Feature(ids)) return {edge, steps, false};
    }
    bool advanced = false;
    for (const auto next : SurfaceParents(edge, ring)) {
      if (next.cell == face.cell && next.face == face.face) continue;
      const auto chosen = ChosenSurfaceEdge(next, errors).first;
      if (chosen == edge) continue;
      face = next;
      edge = chosen;
      if (++steps >= face_count) throw std::logic_error("Native local surface longest-edge path did not terminate.");
      advanced = true;
      break;
    }
    if (!advanced) return {edge, steps, false};
  }
}

double Mesh::SurfaceChordLimit(Edge edge, Slot seed, const SurfaceGeometry& geometry, double strict) const {
  if (!SU2Native3D::active_marker_tolerance) return strict;
  const auto parents = SurfaceParents(edge, EdgeRing(edge, seed));
  if (parents.empty()) return strict;
  double limit = std::numeric_limits<double>::infinity();
  for (const auto parent : parents) limit = std::min(limit, geometry.Limit(SurfaceFaceAt(parent)));
  return limit;
}

Mesh::DistanceChoice Mesh::ChooseDistanceEdge(PhysicalFace face, const SurfaceGeometry& geometry, double limit,
                                             const SurfaceChords& chords, const SurfaceEdgeSet& refused,
                                             const SurfaceEdgeSet& border, const SurfaceErrors& errors,
                                             size_t face_count, PassStats& stats) const {
  const auto edges = FaceEdges(OrientedFace(cells_[face.cell].vertices, face.face));
  const auto feature = std::find_if(edges.begin(), edges.end(), [&](Edge edge) {
    const auto ids = Ids(points_, edge);
    const auto chord = geometry.Feature(ids) ? chords.at(ids) : std::nullopt;
    return chord && *chord > SurfaceChordLimit(ById(edge), face.cell, geometry, limit);
  });
  const bool feature_chord = feature != edges.end();
  const auto [edge, length] = feature_chord ? std::make_pair(ById(*feature), Distance(points_, *feature))
                                           : ChosenSurfaceEdge(face, errors);
  const auto ids = Ids(points_, edge);
  if (refused.count(ids)) return {edge, feature_chord, SurfaceRemaining::Refused};
  if (border.count(ids)) return {edge, feature_chord, SurfaceRemaining::Border};
  if (length < 2 * limit) return {edge, feature_chord, SurfaceRemaining::Short};
  if (DistanceMetricTooShort(edge, stats)) return {edge, feature_chord, SurfaceRemaining::Short};

  if (feature_chord) return {edge, true, std::nullopt};
  const auto path = FollowDistancePath(edge, face, geometry, refused, border, errors, 2 * limit, face_count, false, stats);
  if (path.locked) return {edge, false, SurfaceRemaining::NeighborLocked, path.steps};
  return {path.edge, false, std::nullopt, path.steps};
}

void Mesh::SurfaceDistance(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  const auto begin = ReportClock(stats.report);
  const double limit = geometry.Limit();
  // At smallest principal radius R, the face and chord bounds are l^2/(6 R) and l^2/(4 R).
  // Below 2 * limit, a face above the limit needs R < 2 * limit / 3, a detail too small to resolve by splitting.
  const double floor = 2 * limit;
  SurfaceEdgeSet refused, border;
  SurfaceChords chords;
  std::map<SurfaceFaceKey, SampleRow> samples;
  const auto sample = [&](const SurfaceFace& face, const SurfaceFaceKey& key) -> SampleRow& {
    auto [it, inserted] = samples.try_emplace(key);
    if (inserted) {
      const double start = ReportClock(stats.report);
      it->second.measured = geometry.Samples(face);
      if (stats.report) {
        stats.surface.seconds_samples += ReportClock(true) - start;
        stats.surface.samples += 4;
        stats.surface.samples_unconverged += it->second.measured.unconverged;
      }
    }
    return it->second;
  };
  const double tan_quarter =
      (options_.surface_geom_angle_deg > 0.0)
          ? (0.5 * std::tan(0.25 * std::min(options_.surface_geom_angle_deg, 89.0) * 3.14159265358979323846 / 180.0))
          : 0.0;
  const auto edge_limit_for = [&](const Face& f_slots, size_t k, double base_allowed) {
    if (tan_quarter <= 0.0) return base_allowed;
    const double len = Distance(points_, Edge{f_slots[k], f_slots[(k + 1) % 3]});
    return std::max(base_allowed, len * tan_quarter);
  };
  const auto above = [&](PhysicalFace parent, const SurfaceFace& face, const auto& distances) {
    const double base_allowed = geometry.Limit(face);
    if (tan_quarter <= 0.0) return *std::max_element(distances.begin(), distances.end()) > base_allowed;
    const auto f_slots = OrientedFace(cells_[parent.cell].vertices, parent.face);
    double min_len = std::numeric_limits<double>::infinity();
    for (size_t k = 0; k < 3; ++k) {
      const double len = Distance(points_, Edge{f_slots[k], f_slots[(k + 1) % 3]});
      min_len = std::min(min_len, len);
      if (distances[k + 1] > std::max(base_allowed, len * tan_quarter)) return true;
    }
    return distances[0] > std::max(base_allowed, min_len * tan_quarter);
  };

  for (unsigned sweep = 0; sweep < SurfaceDistanceLimit; ++sweep) {
    SurfaceSweepWatch watch(stats, "surface_distance", sweep + 1);
    ++sweep_;
    const auto faces = PhysicalFaces();
    EdgeUses edges;
    for (const auto face : faces)
      for (auto edge : FaceEdges(OrientedFace(cells_[face.cell].vertices, face.face))) {
        edge = ById(edge);
        edges.try_emplace(Ids(points_, edge), EdgeUse{edge, face.cell});
      }
    SurfaceErrors errors;
    if (options_.distance_error_cut) {
      // Walks start from each face's own facet, so their midpoint samples may differ. Pool the maximum
      // to give both faces the same edge key. A face still asks using its own samples.
      for (const auto parent : faces) {
        const auto face = SurfaceFaceAt(parent);
        const auto f_slots = OrientedFace(cells_[parent.cell].vertices, parent.face);
        const auto& measured = sample(face, face.v).measured.distances;
        const auto allowed = geometry.Limit(face);
        for (size_t k = 0; k < face.v.size(); ++k) {
          const double error = measured[k + 1];
          const double edge_allowed = edge_limit_for(f_slots, k, allowed);
          if (!std::isfinite(error)) {
            stats.Increment(stats.surface.d_nonfinite);
          } else if (error > edge_allowed) {
            const auto ids = Sorted(SurfaceEdge{face.v[k], face.v[(k + 1) % face.v.size()]});
            auto [it, inserted] = errors.try_emplace(ids, error);
            if (!inserted) it->second = std::max(it->second, error);
          }
        }
      }
      if (stats.report) stats.surface.d_error_edges += errors.size();
    }
    std::map<SurfaceEdge, DistanceMark> marks;
    SurfaceEdgeSet feature_waiting;
    const auto mark_direct = [&](const SurfaceEdge& ids) {
      auto& mark = marks.try_emplace(ids).first->second;
      if (stats.report) mark.path_only = false;
    };
    const auto report_path = [&](size_t steps) {
      if (stats.report) stats.surface.path_max = std::max(stats.surface.path_max, steps);
    };
    for (const auto& [ids, use] : edges) {
      if (!geometry.Feature(ids)) continue;
      auto [where, inserted] = chords.try_emplace(ids);
      if (inserted) {
        where->second = geometry.Chord({points_[use.edge[0]].node, points_[use.edge[1]].node});
        if (!where->second) stats.Increment(stats.surface.chord_unknown);
      }
      if (where->second && *where->second > SurfaceChordLimit(use.edge, use.cell, geometry, limit) &&
          !refused.count(ids) && !border.count(ids) &&
          Distance(points_, use.edge) >= floor) {
        if (DistanceMetricTooShort(use.edge, stats)) continue;
        std::vector<Edge> terminals;
        bool locked = false;
        for (const auto parent : SurfaceParents(use.edge, EdgeRing(use.edge, use.cell))) {
          const auto chosen = ChosenSurfaceEdge(parent, errors).first;
          if (chosen == use.edge) continue;
          const auto path =
              FollowDistancePath(chosen, parent, geometry, refused, border, errors, floor, faces.size(), true, stats);
          report_path(path.steps);
          if (path.locked) locked = true;
          else terminals.push_back(path.edge);
        }
        if (locked) continue;
        if (terminals.empty()) {
          mark_direct(ids);
        } else {
          for (auto terminal : terminals) marks.try_emplace(Ids(points_, terminal));
          feature_waiting.insert(ids);
        }
      }
    }
    std::vector<std::pair<SampleRow*, SurfaceEdge>> chosen;
    for (const auto parent : faces) {
      const auto face = SurfaceFaceAt(parent);
      auto& row = sample(face, face.v);
      if (!above(parent, face, row.measured.distances)) continue;
      if (stats.report && options_.distance_error_cut) {
        const auto face_edges = FaceEdges(OrientedFace(cells_[parent.cell].vertices, parent.face));
        if (std::none_of(face_edges.begin(), face_edges.end(),
                         [&](const auto& edge) { return errors.count(Ids(points_, edge)); }))
          ++stats.surface.d_centroid_only;
      }
      const auto choice = ChooseDistanceEdge(parent, geometry, limit, chords, refused, border, errors, faces.size(),
                                             stats);
      const auto ids = Ids(points_, choice.edge);
      report_path(choice.steps);
      if (choice.reason) {
        row.reason = *choice.reason;
      } else if (choice.feature_chord && !marks.count(ids)) {
        if (feature_waiting.count(ids)) {
          row.reason = SurfaceRemaining::Limit;
          stats.Increment(stats.surface.waits_neighbor);
        } else {
          row.reason = SurfaceRemaining::NeighborLocked;
        }
      } else if (choice.steps != 0) {
        marks.try_emplace(ids);
        row.reason = SurfaceRemaining::Limit;
        stats.Increment(stats.surface.waits_neighbor);
      } else {
        if (!choice.feature_chord) mark_direct(ids);
        chosen.emplace_back(&row, ids);
      }
    }
    if (marks.empty()) {
      watch.Emit(stats, 0, live_cells_);
      break;
    }
    stats.Increment(stats.surface.sweeps_distance);
    std::vector<Candidate> ordered;
    for (const auto& entry : marks) {
      const auto use = edges.at(entry.first);
      ordered.push_back({use, entry.first, -Distance(points_, use.edge)});
    }
    std::sort(ordered.begin(), ordered.end());
    for (const auto& candidate : ordered) {
      const auto& [edge, seed] = candidate.use;
      const auto& row = cells_[seed];
      if (!row.live || row.stamp == sweep_ || !Has(row.vertices, edge[0]) || !Has(row.vertices, edge[1])) {
        watch.Defer();
        continue;
      }
      const auto ring = EdgeRing(edge, seed);
      if (std::any_of(ring.cells.begin(), ring.cells.end(), [this](Slot c) { return cells_[c].stamp == sweep_; })) {
        watch.Defer();
        continue;
      }
      std::string near_row;
      const auto result = SplitSurface(edge, seed, geometry, point_ids, sweep_, cell_limit, stats.surface, false,
                                       stats.report, stats.report && stats.surface_near_sink ? &near_row : nullptr,
                                       options_.distance_error_cut ? HandoverMetricEdge : 0);
      watch.Record(stats, candidate.ids, result);
      if (result == SurfaceRefusal::None) {
        stats.Increment(stats.surface.splits_distance);
        if (stats.report && options_.distance_error_cut) {
          if (errors.count(candidate.ids)) ++stats.surface.d_marks_error;
          else ++stats.surface.d_marks_longest;
        }
        if (stats.report && marks.at(candidate.ids).path_only) ++stats.surface.path_splits;
      } else if (result == SurfaceRefusal::Border) {
        border.insert(candidate.ids);
        marks.at(candidate.ids).reason = SurfaceRemaining::Border;
      } else {
        refused.insert(candidate.ids);
        marks.at(candidate.ids).reason = SurfaceRemaining::Refused;
      }
      if (!near_row.empty()) {
        try {
          stats.surface_near_sink('D', near_row);
        } catch (...) {
        }
      }
    }
    for (const auto& entry : chosen) entry.first->reason = marks.at(entry.second).reason;
    watch.Emit(stats, ordered.size(), live_cells_);
  }

  if (stats.report) {
    for (const auto parent : PhysicalFaces()) {
      const auto face = SurfaceFaceAt(parent);
      const auto& row = sample(face, face.v);
      if (!above(parent, face, row.measured.distances)) continue;
      ++stats.surface.left_distance;
      switch (row.reason) {
        case SurfaceRemaining::Limit: ++stats.surface.left_limit; break;
        case SurfaceRemaining::Refused: ++stats.surface.left_refused; break;
        case SurfaceRemaining::Short: ++stats.surface.left_short; break;
        case SurfaceRemaining::NeighborLocked: ++stats.surface.left_neighbor_locked; break;
        case SurfaceRemaining::Border: break;
      }
      if (stats.surface_remaining_sink) stats.surface_remaining_sink(face.v, row.reason);
    }
    stats.surface.seconds_distance = ReportClock(true) - begin;
  }
}

void Mesh::MarkUnresolved() {
  for (auto& point : points_)
    if (!point.border) point.unresolved = false;
  for (const auto face : PhysicalFaces())
    for (const auto edge : FaceEdges(OrientedFace(cells_[face.cell].vertices, face.face)))
      if (Length(edge) > LongEdge)
        for (auto vertex : edge) points_[vertex].unresolved = true;
}

void Mesh::SurfaceCollapseWork(SurfaceGeometry& geometry, PassStats& stats, RemoteSurface* remote) {
  if (options_.outward_collapses && allow_border_ && !remote)
    throw std::invalid_argument("Native local surface contact: parallel step C requires a remote surface set.");
  // The distance step has released its tables. Reuse the surface reservation for
  // the edge list, candidate/refusal tables and the temporary collapse plans.
  const auto begin = ReportClock(stats.report);
  if (auto* event = SU2Native3D::geometry_certificates::active)
    event->core_live_extra = transfer_memory::Add(ArrayBytes(cells_.capacity()),
                                                 SurfaceArrayBytes(cells_.capacity(), false));
  std::optional<LocalContactIndex> index;
  std::optional<ContactContext> contact;
  if (options_.outward_collapses) {
    index.emplace(*this, ContactFreshLimit, stats.report ? &stats.surface : nullptr);
    contact.emplace(ContactContext{*index, remote});
  }
  const bool work_list = options_.work_list && options_.memory;
  const auto removable = [&](Slot point) {
    const auto& row = points_[point];
    return row.surface && !row.removed && !row.border && geometry.Dimension(row.node.id) == 2;
  };
  std::vector<Edge> deferred;
  std::map<SurfaceEdge, uint64_t> refused;
  for (unsigned sweep = 0; sweep < SurfaceCollapseLimit; ++sweep) {
    ++sweep_;
    std::vector<EdgeUse> uses;
    if (work_list && sweep) {
      uses = NextEdges(deferred);
    } else {
      EdgeUses physical;
      for (const auto face : PhysicalFaces())
        for (auto edge : FaceEdges(OrientedFace(cells_[face.cell].vertices, face.face)))
          physical.try_emplace(Ids(points_, edge), EdgeUse{ById(edge), face.cell});
      for (const auto& entry : physical) uses.push_back(entry.second);
    }
    std::vector<Candidate> candidates;
    for (const auto& use : uses) {
      const auto length = Length(use.edge);
      if (length >= options_.short_edge || !EdgeRing(use.edge, use.cell).surface) continue;
      if (removable(use.edge[0]) || removable(use.edge[1]))
        candidates.push_back({use, Ids(points_, use.edge), length});
      else if (SU2NativeGeometry::frozen_seam_refusals &&
               (geometry.FrozenSeamPoint(points_[use.edge[0]].node.id) ||
                geometry.FrozenSeamPoint(points_[use.edge[1]].node.id)))
        SU2NativeGeometry::CountFrozenSeamRefusal();
    }
    if (candidates.empty()) break;
    stats.Increment(stats.surface.c_sweeps);
    if (stats.report) stats.surface.c_candidates += candidates.size();
    deferred.clear();
    work_points_.clear();
    work_start_ = work_list ? change_ : 0;
    std::sort(candidates.begin(), candidates.end());
    size_t accepted = 0;
    for (const auto& candidate : candidates) {
      const auto& [edge, seed] = candidate.use;
      if (points_[edge[0]].removed || points_[edge[1]].removed) continue;
      const auto stamped = [&](Slot point) {
        if (!removable(point)) return false;
        const auto star = Star(point);
        return std::any_of(star.begin(), star.end(), [&](Slot cell) { return cells_[cell].stamp == sweep_; });
      };
      const auto& row = cells_[seed];
      if (!row.live || row.stamp == sweep_ || !Has(row.vertices, edge[0]) || !Has(row.vertices, edge[1]) ||
          stamped(edge[0]) || stamped(edge[1])) {
        stats.Increment(stats.surface.c_deferred);
        if (work_list) deferred.push_back(edge);
        continue;
      }
      // A far cell disappearing does not reactivate a blocked pair. This loses yield only.
      if (options_.memory) {
        const auto remembered = refused.find(candidate.ids);
        if (remembered != refused.end() && remembered->second >= points_[edge[0]].changed_at &&
            remembered->second >= points_[edge[1]].changed_at) continue;
      }
      if (CollapseSurface(edge, seed, geometry, sweep_, stats.surface, stats.report,
                          stats.surface_collapse_sink, contact ? &*contact : nullptr) == SurfaceCollapseRefusal::None) {
        ++accepted;
      } else if (options_.memory) {
        refused.insert_or_assign(candidate.ids, change_);
      }
      if (refused.size() > 6 * live_cells_) refused.clear();
    }
    work_start_ = 0;
    if (stats.report) {
      if (!stats.surface.c_changes.empty()) stats.surface.c_changes += ',';
      stats.surface.c_changes += std::to_string(accepted);
    }
    if (!accepted) break;
  }
  if (stats.report) stats.surface.seconds_c = ReportClock(true) - begin;
}

void Mesh::ApplyAnisotropicHausdorffMetric(const SurfaceGeometry& geometry) {
  const auto faces = PhysicalFaces();
  if (faces.empty()) return;
  const double eps = geometry.Limit();
  if (!(eps > 0.0)) return;

  using Vec3 = std::array<double, 3>;
  const auto dot3 = [](const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
  const auto cross3 = [](const Vec3& a, const Vec3& b) {
    return Vec3{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
  };
  const auto norm3 = [&](const Vec3& a) { return std::sqrt(dot3(a, a)); };

  // 1. Area-weighted outward unit normal and smooth incident surface neighbors per surface vertex.
  const size_t np = points_.size();
  std::vector<Vec3> normals(np, {0.0, 0.0, 0.0});
  std::vector<std::vector<Slot>> nbrs(np);
  std::vector<uint8_t> on_surf(np, 0);
  for (const auto pf : faces) {
    const auto f = OrientedFace(cells_[pf.cell].vertices, pf.face);
    const auto& p0 = points_[f[0]].node.p;
    const auto& p1 = points_[f[1]].node.p;
    const auto& p2 = points_[f[2]].node.p;
    const Vec3 u{p1.x - p0.x, p1.y - p0.y, p1.z - p0.z};
    const Vec3 v{p2.x - p0.x, p2.y - p0.y, p2.z - p0.z};
    const Vec3 fn = cross3(u, v);
    for (unsigned k = 0; k < 3; ++k) {
      on_surf[f[k]] = 1;
      for (unsigned d = 0; d < 3; ++d) normals[f[k]][d] += fn[d];
      const Edge e{f[k], f[(k + 1) % 3]};
      const auto ids = Ids(points_, e);
      if (!geometry.Feature(ids) && !geometry.FrozenSeamEdge(ids)) {
        nbrs[e[0]].push_back(e[1]);
        nbrs[e[1]].push_back(e[0]);
      }
    }
  }
  for (size_t v = 0; v < np; ++v) {
    if (!on_surf[v]) continue;
    const double n = norm3(normals[v]);
    if (n > 0.0) for (unsigned d = 0; d < 3; ++d) normals[v][d] /= n;
  }

  const double sin_half_ang =
      (options_.surface_geom_angle_deg > 0.0)
          ? std::sin(0.5 * std::min(options_.surface_geom_angle_deg, 89.0) * 3.14159265358979323846 / 180.0)
          : 0.0;
  const double h_floor = 10.0 * eps;
  const double l_cap = 1.0 / (h_floor * h_floor);
  const double k_cap = 1.0 / (5.0 * eps);
  constexpr double kGeomARMax = 15.0;
  constexpr double kMinEigRatio = 1.0 / (kGeomARMax * kGeomARMax);

  // 2. Discrete 2x2 normal-curvature tensor in each smooth vertex's tangent plane -> anisotropic M_geom,
  //    intersected in the tangent plane with the existing flow metric (preserving the normal eigenvalue).
  for (size_t v = 0; v < np; ++v) {
    if (!on_surf[v] || points_[v].border || points_[v].removed) continue;
    const Vec3& nv = normals[v];
    if (!(norm3(nv) > 0.5)) continue;
    // Build orthonormal tangent basis (t1, t2) orthogonal to nv.
    const Vec3 ref = (std::abs(nv[0]) < 0.8) ? Vec3{1.0, 0.0, 0.0} : Vec3{0.0, 1.0, 0.0};
    Vec3 t1 = cross3(nv, ref);
    const double nt1 = norm3(t1);
    if (!(nt1 > 0.0)) continue;
    for (unsigned d = 0; d < 3; ++d) t1[d] /= nt1;
    const Vec3 t2 = cross3(nv, t1);

    // Deduplicate smooth neighbors and solve 3x3 normal equations for symmetric 2x2 curvature tensor [h00, h01, h11].
    auto& nb = nbrs[v];
    std::sort(nb.begin(), nb.end());
    nb.erase(std::unique(nb.begin(), nb.end()), nb.end());
    double ata[3][3]{};
    double atb[3]{};
    double max_k = 0.0;
    size_t used = 0;
    const auto& pv = points_[v].node.p;
    for (const Slot u : nb) {
      if (dot3(nv, normals[u]) < 0.7) continue;  // skip across sharp creases (>45 deg)
      const auto& pu = points_[u].node.p;
      const Vec3 dx{pu.x - pv.x, pu.y - pv.y, pu.z - pv.z};
      const double len2 = dot3(dx, dx);
      if (!(len2 > 1e-24)) continue;
      const Vec3 dn{normals[u][0] - nv[0], normals[u][1] - nv[1], normals[u][2] - nv[2]};
      const double kappa = std::clamp(dot3(dn, dx) / len2, -k_cap, k_cap);
      double c = dot3(dx, t1), s = dot3(dx, t2);
      const double tlen = std::hypot(c, s);
      if (!(tlen > 1e-12)) continue;
      c /= tlen;
      s /= tlen;
      const double row[3] = {c * c, 2.0 * c * s, s * s};
      for (int i = 0; i < 3; ++i) {
        atb[i] += row[i] * kappa;
        for (int j = 0; j < 3; ++j) ata[i][j] += row[i] * row[j];
      }
      max_k = std::max(max_k, std::abs(kappa));
      ++used;
    }
    if (used < 3 || max_k < 1e-9) continue;

    // Small Tikhonov regularization for near-collinear stencils, then solve 3x3 linear system via Gaussian elimination.
    for (int i = 0; i < 3; ++i) ata[i][i] += 1e-12;
    double h[3]{0.0, 0.0, 0.0};
    bool solved = true;
    for (int col = 0; col < 3; ++col) {
      int piv = col;
      for (int r = col + 1; r < 3; ++r)
        if (std::abs(ata[r][col]) > std::abs(ata[piv][col])) piv = r;
      if (std::abs(ata[piv][col]) < 1e-18) { solved = false; break; }
      if (piv != col) {
        for (int j = col; j < 3; ++j) std::swap(ata[col][j], ata[piv][j]);
        std::swap(atb[col], atb[piv]);
      }
      for (int r = col + 1; r < 3; ++r) {
        const double f = ata[r][col] / ata[col][col];
        for (int j = col; j < 3; ++j) ata[r][j] -= f * ata[col][j];
        atb[r] -= f * atb[col];
      }
    }
    if (!solved) continue;
    for (int r = 2; r >= 0; --r) {
      double s = atb[r];
      for (int j = r + 1; j < 3; ++j) s -= ata[r][j] * h[j];
      h[r] = s / ata[r][r];
    }

    // 2x2 eigendecomposition of shape operator [[h0, h1], [h1, h2]] -> principal curvatures |k1| >= |k2|.
    const double tr = 0.5 * (h[0] + h[2]);
    const double df = 0.5 * (h[0] - h[2]);
    const double rad = std::hypot(df, h[1]);
    double k1 = std::abs(tr + rad), k2 = std::abs(tr - rad);
    double ang = (rad > 1e-30) ? (0.5 * std::atan2(h[1], df)) : 0.0;
    if (k2 > k1) {
      std::swap(k1, k2);
      ang += 0.5 * 3.14159265358979323846;
    }
    const auto eig_for_k = [&](double k) -> double {
      if (!(k > 1e-12)) return 0.0;
      double h_sz = std::sqrt(8.0 * eps / k);
      if (sin_half_ang > 0.0) h_sz = std::max(h_sz, 2.0 * sin_half_ang / k);
      h_sz = std::max(h_sz, h_floor);
      return std::min(l_cap, 1.0 / (h_sz * h_sz));
    };
    const double lg1 = eig_for_k(k1);
    if (!(lg1 > 0.0)) continue;
    const double lg2 = std::max(eig_for_k(k2), lg1 * kMinEigRatio);

    // Express M_geom in (t1, t2) basis.
    const double ca = std::cos(ang), sa = std::sin(ang);
    const double g00 = lg1 * ca * ca + lg2 * sa * sa;
    const double g01 = (lg1 - lg2) * ca * sa;
    const double g11 = lg1 * sa * sa + lg2 * ca * ca;

    // Project existing flow tensor onto (t1, t2, nv) basis, intersect 2x2 tangential block with M_geom, transform back.
    const auto& T = points_[v].tensor;
    const auto qform = [&](const Vec3& a, const Vec3& b) {
      return a[0] * (T.xx * b[0] + T.xy * b[1] + T.xz * b[2]) +
             a[1] * (T.xy * b[0] + T.yy * b[1] + T.yz * b[2]) +
             a[2] * (T.xz * b[0] + T.yz * b[1] + T.zz * b[2]);
    };
    const double f00 = qform(t1, t1), f01 = qform(t1, t2), f11 = qform(t2, t2);
    const double f02 = qform(t1, nv), f12 = qform(t2, nv), f22 = std::max(1e-12, qform(nv, nv));

    // Exact 2x2 simultaneous-diagonalization intersection of F_2d and G_2d.
    const double tf = 0.5 * (f00 + f11), dff = 0.5 * (f00 - f11), rf = std::hypot(dff, f01);
    const double lf1 = std::max(1e-18, tf + rf), lf2 = std::max(1e-18, tf - rf);
    const double af = (rf > 1e-30) ? (0.5 * std::atan2(f01, dff)) : 0.0;
    const double cf = std::cos(af), sf = std::sin(af);
    const double s1 = 1.0 / std::sqrt(lf1), s2 = 1.0 / std::sqrt(lf2);
    // W = F^{-1/2} G F^{-1/2} in F's eigenbasis.
    const double gr00 = cf * cf * g00 + 2.0 * cf * sf * g01 + sf * sf * g11;
    const double gr11 = sf * sf * g00 - 2.0 * cf * sf * g01 + cf * cf * g11;
    const double gr01 = -cf * sf * g00 + (cf * cf - sf * sf) * g01 + cf * sf * g11;
    const double w00 = gr00 * s1 * s1, w11 = gr11 * s2 * s2, w01 = gr01 * s1 * s2;
    const double tw = 0.5 * (w00 + w11), dw = 0.5 * (w00 - w11), rw = std::hypot(dw, w01);
    const double lw1 = std::max(1.0, tw + rw), lw2 = std::max(1.0, tw - rw);
    const double aw = (rw > 1e-30) ? (0.5 * std::atan2(w01, dw)) : 0.0;
    const double cw = std::cos(aw), sw = std::sin(aw);
    const double m00_w = lw1 * cw * cw + lw2 * sw * sw;
    const double m11_w = lw1 * sw * sw + lw2 * cw * cw;
    const double m01_w = (lw1 - lw2) * cw * sw;
    const double sl1 = std::sqrt(lf1), sl2 = std::sqrt(lf2);
    const double m00_r = m00_w * lf1, m11_r = m11_w * lf2, m01_r = m01_w * sl1 * sl2;
    const double i00 = cf * cf * m00_r - 2.0 * cf * sf * m01_r + sf * sf * m11_r;
    const double i11 = sf * sf * m00_r + 2.0 * cf * sf * m01_r + cf * cf * m11_r;
    const double i01 = cf * sf * m00_r + (cf * cf - sf * sf) * m01_r - cf * sf * m11_r;

    // Reconstruct SPD 3x3 tensor in world coordinates: R * [[i00, i01, f02], [i01, i11, f12], [f02, f12, f22]] * R^T.
    // Note: since i >= F_2d, the Schur complement f22 - [f02, f12] i^{-1} [f02, f12]^T >= that of F > 0, so SPD!
    const double Mloc[3][3] = {{i00, i01, f02}, {i01, i11, f12}, {f02, f12, f22}};
    const Vec3 B[3] = {t1, t2, nv};
    double Mw[3][3]{};
    for (int a = 0; a < 3; ++a)
      for (int b = 0; b < 3; ++b)
        for (int p = 0; p < 3; ++p)
          for (int q = 0; q < 3; ++q) Mw[a][b] += B[p][a] * Mloc[p][q] * B[q][b];
    points_[v].tensor = {Mw[0][0], Mw[0][1], Mw[0][2], Mw[1][1], Mw[1][2], Mw[2][2]};
    for (const Slot c : Star(static_cast<Slot>(v))) MarkChanged(cells_[c], sweep_);
  }
  // Keep Mesh::Check() frozen-point snapshot consistent for non-border surface vertices updated by M_geom.
  for (auto& saved : frozen_) {
    if (!points_[saved.slot].border && !points_[saved.slot].removed) saved.tensor = points_[saved.slot].tensor;
  }
}

void Mesh::SurfaceWork(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                       RemoteSurface* remote) {
  const SurfaceQueryScratch query_scratch(stats.report && options_.surface_collapses
                                              ? &stats.surface.query_scratch_max : nullptr);
  const auto report = [&](size_t& faces, size_t& points) {
    if (!stats.report) return;
    faces = PhysicalFaces().size();
    points = std::count_if(points_.begin(), points_.end(), [](const auto& p) { return p.surface && !p.removed; });
  };
  const bool count_short = stats.report && options_.outward_collapses;
  const auto short_edges = [&](const char* checkpoint) noexcept -> std::optional<size_t> {
    const auto diagnostic = [&](const char* reason) noexcept {
      try {
        std::ostringstream row;
        row << "NATIVE3D_LOCAL_SHORT_COUNT checkpoint=" << checkpoint
            << " error=" << std::quoted(reason) << '\n';
        std::cerr << row.str();
      } catch (...) {}
    };
    try {
      const auto edges = Edges();
      return std::count_if(edges.begin(), edges.end(), [&](const auto& use) {
        return Length(use.edge) < HandoverMetricEdge;
      });
    } catch (const std::exception& e) {
      diagnostic(e.what());
    } catch (...) {
      diagnostic("unknown exception");
    }
    return std::nullopt;
  };
  report(stats.surface.faces_in, stats.surface.points_in);
  if (options_.surface_hausd_aniso) ApplyAnisotropicHausdorffMetric(geometry);
  SurfaceLength(geometry, point_ids, cell_limit, stats);
  if (count_short) stats.surface.short_after_l = short_edges("after_l");
  SurfaceDistance(geometry, point_ids, cell_limit, stats);
  if (count_short) stats.surface.short_after_d = short_edges("after_d");
  report(stats.surface.faces_before_c, stats.surface.points_before_c);
  if (options_.surface_collapses) SurfaceCollapseWork(geometry, stats, remote);
  if (count_short)
    stats.surface.short_after_c = options_.surface_collapses ? short_edges("after_c") : stats.surface.short_after_d;
  MarkUnresolved();
  report(stats.surface.faces_out, stats.surface.points_out);
  if (stats.report) {
    EdgeSet long_edges;
    for (const auto face : PhysicalFaces())
      for (const auto edge : FaceEdges(OrientedFace(cells_[face.cell].vertices, face.face)))
        if (Length(edge) > LongEdge) long_edges.insert(Ids(points_, edge));
    stats.surface.left_long = long_edges.size();
    std::vector<size_t> incidence(points_.size());
    for (const auto& cell : cells_)
      if (cell.live)
        for (const auto point : cell.vertices) ++incidence[point];
    for (const auto count : incidence) {
      stats.surface.star_max = std::max(stats.surface.star_max, count);
      stats.surface.star_gt100 += count > 100;
      stats.surface.star_gt1000 += count > 1000;
    }
    if (stats.surface_sink) stats.surface_sink(stats.surface);
  }
}

// SURF1A: the surface flip sweep of the closure pass (uses the local helpers of this file).
#include "CNativeLocalCore3DSurfaceFlips.inc"
}  // namespace SU2NativeLocal3D
