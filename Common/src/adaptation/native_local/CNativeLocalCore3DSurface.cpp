/*!
 * \file CNativeLocalCore3DSurface.cpp
 * \brief Validity-first native surface edge splits and deterministic sweeps.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "../../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../../include/adaptation/CNativeCADReference3D.hpp"
#include "../../../include/adaptation/CNativeLocalContact3D.hpp"
#include "../../../include/adaptation/CNativeGeometryCertificates3D.hpp"
#include "../../../include/adaptation/CNativeMarkerTolerance3D.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <fstream>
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

bool TriangleImproperlyIntersectsTet(const std::array<Node, 3>& triangle, const SU2Native3D::Tetrahedron& tet,
                                    const std::array<std::optional<Id>, 4>& originals) {
  using SU2Native3D::Orientation;
  std::array<bool, 3> shared{};
  for (size_t i = 0; i < triangle.size(); ++i) {
    const auto& v = triangle[i];
    for (size_t j = 0; j < tet.size(); ++j)
      if (originals[j] == v.id && tet[j].x == v.p.x && tet[j].y == v.p.y && tet[j].z == v.p.z) shared[i] = true;
  }
  for (size_t i = 0; i < triangle.size(); ++i) {
    const size_t j = (i + 1) % triangle.size();
    if (shared[i] && shared[j]) continue;
    const auto a = triangle[i].p, b = triangle[j].p;
    if (shared[i] || shared[j]) {
      if (SU2Native3D::IntersectsSegmentPositiveLength(tet, a, b)) return true;
    } else if (SU2Native3D::IntersectsSegment(tet, a, b)) {
      return true;
    }
  }

  // With the triangle rim clear, an improper intersection must contain a vertex of the
  // tetrahedron's plane section strictly inside the triangle. Include endpoints on the plane.
  const auto a = triangle[0].p, b = triangle[1].p, c = triangle[2].p;
  std::array<int, 4> side{};
  for (size_t i = 0; i < tet.size(); ++i) {
    const auto d = Orientation(a, b, c, tet[i]);
    side[i] = (d > 0) - (d < 0);
  }
  for (size_t i = 0; i < tet.size(); ++i) {
    for (size_t j = i + 1; j < tet.size(); ++j) {
      if (side[i] == side[j]) continue;
      const auto p = tet[i], q = tet[j];
      const auto ab = Orientation(p, q, a, b), bc = Orientation(p, q, b, c), ca = Orientation(p, q, c, a);
      if ((ab > 0 && bc > 0 && ca > 0) || (ab < 0 && bc < 0 && ca < 0)) return true;
    }
  }
  return false;
}

// P0.2: Lazy spatial hash index over the replicated PlanarReference facets (covers remote-rank walls).
struct RefFacetGridCache {
  std::weak_ptr<const SU2NativeGeometry::MappedFacetReference> owner;
  double xmin = 0, ymin = 0, zmin = 0, inv_h = 1.0;
  struct Entry {
    const SU2Native3D::Facet* facet = nullptr;
    std::array<double, 6> box{};
  };
  std::vector<Entry> entries;
  std::vector<uint32_t> large_entries;
  std::map<uint64_t, std::vector<uint32_t>> cells;

  static uint64_t CellKey(int ix, int iy, int iz) {
    return (uint64_t(uint32_t(ix + 1048576)) << 42) | (uint64_t(uint32_t(iy + 1048576)) << 21) |
           uint64_t(uint32_t(iz + 1048576));
  }

  void EnsureBuilt(const std::shared_ptr<const SU2NativeGeometry::MappedFacetReference>& authority) {
    if (owner.lock() == authority) return;
    owner.reset();
    const auto& facets = authority->Reference().Facets();
    entries.clear();
    large_entries.clear();
    cells.clear();
    if (facets.empty()) return;
    entries.reserve(facets.size());
    std::vector<double> spans;
    spans.reserve(facets.size());
    xmin = ymin = zmin = std::numeric_limits<double>::infinity();
    double xmax = -std::numeric_limits<double>::infinity();
    double ymax = -std::numeric_limits<double>::infinity();
    double zmax = -std::numeric_limits<double>::infinity();
    for (const auto& kv : facets) {
      const auto& f = kv.second;
      Entry e;
      e.facet = &f;
      const auto& v = f.v;
      e.box = {std::min({v[0].p.x, v[1].p.x, v[2].p.x}), std::min({v[0].p.y, v[1].p.y, v[2].p.y}),
               std::min({v[0].p.z, v[1].p.z, v[2].p.z}), std::max({v[0].p.x, v[1].p.x, v[2].p.x}),
               std::max({v[0].p.y, v[1].p.y, v[2].p.y}), std::max({v[0].p.z, v[1].p.z, v[2].p.z})};
      spans.push_back(std::hypot(e.box[3] - e.box[0], e.box[4] - e.box[1], e.box[5] - e.box[2]));
      xmin = std::min(xmin, e.box[0]);
      ymin = std::min(ymin, e.box[1]);
      zmin = std::min(zmin, e.box[2]);
      xmax = std::max(xmax, e.box[3]);
      ymax = std::max(ymax, e.box[4]);
      zmax = std::max(zmax, e.box[5]);
      entries.push_back(e);
    }
    const double diag = std::max(std::hypot(xmax - xmin, ymax - ymin, zmax - zmin), 1.0);
    std::nth_element(spans.begin(), spans.begin() + spans.size() / 2, spans.end());
    const double med_span = spans[spans.size() / 2];
    const double cell_h = std::max(std::min(diag / 48.0, std::max(4.0 * med_span, 1e-2)), 1e-3);
    inv_h = 1.0 / cell_h;
    for (size_t i = 0; i < entries.size(); ++i) {
      const auto& b = entries[i].box;
      const int x0 = int(std::floor((b[0] - xmin) * inv_h));
      const int x1 = int(std::floor((b[3] - xmin) * inv_h));
      const int y0 = int(std::floor((b[1] - ymin) * inv_h));
      const int y1 = int(std::floor((b[4] - ymin) * inv_h));
      const int z0 = int(std::floor((b[2] - zmin) * inv_h));
      const int z1 = int(std::floor((b[5] - zmin) * inv_h));
      const int64_t ncells = int64_t(x1 - x0 + 1) * int64_t(y1 - y0 + 1) * int64_t(z1 - z0 + 1);
      if (ncells > 512) {
        large_entries.push_back(uint32_t(i));
        continue;
      }
      for (int ix = x0; ix <= x1; ++ix)
        for (int iy = y0; iy <= y1; ++iy)
          for (int iz = z0; iz <= z1; ++iz) cells[CellKey(ix, iy, iz)].push_back(uint32_t(i));
    }
    owner = authority;
  }

  bool Hits(const SU2Native3D::Tetrahedron& tet, const std::array<std::optional<Id>, 4>& originals,
            const ContactBox& box, const std::array<Id, 2>& replaced) const {
    if (entries.empty()) return false;
    auto check_idx = [&](uint32_t idx) -> bool {
      const auto& e = entries[idx];
      if (e.facet->id == replaced[0] || e.facet->id == replaced[1]) return false;
      if (e.box[0] > box[3] || box[0] > e.box[3] || e.box[1] > box[4] || box[1] > e.box[4] ||
          e.box[2] > box[5] || box[2] > e.box[5])
        return false;
      return TriangleImproperlyIntersectsTet(e.facet->v, tet, originals);
    };
    for (uint32_t idx : large_entries) {
      if (check_idx(idx)) return true;
    }
    const int x0 = int(std::floor((box[0] - xmin) * inv_h));
    const int x1 = int(std::floor((box[3] - xmin) * inv_h));
    const int y0 = int(std::floor((box[1] - ymin) * inv_h));
    const int y1 = int(std::floor((box[4] - ymin) * inv_h));
    const int z0 = int(std::floor((box[2] - zmin) * inv_h));
    const int z1 = int(std::floor((box[5] - zmin) * inv_h));
    std::set<uint32_t> visited;
    for (int ix = x0; ix <= x1; ++ix)
      for (int iy = y0; iy <= y1; ++iy)
        for (int iz = z0; iz <= z1; ++iz) {
          const auto it = cells.find(CellKey(ix, iy, iz));
          if (it == cells.end()) continue;
          for (uint32_t idx : it->second) {
            if (!visited.insert(idx).second) continue;
            if (check_idx(idx)) return true;
          }
        }
    return false;
  }
};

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

struct Cad3aRefusalDiag {
  bool enabled = false;
  int pass_idx = 0;
  size_t outward_count = 0;
  double outward_max = 0.0;
  std::array<size_t, 5> outward_buckets{};  // <=0.005, <=0.05, <=0.2, <=1.0, >1.0
  std::map<int, size_t> outward_by_marker;
  size_t valid_nonfinite_h = 0;
  size_t valid_metric_exc = 0;
  size_t valid_nonfinite_metric = 0;
  size_t valid_prepare = 0;
  size_t valid_exact_pos = 0;
  size_t outward_logged = 0;
  size_t aft_logged = 0;
  std::ostringstream lines;

  void Reset(int pass) {
    pass_idx = pass;
    outward_count = 0;
    outward_max = 0.0;
    outward_buckets = {};
    outward_by_marker.clear();
    valid_nonfinite_h = 0;
    valid_metric_exc = 0;
    valid_nonfinite_metric = 0;
    valid_prepare = 0;
    valid_exact_pos = 0;
    outward_logged = 0;
    aft_logged = 0;
    lines.str("");
    lines.clear();
  }
};

Cad3aRefusalDiag& RefusalDiag() {
  static Cad3aRefusalDiag d;
  return d;
}

const char* RefusalName(SurfaceRefusal r) {
  switch (r) {
    case SurfaceRefusal::None: return "None";
    case SurfaceRefusal::Border: return "Border";
    case SurfaceRefusal::Ineligible: return "Ineligible";
    case SurfaceRefusal::Walk: return "Walk";
    case SurfaceRefusal::Protected: return "Protected";
    case SurfaceRefusal::Feature: return "Feature";
    case SurfaceRefusal::Trace: return "Trace";
    case SurfaceRefusal::Duplicate: return "Duplicate";
    case SurfaceRefusal::Outward: return "Outward";
    case SurfaceRefusal::Size: return "Size";
    case SurfaceRefusal::Validity: return "Validity";
    case SurfaceRefusal::Memory: return "Memory";
    case SurfaceRefusal::Entity: return "Entity";
    case SurfaceRefusal::Near: return "Near";
    case SurfaceRefusal::Topology: return "Topology";
  }
  return "Unknown";
}
}  // namespace

bool SweptTetHitsReference(const std::shared_ptr<const SU2NativeGeometry::MappedFacetReference>& authority,
                           const SU2Native3D::Tetrahedron& tet, const std::array<std::optional<Id>, 4>& originals,
                           const ContactBox& box, const std::array<Id, 2>& replaced) {
  static thread_local RefFacetGridCache grid;
  grid.EnsureBuilt(authority);
  return grid.Hits(tet, originals, box, replaced);
}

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
                                  bool report, std::string* near_row, double metric_floor,
                                  ContactContext* contact, double fraction) {
  const auto refuse = [&](SurfaceRefusal code) {
    if (report) ++(stats.*RefusalCount(code));
    return code;
  };
  edge = ById(edge);
  auto ring = EdgeRing(edge, seed);
  if (ring.border) {
    auto& rdiag = RefusalDiag();
    if (rdiag.enabled && rdiag.aft_logged < 120) {
      const auto& pa = points_[edge[0]].node.p;
      const auto& pb = points_[edge[1]].node.p;
      const double mx = 0.5 * (pa.x + pb.x);
      const double len = Distance(pa, pb);
      if (mx >= 2195.0 && mx <= 2434.0 && len > 12.0) {
        ++rdiag.aft_logged;
        rdiag.lines << std::setprecision(6) << "CAD3A_AFT_REFUSAL pass=" << rdiag.pass_idx
                    << " rank=" << SU2_MPI::GetRank() << " code=Border sub=border L=" << len
                    << " a=(" << pa.x << ',' << pa.y << ',' << pa.z << ')'
                    << " b=(" << pb.x << ',' << pb.y << ',' << pb.z << ")\n";
      }
    }
    return refuse(SurfaceRefusal::Border);
  }
  const auto parents = SurfaceParents(edge, ring);
  if (parents.size() != 2) return refuse(SurfaceRefusal::Ineligible);
  if (!Fits(ring.cells.size(), 2 * ring.cells.size(), cell_limit)) return refuse(SurfaceRefusal::Memory);

  const auto& a = points_[edge[0]];
  const auto& b = points_[edge[1]];
  const Point pa = a.node.p;
  const Point pb = b.node.p;
  const double edge_phys_len = Distance(pa, pb);
  auto& rdiag = RefusalDiag();
  const bool aft_edge = rdiag.enabled && [&]() {
    const double mx = 0.5 * (pa.x + pb.x);
    return mx >= 2195.0 && mx <= 2434.0 && edge_phys_len > 12.0;
  }();
  auto log_aft = [&, pa, pb, edge_phys_len](SurfaceRefusal code, const char* sub, double h0, double h1, double min_v6,
                                            Id blk_cell, double tol_g, double tol_l) {
    if (!aft_edge || rdiag.aft_logged >= 120) return;
    ++rdiag.aft_logged;
    rdiag.lines << std::setprecision(6) << "CAD3A_AFT_REFUSAL pass=" << rdiag.pass_idx
                << " rank=" << SU2_MPI::GetRank() << " code=" << RefusalName(code) << " sub=" << sub
                << " L=" << edge_phys_len
                << " a=(" << pa.x << ',' << pa.y << ',' << pa.z << ')'
                << " b=(" << pb.x << ',' << pb.y << ',' << pb.z << ')'
                << " h=(" << h0 << ',' << h1 << ") min_vol6=" << std::scientific << min_v6 << std::fixed
                << " blk_cell=" << blk_cell << " tol_g=" << tol_g << " tol_l=" << tol_l << '\n';
  };
  const std::array<Node, 2> ends{a.node, b.node};
  const std::array<SurfaceFace, 2> old_faces{SurfaceFaceAt(parents[0]), SurfaceFaceAt(parents[1])};
  const double tol_global = geometry.Tolerance();
  // P0.1: Decision inputs must never depend on diagnostic logging flags.
  const double tol_local = std::min(geometry.Tolerance(old_faces[0].facet), geometry.Tolerance(old_faces[1].facet));
  const double place_start = ReportClock(report);
  auto* state = dynamic_cast<StateSurfaceGeometry*>(&geometry);
  if (!state && fraction != 0.5) return refuse(SurfaceRefusal::Ineligible);
  auto placement = fraction == 0.5 ? geometry.Place(ends, old_faces, point_ids.Peek())
                                   : state->PlaceOnChord(ends, old_faces, point_ids.Peek(), fraction);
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
    log_aft(placement.refusal, "place", 0.0, 0.0, 0.0, UINT64_MAX, tol_global, tol_local);
    return refuse(placement.refusal);
  }

  const auto& point = placement.point;
  const auto* cad_sg = dynamic_cast<const StateSurfaceGeometry*>(&geometry);
  const bool is_cad = (cad_sg != nullptr && cad_sg->State().CADAttachment() != nullptr &&
                       cad_sg->State().CADAttachment()->model != nullptr);
  double outward = 0;
  double diag_h[2]{0.0, 0.0};
  // Inside both parent half-spaces, positive children lie in the old cavity. An outward cap thinner
  // Rule 1 keeps the surface embedded across MPI ranks: a step no larger than tol_global (the strictest
  // marker tolerance, e.g. trailing-edge thickness) cannot reach another resolved body part on a remote rank.
  // CAD-4D: on exact CAD geometry, coarse convex faces (e.g. fuselage tailcone) have legitimate outward
  // chordal sagitta up to O(L^2 / 8R) > tol_global; allow outward steps up to max(tol_local, 0.20*L)
  // while preserving exact 3D tet positivity and OnEntity checks below.
  const double outward_cap = is_cad ? std::max({tol_global, tol_local, 0.20 * edge_phys_len}) : tol_global;
  for (size_t pi = 0; pi < parents.size(); ++pi) {
    const auto& parent = parents[pi];
    const auto face = OrientedFace(cells_[parent.cell].vertices, parent.face);
    const double h = Height(points_[face[0]].node.p, points_[face[1]].node.p, points_[face[2]].node.p, point.node.p);
    diag_h[pi] = h;
    if (!std::isfinite(h)) {
      if (rdiag.enabled) {
        ++rdiag.valid_nonfinite_h;
        log_aft(SurfaceRefusal::Validity, "nonfinite_h", diag_h[0], diag_h[1], 0.0, cells_[parent.cell].id, tol_global,
                tol_local);
      }
      return refuse(SurfaceRefusal::Validity);
    }
    if (h < -outward_cap) {
      if (rdiag.enabled) {
        // Compute second parent height too for complete diagnostics.
        if (pi == 0 && parents.size() > 1) {
          const auto f1 = OrientedFace(cells_[parents[1].cell].vertices, parents[1].face);
          diag_h[1] = Height(points_[f1[0]].node.p, points_[f1[1]].node.p, points_[f1[2]].node.p, point.node.p);
        }
        const double out_d = std::max(-diag_h[0], -diag_h[1]);
        ++rdiag.outward_count;
        rdiag.outward_max = std::max(rdiag.outward_max, out_d);
        if (out_d <= 0.005) ++rdiag.outward_buckets[0];
        else if (out_d <= 0.05) ++rdiag.outward_buckets[1];
        else if (out_d <= 0.2) ++rdiag.outward_buckets[2];
        else if (out_d <= 1.0) ++rdiag.outward_buckets[3];
        else ++rdiag.outward_buckets[4];
        int mk = -1;
        if (const auto* sg = dynamic_cast<const StateSurfaceGeometry*>(&geometry))
          mk = sg->State().Geometry().Reference().Get(old_faces[pi].facet).marker;
        ++rdiag.outward_by_marker[mk];
        if (aft_edge || rdiag.outward_logged < 25) {
          ++rdiag.outward_logged;
          rdiag.lines << std::setprecision(6) << "CAD3A_OUTWARD_EDGE pass=" << rdiag.pass_idx
                      << " rank=" << SU2_MPI::GetRank() << " marker=" << mk << " L=" << edge_phys_len
                      << " a=(" << pa.x << ',' << pa.y << ',' << pa.z << ')'
                      << " b=(" << pb.x << ',' << pb.y << ',' << pb.z << ')'
                      << " h=(" << diag_h[0] << ',' << diag_h[1] << ") out_d=" << out_d
                      << " tol_g=" << tol_global << " tol_l=" << tol_local << '\n';
        }
        log_aft(SurfaceRefusal::Outward, "outward", diag_h[0], diag_h[1], 0.0, cells_[parent.cell].id, tol_global,
                tol_local);
      }
      return refuse(SurfaceRefusal::Outward);
    }
    outward = std::max(outward, -h);
  }

  // P0.2: Whenever a CAD outward step exceeds the safe global tolerance, prove swept-region separation
  // against both local boundary cells (same rank) and replicated reference facets (remote ranks) before commit.
  if (is_cad && outward > tol_global) {
    std::vector<SU2Native3D::Cell> swept_cells;
    swept_cells.reserve(parents.size());
    std::array<double, 6> swept_box{point.node.p.x, point.node.p.y, point.node.p.z,
                                    point.node.p.x, point.node.p.y, point.node.p.z};
    for (size_t pi = 0; pi < parents.size(); ++pi) {
      if (!(diag_h[pi] < -tol_global)) continue;
      const auto face = OrientedFace(cells_[parents[pi].cell].vertices, parents[pi].face);
      const Node n0 = points_[face[0]].node;
      Node n1 = points_[face[1]].node;
      Node n2 = points_[face[2]].node;
      const double orient_sc = SU2Native3D::Orientation(n0.p, n1.p, n2.p, point.node.p);
      if (orient_sc == 0.0 || !std::isfinite(orient_sc)) continue;
      if (orient_sc < 0.0) std::swap(n1, n2);
      SU2Native3D::Cell sc{};
      sc.v = {n0, n1, n2, point.node};
      swept_cells.push_back(sc);
      for (const auto& vertex : sc.v) {
        const Point& q = vertex.p;
        swept_box[0] = std::min(swept_box[0], q.x);
        swept_box[1] = std::min(swept_box[1], q.y);
        swept_box[2] = std::min(swept_box[2], q.z);
        swept_box[3] = std::max(swept_box[3], q.x);
        swept_box[4] = std::max(swept_box[4], q.y);
        swept_box[5] = std::max(swept_box[5], q.z);
      }
    }
    const double pad = std::max(tol_global, 1e-12);
    for (int k = 0; k < 3; ++k) {
      swept_box[k] -= pad;
      swept_box[k + 3] += pad;
    }
    // 1. Check against local rank boundary cells outside the edge ring via exact ConformingDisjoint.
    std::set<Slot> ring_set(ring.cells.begin(), ring.cells.end());
    for (Slot ci = 0; ci < cells_.size(); ++ci) {
      const auto& c = cells_[ci];
      if (!c.live || c.binding < 0 || ring_set.count(ci)) continue;
      std::array<double, 6> cb{std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(),
                               std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(),
                               -std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
      SU2Native3D::Cell lc{};
      for (unsigned k = 0; k < 4; ++k) {
        lc.v[k] = points_[c.vertices[k]].node;
        cb[0] = std::min(cb[0], lc.v[k].p.x);
        cb[1] = std::min(cb[1], lc.v[k].p.y);
        cb[2] = std::min(cb[2], lc.v[k].p.z);
        cb[3] = std::max(cb[3], lc.v[k].p.x);
        cb[4] = std::max(cb[4], lc.v[k].p.y);
        cb[5] = std::max(cb[5], lc.v[k].p.z);
      }
      if (cb[0] > swept_box[3] || swept_box[0] > cb[3] || cb[1] > swept_box[4] || swept_box[1] > cb[4] ||
          cb[2] > swept_box[5] || swept_box[2] > cb[5])
        continue;
      for (const auto& sc : swept_cells) {
        if (!SU2Native3D::ConformingDisjoint(sc, lc)) {
          log_aft(SurfaceRefusal::Outward, "outward_local_contact", diag_h[0], diag_h[1], 0.0, c.id, tol_global,
                  tol_local);
          return refuse(SurfaceRefusal::Outward);
        }
      }
    }
    // 2. Check against replicated PlanarReference facets (catches opposing walls owned by remote MPI ranks).
    const auto authority = cad_sg->State().Authority();
    for (const auto& cell : swept_cells) {
      SU2Native3D::Tetrahedron tet;
      std::array<std::optional<Id>, 4> originals{};
      for (size_t k = 0; k < tet.size(); ++k) {
        tet[k] = cell.v[k].p;
        if (k == 3) continue;  // The new split point has no original vertex.
        const auto* bp = cad_sg->Find(cell.v[k].id);
        if (bp && bp->binding.dimension == 0 && bp->binding.version == authority->Version())
          originals[k] = bp->binding.feature;
      }
      if (SweptTetHitsReference(authority, tet, originals, swept_box, {old_faces[0].facet, old_faces[1].facet})) {
        log_aft(SurfaceRefusal::Outward, "outward_remote_contact", diag_h[0], diag_h[1], 0.0, UINT64_MAX, tol_global,
                tol_local);
        return refuse(SurfaceRefusal::Outward);
      }
    }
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
    if (!std::isfinite(first) || !std::isfinite(second) || first < resolution || second < resolution) {
      log_aft(SurfaceRefusal::Near, "altitude", diag_h[0], diag_h[1], 0.0, cells_[parent.cell].id, tol_global,
              tol_local);
      return refuse(SurfaceRefusal::Near);
    }
  }

  auto metric = Mean(a.tensor, b.tensor);
  if (fraction != 0.5) {
    const auto mix = [fraction](double x, double y) { return (1. - fraction) * x + fraction * y; };
    const auto& l = a.tensor;
    const auto& r = b.tensor;
    metric = {mix(l.xx,r.xx), mix(l.xy,r.xy), mix(l.xz,r.xz), mix(l.yy,r.yy), mix(l.yz,r.yz), mix(l.zz,r.zz)};
  }
  PointRow middle{point.node, metric};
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
        if (rdiag.enabled) {
          ++rdiag.valid_metric_exc;
          log_aft(SurfaceRefusal::Validity, "metric_exc", diag_h[0], diag_h[1], 0.0, UINT64_MAX, tol_global, tol_local);
        }
        return refuse_metric(SurfaceRefusal::Validity);
      }
      if (!std::isfinite(length)) {
        if (rdiag.enabled) {
          ++rdiag.valid_nonfinite_metric;
          log_aft(SurfaceRefusal::Validity, "nonfinite_metric", diag_h[0], diag_h[1], 0.0, UINT64_MAX, tol_global,
                  tol_local);
        }
        return refuse_metric(SurfaceRefusal::Validity);
      }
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
      log_aft(SurfaceRefusal::Near, "metric_floor", diag_h[0], diag_h[1], blocked_length, UINT64_MAX, tol_global,
              tol_local);
      return refuse_metric(SurfaceRefusal::Near);
    }
  }
  if (progress_test && options_.split_progress) {
    const auto limit = Length(edge) * (1 - 1e-12);
    if (!TrialEdgeShorter(a, middle, limit) || !TrialEdgeShorter(middle, b, limit)) {
      log_aft(SurfaceRefusal::Size, "progress_ab", diag_h[0], diag_h[1], 0.0, UINT64_MAX, tol_global, tol_local);
      return refuse(SurfaceRefusal::Size);
    }
    for (auto cell : ring.cells)
      for (auto p : cells_[cell].vertices)
        if (p != edge[0] && p != edge[1] && !TrialEdgeShorter(middle, points_[p], limit)) {
          log_aft(SurfaceRefusal::Size, "progress_ring", diag_h[0], diag_h[1], 0.0, cells_[cell].id, tol_global,
                  tol_local);
          return refuse(SurfaceRefusal::Size);
        }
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
    bool prep_valid_fail = (plan.refusal == Refusal::Validity);
    bool exact_pos_fail = (!prep_valid_fail && plan.Accepted() && !ExactlyPositive(plan));
    // CAD-3C.3: Local star-shaped volumetric cavity reconstruction for strictly inward surface splits
    // (h > 0 on all parent faces) that invert thin adjacent volume tetrahedra in the initial edge ring.
    const bool strictly_inward = (diag_h[0] > 0.0) && (parents.size() < 2 || diag_h[1] > 0.0);
    if (is_cad && (prep_valid_fail || exact_pos_fail) && strictly_inward) {
      std::vector<Slot> cavity = ring.cells;
      std::set<Slot> cav_set(cavity.begin(), cavity.end());
      constexpr size_t kMaxCavityCells = 96;
      constexpr unsigned kMaxGrowIters = 24;
      bool cavity_ok = false;
      for (unsigned iter = 0; iter < kMaxGrowIters && cavity.size() < kMaxCavityCells; ++iter) {
        std::vector<Slot> to_add;
        bool blocked_boundary = false;
        for (Slot c : cavity) {
          const auto& crow = cells_[c];
          const auto bnd = Bindings(c);
          for (unsigned f = 0; f < 4; ++f) {
            const int32_t nb = crow.neighbors[f];
            if (nb >= 0 && cav_set.count(static_cast<Slot>(nb))) continue;
            // Skip the two parent physical faces being split.
            bool is_parent_face = false;
            for (const auto& par : parents)
              if (par.cell == c && par.face == f) {
                is_parent_face = true;
                break;
              }
            if (is_parent_face) continue;
            auto fv = OrientedFace(crow.vertices, f);
            const Point& p_opp = points_[crow.vertices[f]].node.p;
            if (SU2Native3D::Orientation(points_[fv[0]].node.p, points_[fv[1]].node.p, points_[fv[2]].node.p, p_opp) <
                0.0)
              std::swap(fv[1], fv[2]);
            const double vol = SU2Native3D::Orientation(points_[fv[0]].node.p, points_[fv[1]].node.p,
                                                        points_[fv[2]].node.p, points_[slot].node.p);
            if (!(vol > 0.0)) {
              if (nb < 0 || bnd[f].present) {
                blocked_boundary = true;
                break;
              }
              const Slot nbs = static_cast<Slot>(nb);
              if (!cells_[nbs].live) {
                blocked_boundary = true;
                break;
              }
              // Never absorb a cell that touches a physical boundary or a partition border face.
              bool nb_boundary = false;
              for (unsigned nf = 0; nf < 4; ++nf) {
                if (cells_[nbs].neighbors[nf] < 0) {
                  nb_boundary = true;
                  break;
                }
              }
              if (nb_boundary) {
                blocked_boundary = true;
                break;
              }
              to_add.push_back(nbs);
            }
          }
          if (blocked_boundary) break;
        }
        if (blocked_boundary) break;
        if (to_add.empty()) {
          cavity_ok = true;
          break;
        }
        std::sort(to_add.begin(), to_add.end());
        to_add.erase(std::unique(to_add.begin(), to_add.end()), to_add.end());
        if (cavity.size() + to_add.size() > kMaxCavityCells) break;
        for (Slot s : to_add) {
          cav_set.insert(s);
          cavity.push_back(s);
        }
      }
      if (cavity_ok && cavity.size() > ring.cells.size()) {
        std::sort(cavity.begin(), cavity.end(),
                  [this](Slot l, Slot r) { return Key(cells_[l].vertices) < Key(cells_[r].vertices); });
        std::vector<Vertices> cav_fresh;
        bool valid_shell = true;
        for (Slot c : cavity) {
          const auto& crow = cells_[c];
          for (unsigned f = 0; f < 4; ++f) {
            const int32_t nb = crow.neighbors[f];
            if (nb >= 0 && cav_set.count(static_cast<Slot>(nb))) continue;
            bool is_parent_face = false;
            for (const auto& par : parents)
              if (par.cell == c && par.face == f) {
                is_parent_face = true;
                break;
              }
            if (is_parent_face) continue;
            auto fv = OrientedFace(crow.vertices, f);
            const Point& p_opp = points_[crow.vertices[f]].node.p;
            if (SU2Native3D::Orientation(points_[fv[0]].node.p, points_[fv[1]].node.p, points_[fv[2]].node.p, p_opp) <
                0.0)
              std::swap(fv[1], fv[2]);
            if (fv[0] == slot || fv[1] == slot || fv[2] == slot) {
              valid_shell = false;
              break;
            }
            cav_fresh.push_back({fv[0], fv[1], fv[2], slot});
          }
          if (!valid_shell) break;
        }
        // P1.5: Enforce cell_limit on the expanded cavity plan before Prepare/Commit (atomic Memory refusal).
        if (valid_shell && !cav_fresh.empty()) {
          if (!Fits(cavity.size(), cav_fresh.size(), cell_limit)) {
            restore();
            return refuse(SurfaceRefusal::Memory);
          }
          Plan cav_plan = Prepare(cavity, cav_fresh, replaced);
          if (cav_plan.Accepted() && ExactlyPositive(cav_plan)) {
            plan = std::move(cav_plan);
            prep_valid_fail = false;
            exact_pos_fail = false;
          }
        }
      }
    }
    if (contact && is_cad && (prep_valid_fail || exact_pos_fail)) {
      auto alternate = CADSplitPlan(ring, replaced, geometry, cell_limit);
      if (alternate.Accepted()) {
        plan = std::move(alternate);
        prep_valid_fail = exact_pos_fail = false;
      }
    }
    if (prep_valid_fail || exact_pos_fail) {
      if (rdiag.enabled) {
        if (prep_valid_fail) ++rdiag.valid_prepare;
        else ++rdiag.valid_exact_pos;
        if (aft_edge) {
          double min_v6 = std::numeric_limits<double>::infinity();
          Id blk_cell = UINT64_MAX;
          for (size_t fi = 0; fi < fresh.size(); ++fi) {
            const auto& fv = fresh[fi];
            const double v6 = SU2Native3D::Orientation(points_[fv[0]].node.p, points_[fv[1]].node.p,
                                                       points_[fv[2]].node.p, points_[fv[3]].node.p);
            if (v6 < min_v6) {
              min_v6 = v6;
              blk_cell = cells_[ring.cells[fi / 2]].id;
            }
          }
          log_aft(SurfaceRefusal::Validity, prep_valid_fail ? "prepare_validity" : "exact_positivity", diag_h[0],
                  diag_h[1], min_v6, blk_cell, tol_global, tol_local);
        }
      }
      restore();
      return refuse(SurfaceRefusal::Validity);
    }
    if (!plan.Accepted()) {
      log_aft(SurfaceRefusal::Topology, "prepare_topo", diag_h[0], diag_h[1], 0.0, UINT64_MAX, tol_global, tol_local);
      restore();
      return refuse(SurfaceRefusal::Topology);
    }
    if (contact) {
      std::vector<Vertices> children;
      for (const auto& child : plan.fresh) children.push_back(child.vertices);
      if (FreshCellsTouch(children, plan.old, &contact->index, contact->remote, stats, report)) {
        restore();
        return refuse(SurfaceRefusal::Near);
      }
    }
    const auto entity_start = ReportClock(report);
    for (auto face : old_faces)
      for (const auto& end : ends) {
        auto child = face;
        child.v = Replace(child.v, end.id, point.node.id);
        if (!geometry.OnEntity(child, point)) {
          if (report) stats.seconds_entity += ReportClock(report) - entity_start;
          log_aft(SurfaceRefusal::Entity, "on_entity", diag_h[0], diag_h[1], 0.0, UINT64_MAX, tol_global, tol_local);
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
  const auto made = Commit(plan, stamp);
  if (contact) contact->index.Committed(made, stats, report);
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
    if (!geometry.Feature(ids)) return false;
    const auto chit = chords.find(ids);
    const auto chord = (chit != chords.end()) ? chit->second : std::nullopt;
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

#include "CNativeLocalCore3DCADWitness.inc"

// Refine coarse chords before metric splits can strand them between short children.
void Mesh::CADChordWork(StateSurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                        RemoteSurface* remote, std::vector<SurfaceEdge>& border) {
  const auto begin = ReportClock(stats.report);
  std::map<SurfaceEdge, Candidate> marks;
  for (const auto parent : PhysicalFaces()) {
    const auto face = SurfaceFaceAt(parent);
    if (geometry.CADFaceForFacet(face.facet) < 0) continue;
    const auto samples = geometry.Samples(face);
    const double limit = geometry.Tolerance(face.facet);
    const auto v = OrientedFace(cells_[parent.cell].vertices, parent.face);
    for (unsigned k = 0; k < 3; ++k) {
      const auto edge = ById({v[k], v[(k + 1) % 3]});
      const auto ids = Ids(points_, edge);
      const auto& a = points_[edge[0]].node;
      const auto& b = points_[edge[1]].node;
      double distance;
      if (geometry.Feature(ids)) {
        // A seam can have a valid B-Rep curve interval even when the surface foot lies outside the trim.
        distance = geometry.Chord({a, b}).value_or(0.);
      } else {
        if (!(samples.distances[k + 1] > limit)) continue;
        const Point mid{(a.p.x + b.p.x) * .5, (a.p.y + b.p.y) * .5, (a.p.z + b.p.z) * .5};
        distance = geometry.CADWallDistance(face.facet, mid, nullptr);
      }
      if (!(distance > limit && std::isfinite(distance)) ||
          Distance(a.p, b.p) < 2 * geometry.Limit() || DistanceMetricTooShort(edge, stats)) continue;
      const Candidate candidate{{edge, parent.cell}, ids, -distance / limit};
      const auto [it, added] = marks.emplace(ids, candidate);
      if (!added && candidate < it->second) it->second = candidate;
    }
  }
  std::vector<Candidate> queue;
  queue.reserve(marks.size());
  for (const auto& entry : marks) queue.push_back(entry.second);
  std::sort(queue.begin(), queue.end());
  if (!queue.empty()) {
    LocalContactIndex index(*this, ContactFreshLimit, stats.report ? &stats.surface : nullptr);
    ContactContext contact{index, remote};
    for (const auto& candidate : queue) {
      auto [edge, seed] = candidate.use;
      const auto incident = [&](Slot sc) {
        const auto& row = cells_[sc];
        return row.live && Has(row.vertices, edge[0]) && Has(row.vertices, edge[1]);
      };
      if (!incident(seed)) {
        const auto star = Star(edge[0]);
        const auto found = std::find_if(star.begin(), star.end(), incident);
        if (found == star.end()) continue;
        seed = *found;
      }
      const auto result = SplitSurface(edge, seed, geometry, point_ids, ++sweep_, cell_limit, stats.surface, false,
                                       stats.report, nullptr, HandoverMetricEdge, &contact);
      if (result == SurfaceRefusal::None) stats.Increment(stats.surface.splits_distance);
      if (result == SurfaceRefusal::Border && border.size() < CADChordRequests) border.push_back(candidate.ids);
    }
  }
  if (stats.report) {
    std::ostringstream line;
    line << "NATIVE3D_CAD_CHORDS rank=" << SU2_MPI::GetRank() << " border=" << border.size()
         << " requested=" << queue.size() << " seconds=" << ReportClock(true) - begin;
    std::cout << line.str() << std::endl;
  }
}

void Mesh::SurfaceDistance(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats,
                           const std::set<Slot>* restrict_verts) {
  const auto begin = ReportClock(stats.report);
  const double limit = geometry.Limit();
  // At smallest principal radius R, the face and chord bounds are l^2/(6 R) and l^2/(4 R).
  // Below 2 * limit, a face above the limit needs R < 2 * limit / 3, a detail too small to resolve by splitting.
  const double floor = 2 * limit;
  SurfaceEdgeSet refused, border;
  std::map<SurfaceEdge, SurfaceRefusal> refusal_by_edge;
  std::map<SurfaceFaceKey, SurfaceEdge> chosen_edge_by_face;
  SurfaceChords chords;
  std::map<SurfaceFaceKey, SampleRow> samples;
  std::set<Slot> active_verts;
  if (restrict_verts != nullptr) active_verts = *restrict_verts;
  size_t reeval_faces_visited = 0;
  size_t reeval_splits = 0;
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
    SurfaceSweepWatch watch(stats, restrict_verts ? "surface_distance_local" : "surface_distance", sweep + 1);
    ++sweep_;
    std::vector<PhysicalFace> faces;
    size_t total_face_count = 0;
    if (restrict_verts == nullptr) {
      faces = PhysicalFaces();
      total_face_count = faces.size();
    } else {
      const auto all_faces = PhysicalFaces();
      total_face_count = all_faces.size();
      for (const auto pf : all_faces) {
        const auto fslots = OrientedFace(cells_[pf.cell].vertices, pf.face);
        if (active_verts.count(fslots[0]) || active_verts.count(fslots[1]) || active_verts.count(fslots[2]))
          faces.push_back(pf);
      }
      reeval_faces_visited += faces.size();
    }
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
              FollowDistancePath(chosen, parent, geometry, refused, border, errors, floor, total_face_count, true, stats);
          report_path(path.steps);
          if (path.locked) locked = true;
          else terminals.push_back(path.edge);
        }
        if (locked) continue;
        if (terminals.empty()) {
          mark_direct(ids);
        } else {
          for (auto terminal : terminals) {
            const auto tid = Ids(points_, terminal);
            if (edges.count(tid)) marks.try_emplace(tid);
          }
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
      const auto choice = ChooseDistanceEdge(parent, geometry, limit, chords, refused, border, errors, total_face_count,
                                             stats);
      const auto ids = Ids(points_, choice.edge);
      if (restrict_verts == nullptr && geometry.HasCAD()) chosen_edge_by_face[face.v] = ids;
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
        if (edges.count(ids)) marks.try_emplace(ids);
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
      const auto eit = edges.find(entry.first);
      if (eit == edges.end()) continue;
      const auto use = eit->second;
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
      const size_t prev_points = points_.size();
      const auto result = SplitSurface(edge, seed, geometry, point_ids, sweep_, cell_limit, stats.surface, false,
                                       stats.report, stats.report && stats.surface_near_sink ? &near_row : nullptr,
                                       options_.distance_error_cut ? HandoverMetricEdge : 0);
      watch.Record(stats, candidate.ids, result);
      if (result == SurfaceRefusal::None) {
        stats.Increment(stats.surface.splits_distance);
        if (restrict_verts != nullptr) {
          ++reeval_splits;
          for (Slot ns = prev_points; ns < points_.size(); ++ns) active_verts.insert(ns);
        }
        if (stats.report && options_.distance_error_cut) {
          if (errors.count(candidate.ids)) ++stats.surface.d_marks_error;
          else ++stats.surface.d_marks_longest;
        }
        if (stats.report && marks.at(candidate.ids).path_only) ++stats.surface.path_splits;
      } else if (result == SurfaceRefusal::Border) {
        border.insert(candidate.ids);
        if (restrict_verts == nullptr && geometry.HasCAD()) refusal_by_edge[candidate.ids] = result;
        marks.at(candidate.ids).reason = SurfaceRemaining::Border;
      } else {
        refused.insert(candidate.ids);
        if (restrict_verts == nullptr && geometry.HasCAD()) refusal_by_edge[candidate.ids] = result;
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

  if (restrict_verts != nullptr) {
    if (stats.report) {
      const double dt = ReportClock(true) - begin;
      stats.surface.seconds_distance += dt;
      std::cout << "NATIVE3D_CAD_REEVAL rank=" << SU2_MPI::GetRank()
                << " verts=" << restrict_verts->size()
                << " faces_visited=" << reeval_faces_visited
                << " splits=" << reeval_splits
                << " seconds=" << dt << std::endl;
    }
    return;
  }

  // CAD-6B: Record unresolved CAD geometric defects from already-cached samples for selective CADPatchWork.
  if (geometry.HasCAD()) {
    cad_candidates_populated_ = true;
    cad_defect_candidates_.clear();
    for (const auto parent : PhysicalFaces()) {
      const auto face = SurfaceFaceAt(parent);
      const int fid = geometry.CADFaceForFacet(face.facet);
      if (fid < 0) continue;
      const auto& row = sample(face, face.v);
      if (!above(parent, face, row.measured.distances)) continue;
      if (row.reason == SurfaceRemaining::Border || row.reason == SurfaceRemaining::Short) continue;
      SurfaceRefusal ref = SurfaceRefusal::None;
      const auto ce_it = chosen_edge_by_face.find(face.v);
      if (ce_it != chosen_edge_by_face.end()) {
        const auto rf_it = refusal_by_edge.find(ce_it->second);
        if (rf_it != refusal_by_edge.end()) ref = rf_it->second;
      }
      // CAD-6B 4.1: Near, Outward, Border, Protected, Feature, Trace, Memory, Entity, Ineligible do not authorize patch recovery.
      if (ref == SurfaceRefusal::Near || ref == SurfaceRefusal::Outward || ref == SurfaceRefusal::Border ||
          ref == SurfaceRefusal::Protected || ref == SurfaceRefusal::Feature || ref == SurfaceRefusal::Trace ||
          ref == SurfaceRefusal::Memory || ref == SurfaceRefusal::Entity || ref == SurfaceRefusal::Ineligible) {
        continue;
      }
      const double tol = geometry.Limit(face);
      if (!(tol > 0.0)) continue;
      const double err = *std::max_element(row.measured.distances.begin(), row.measured.distances.end());
      const auto fslots = OrientedFace(cells_[parent.cell].vertices, parent.face);
      const Point& p0 = points_[fslots[0]].node.p;
      const Point& p1 = points_[fslots[1]].node.p;
      const Point& p2 = points_[fslots[2]].node.p;
      const Point e1{p1.x - p0.x, p1.y - p0.y, p1.z - p0.z};
      const Point e2{p2.x - p0.x, p2.y - p0.y, p2.z - p0.z};
      const double area = 0.5 * std::hypot(e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z,
                                           e1.x * e2.y - e1.y * e2.x);
      cad_defect_candidates_.push_back({parent.cell, parent.face, fid, err, tol, area, ref});
    }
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
    stats.surface.seconds_distance += ReportClock(true) - begin;
  }

  // Opt-in print-only diagnostic for aft-fuselage (x in [2195, 2434], Fuselage tol <= 0.1):
  // classifies every triangle exceeding ADAP_HAUSD into: suppressed by ADAP_GEOM_ANGLE, metric_short,
  // border, refused, neighbor_locked, or sweep_limit.
  const char* aft_env = std::getenv("SU2_NATIVE_AFT_DIAG");
  if (aft_env && aft_env[0] != '\0' && aft_env[0] != '0') {
    size_t n_over = 0, n_geom_angle = 0, n_short = 0, n_border = 0, n_refused = 0, n_locked = 0, n_limit = 0;
    double max_err = 0.0;
    struct AftRec {
      double err, base_tol, angle_tol;
      Point c;
      std::array<Id, 3> vids;
      std::array<double, 3> le, lm;
      int n_border_v;
      const char* cause;
    };
    std::vector<AftRec> worst;
    for (const auto parent : PhysicalFaces()) {
      const auto face = SurfaceFaceAt(parent);
      const auto f_slots = OrientedFace(cells_[parent.cell].vertices, parent.face);
      const Point& p0 = points_[f_slots[0]].node.p;
      const Point& p1 = points_[f_slots[1]].node.p;
      const Point& p2 = points_[f_slots[2]].node.p;
      const Point ctr{(p0.x + p1.x + p2.x) / 3.0, (p0.y + p1.y + p2.y) / 3.0, (p0.z + p1.z + p2.z) / 3.0};
      if (ctr.x < 2195.0 || ctr.x > 2434.0) continue;
      const double base_tol = geometry.Limit(face);
      if (base_tol > 0.1) continue;
      const auto& row = sample(face, face.v);
      const double err = *std::max_element(row.measured.distances.begin(), row.measured.distances.end());
      if (!(err > base_tol)) continue;
      ++n_over;
      max_err = std::max(max_err, err);
      std::array<double, 3> le{}, lm{};
      double max_le = 0.0;
      int nbv = 0;
      for (size_t k = 0; k < 3; ++k) {
        const Edge ek{f_slots[k], f_slots[(k + 1) % 3]};
        le[k] = Distance(points_, ek);
        max_le = std::max(max_le, le[k]);
        try { lm[k] = Length(ek); } catch (...) { lm[k] = -1.0; }
        if (points_[f_slots[k]].border) ++nbv;
      }
      const double angle_tol = (tan_quarter > 0.0) ? std::max(base_tol, max_le * tan_quarter) : base_tol;
      const char* cause = "limit";
      if (!above(parent, face, row.measured.distances)) {
        ++n_geom_angle;
        cause = "geom_angle";
      } else {
        switch (row.reason) {
          case SurfaceRemaining::Short: ++n_short; cause = "short"; break;
          case SurfaceRemaining::Border: ++n_border; cause = "border"; break;
          case SurfaceRemaining::Refused: ++n_refused; cause = "refused"; break;
          case SurfaceRemaining::NeighborLocked: ++n_locked; cause = "locked"; break;
          case SurfaceRemaining::Limit: ++n_limit; cause = "limit"; break;
        }
      }
      worst.push_back({err, base_tol, angle_tol, ctr, face.v, le, lm, nbv, cause});
    }
    if (n_over > 0) {
      std::sort(worst.begin(), worst.end(), [](const AftRec& a, const AftRec& b) { return a.err > b.err; });
      std::ostringstream oss;
      oss << std::setprecision(6) << "AFT7_DIST_SUMMARY rank=" << SU2_MPI::GetRank()
          << " over_hausd=" << n_over << " geom_angle=" << n_geom_angle << " short=" << n_short
          << " border=" << n_border << " refused=" << n_refused << " locked=" << n_locked
          << " limit=" << n_limit << " max_err=" << max_err << " geom_angle_deg=" << options_.surface_geom_angle_deg << '\n';
      for (size_t i = 0; i < std::min<size_t>(8, worst.size()); ++i) {
        const auto& w = worst[i];
        oss << "AFT7_WORST_TRI rank=" << SU2_MPI::GetRank() << " idx=" << i
            << " err=" << w.err << " tol=" << w.base_tol << " angle_tol=" << w.angle_tol
            << " cause=" << w.cause << " bdr_v=" << w.n_border_v
            << " vids=(" << w.vids[0] << "," << w.vids[1] << "," << w.vids[2] << ")"
            << " xyz=(" << w.c.x << "," << w.c.y << "," << w.c.z << ")"
            << " L=(" << w.le[0] << "," << w.le[1] << "," << w.le[2] << ")"
            << " Lm=(" << w.lm[0] << "," << w.lm[1] << "," << w.lm[2] << ")\n";
      }
      std::cout << oss.str() << std::flush;
    }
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

void DumpBL14DD0D1CollapseStats(int rank, int pass_idx);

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
  const bool d0_on = (std::getenv("SU2_NATIVE_BL14D_DIAG") != nullptr);
  static int d0_pass_idx = 0;
  if (d0_on) ++d0_pass_idx;
  auto& rdiag = RefusalDiag();
  const char* rdiag_env = std::getenv("SU2_NATIVE_SURFACE_REFUSAL_DIAG");
  rdiag.enabled = (rdiag_env != nullptr && rdiag_env[0] != '\0' && rdiag_env[0] != '0');
  static int rdiag_pass = 0;
  if (rdiag.enabled) rdiag.Reset(++rdiag_pass);
  const int d0_wing_marker = []() {
    const char* e = std::getenv("SU2_NATIVE_BL14D_WING_MARKER");
    return (e && e[0] != '\0') ? std::atoi(e) : 2;
  }();
  const auto* d0_sg = d0_on ? dynamic_cast<const StateSurfaceGeometry*>(&geometry) : nullptr;
  auto d0_marker_of = [&](PhysicalFace pf) -> int {
    if (!d0_sg) return -1;
    return d0_sg->State().Geometry().Reference().Get(Bindings(pf.cell)[pf.face].facet).marker;
  };
  auto d0_reg_of = [](Point p) -> size_t {
    const double yb = p.y / 1.1963;
    const double c = 0.8059 + (0.4510 - 0.8059) * std::clamp(yb, 0.0, 1.0);
    const double xc = (p.x - p.y * 0.5773502691896257) / std::max(c, 1e-12);
    if (yb >= 0.96) return 2;
    if (xc <= 0.05) return 0;
    if (xc >= 0.95) return 1;
    if (p.z > 0.0 && yb < 0.60 && xc >= 0.30 && xc <= 0.72) return 3;
    if (p.z > 0.0 && yb >= 0.60 && yb < 0.96 && xc >= 0.12 && xc <= 0.68) return 4;
    return 5;
  };
  auto d0_count_all = [&](std::map<int, size_t>& by_m, std::array<size_t, 6>& wing_reg) {
    by_m.clear();
    wing_reg = {};
    for (const auto pf : PhysicalFaces()) {
      const int m = d0_marker_of(pf);
      ++by_m[m];
      if (m == d0_wing_marker) {
        const auto fv = OrientedFace(cells_[pf.cell].vertices, pf.face);
        const Point a = points_[fv[0]].node.p, b = points_[fv[1]].node.p, c = points_[fv[2]].node.p;
        ++wing_reg[d0_reg_of({(a.x + b.x + c.x) / 3.0, (a.y + b.y + c.y) / 3.0, (a.z + b.z + c.z) / 3.0})];
      }
    }
  };
  std::map<int, size_t> m_in, m_l, m_d, m_c;
  std::array<size_t, 6> w_in{}, w_l{}, w_d{}, w_c{};
  if (d0_on) d0_count_all(m_in, w_in);
  report(stats.surface.faces_in, stats.surface.points_in);
  SurfaceLength(geometry, point_ids, cell_limit, stats);
  if (d0_on) d0_count_all(m_l, w_l);
  if (count_short) stats.surface.short_after_l = short_edges("after_l");
  SurfaceDistance(geometry, point_ids, cell_limit, stats);
  if (d0_on) d0_count_all(m_d, w_d);
  if (count_short) stats.surface.short_after_d = short_edges("after_d");
  report(stats.surface.faces_before_c, stats.surface.points_before_c);
  if (options_.surface_collapses) SurfaceCollapseWork(geometry, stats, remote);
  if (d0_on) d0_count_all(m_c, w_c);
  if (count_short)
    stats.surface.short_after_c = options_.surface_collapses ? short_edges("after_c") : stats.surface.short_after_d;
  MarkUnresolved();
  report(stats.surface.faces_out, stats.surface.points_out);
  if (rdiag.enabled) {
    std::ostringstream oss;
    oss << rdiag.lines.str();
    oss << "CAD3A_SURFACE_REFUSAL_SUMMARY pass=" << rdiag.pass_idx << " rank=" << SU2_MPI::GetRank()
        << " outward=" << rdiag.outward_count << " outward_max=" << rdiag.outward_max
        << " out_b=(" << rdiag.outward_buckets[0] << ',' << rdiag.outward_buckets[1] << ','
        << rdiag.outward_buckets[2] << ',' << rdiag.outward_buckets[3] << ',' << rdiag.outward_buckets[4] << ')'
        << " valid_nonfinite_h=" << rdiag.valid_nonfinite_h << " valid_metric_exc=" << rdiag.valid_metric_exc
        << " valid_nonfinite_metric=" << rdiag.valid_nonfinite_metric << " valid_prepare=" << rdiag.valid_prepare
        << " valid_exact_pos=" << rdiag.valid_exact_pos;
    if (!rdiag.outward_by_marker.empty()) {
      oss << " out_mk=";
      bool first = true;
      for (const auto& [mk, cnt] : rdiag.outward_by_marker) {
        if (!first) oss << ',';
        first = false;
        oss << mk << ':' << cnt;
      }
    }
    oss << '\n';
    std::cout << oss.str() << std::flush;
    rdiag.enabled = false;
  }
  if (d0_on) {
    const int rk = SU2_MPI::GetRank();
    static constexpr const char* kRegNames[6] = {"LE", "TE", "Tip", "InnerShock", "OuterShock", "Rest"};
    std::ostringstream oss;
    for (const auto& [m, cnt_c] : m_c) {
      oss << "BL14D_D0_MARKER pass=" << d0_pass_idx << " rank=" << rk << " marker=" << m
          << " in=" << m_in[m] << " afterL=" << m_l[m] << " afterD=" << m_d[m] << " afterC=" << cnt_c << "\n";
    }
    for (size_t r = 0; r < 6; ++r) {
      oss << "BL14D_D0_WING pass=" << d0_pass_idx << " rank=" << rk << " reg=" << kRegNames[r]
          << " in=" << w_in[r] << " afterL=" << w_l[r] << " afterD=" << w_d[r] << " afterC=" << w_c[r] << "\n";
    }
    std::cout << oss.str();
    if (const char* edir = std::getenv("SU2_NATIVE_BL14D_DIR")) {
      std::ofstream ef(std::string(edir) + "/wing_edges_r" + std::to_string(rk) + ".csv");
      ef << "id_a,id_b,reg,lm\n";
      std::set<SurfaceEdge> seen_e;
      for (const auto pf : PhysicalFaces()) {
        if (d0_marker_of(pf) != d0_wing_marker) continue;
        const auto fv = OrientedFace(cells_[pf.cell].vertices, pf.face);
        for (unsigned k = 0; k < 3; ++k) {
          const Edge e = ById({fv[k], fv[(k + 1) % 3]});
          const SurfaceEdge ids = Ids(points_, e);
          if (!seen_e.insert(ids).second) continue;
          const Point a = points_[e[0]].node.p, b = points_[e[1]].node.p;
          const size_t r = d0_reg_of({0.5 * (a.x + b.x), 0.5 * (a.y + b.y), 0.5 * (a.z + b.z)});
          ef << ids[0] << "," << ids[1] << "," << r << "," << Length(e) << "\n";
        }
      }
    }
    DumpBL14DD0D1CollapseStats(rk, d0_pass_idx);
  }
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
