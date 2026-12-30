/*!
 * \file CNativeLocalSurfaceGeometry3D.cpp
 * \brief Float surface walk, exact feature traces and validated surface state rebuild.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#include "NativeLocalSurfaceExchange.hpp"

#include "../../../include/adaptation/CNativeLocalSurface3D.hpp"
#include "../../../include/adaptation/CNativeCADReference3D.hpp"
#include "../../../include/adaptation/CNativeCurvedAtlas3D.hpp"
#include "../../../include/adaptation/CNativeCurvedReference.hpp"
#include "../../../include/adaptation/CNativeGeometryBackend3D.hpp"
#include "../../../include/adaptation/CNativeGeometryCertificates3D.hpp"
#include "../../../include/adaptation/CNativeMarkerTolerance3D.hpp"
#include "../../../include/adaptation/CNativeTimerTree3D.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <set>
#include <stdexcept>
#include <tuple>

namespace SU2NativeLocal3D {
namespace {
using BoundaryState = SU2Native3D::BoundaryParameterState;
using SU2NativeGeometry::AtlasBudget;
using SU2NativeGeometry::BoundaryCoverage;
using SU2NativeGeometry::EdgeTrace;
using SU2Native3D::PlanarReference;
using SU2Native3D::Patch;
using transfer_memory::Add;
using transfer_memory::Mul;
using Triangle = std::array<BoundaryPoint, 3>;
using Scope = SU2NativeTiming3D::Scope;
using Operation = SU2NativeTiming3D::Operation;

thread_local size_t* query_scratch_maximum = nullptr;

class QueryPeak {
 public:
  explicit QueryPeak(AtlasBudget& budget)
      : budget_(budget), maximum_(query_scratch_maximum), historical_(budget.peak_bytes),
        baseline_(budget.caller_bytes) {
    if (maximum_) budget_.peak_bytes = baseline_;
  }

  ~QueryPeak() {
    if (!maximum_) return;
    *maximum_ = std::max(*maximum_, budget_.peak_bytes - baseline_);
    budget_.peak_bytes = std::max(historical_, budget_.peak_bytes);
  }

 private:
  AtlasBudget& budget_;
  size_t* maximum_;
  size_t historical_, baseline_;
};

template <class Container>
size_t MapBytes(const Container& rows) {
  return Mul(rows.size(), sizeof(typename Container::value_type) + 4 * sizeof(void*));
}

using WalkWeights = std::array<double, 3>;
using WalkNet = std::array<WalkWeights, 10>;

WalkWeights Values(Point p) { return {p.x, p.y, p.z}; }
using SU2NativeGeometry::MappedFacetReference;
using SU2NativeGeometry::SurfaceBinding;

struct WalkStart {
  Id facet = UINT64_MAX;
  double u = 0, v = 0;
};

struct WalkResult {
  Id facet = UINT64_MAX;
  double u = 0, v = 0, distance = std::numeric_limits<double>::infinity();
  bool converged = false;
};

double WalkDistance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

class Walker {
 public:
  explicit Walker(const BoundaryState& state) : state(state), geometry(state.Geometry()) {
    std::map<SurfaceEdge, std::pair<Id, unsigned>> first;
    for (const auto& [id, face] : geometry.Reference().Facets()) {
      auto& row = facets[id];
      row.entity = state.Entity(id);
      for (unsigned k = 0; k < 3; ++k) row.vertices[k] = face.v[k].id;
      const auto net = geometry.Curves().find(id);
      row.curved = net != geometry.Curves().end();
      for (unsigned k = 0; k < 3; ++k) row.net[k] = Values(face.v[k].p);
      if (row.curved)
        for (unsigned k = 0; k < row.net.size(); ++k) row.net[k] = Values(net->second[k]);
      for (unsigned k = 0; k < 3; ++k) {
        SurfaceEdge edge{row.vertices[(k + 1) % 3], row.vertices[(k + 2) % 3]};
        if (edge[0] > edge[1]) std::swap(edge[0], edge[1]);
        if (state.Mobility().features.count(edge)) continue;
        const auto [where, inserted] = first.emplace(edge, std::make_pair(id, k));
        if (inserted) continue;
        const auto [other, opposite] = where->second;
        if (facets.at(other).entity != row.entity) continue;
        row.neighbors[k] = other;
        facets.at(other).neighbors[opposite] = id;
      }
    }
  }

  size_t ResidentBytes() const { return MapBytes(facets); }

  WalkStart Start(const SurfaceFace& face, const Triangle& triangle, Point query, const WalkWeights& weights) const {
    if (std::all_of(triangle.begin(), triangle.end(), [&](const auto& point) {
          return !SU2NativeGeometry::IsDirectSurfaceBinding(point.binding) && geometry.Supports(face.facet, point.binding);
        }))
      return Interpolated(face.facet, triangle, weights);

    const auto nearest = std::min_element(triangle.begin(), triangle.end(), [&](const auto& a, const auto& b) {
      const auto left = WalkDistance(a.node.p, query), right = WalkDistance(b.node.p, query);
      return left == right ? a.node.id < b.node.id : left < right;
    });
    if (SU2NativeGeometry::IsDirectSurfaceBinding(nearest->binding)) {
      return {face.facet, 1.0 / 3.0, 1.0 / 3.0};
    }
    Id oriented = UINT64_MAX, equal = UINT64_MAX;
    const auto entity = facets.at(face.facet).entity;
    const std::array<Point, 3> corners{triangle[0].node.p, triangle[1].node.p, triangle[2].node.p};
    geometry.ForFacets(nearest->binding, [&](Id side) {
      if (facets.at(side).entity != entity) return;
      equal = std::min(equal, side);
      if (geometry.OrientedFace(side, nearest->binding, corners)) oriented = std::min(oriented, side);
    });
    const Id side = oriented == UINT64_MAX ? equal : oriented;
    if (side == UINT64_MAX) return {face.facet, 1.0 / 3.0, 1.0 / 3.0};
    const auto uv = geometry.SurfaceCoordinates(side, nearest->binding);
    return {side, uv.y, uv.z};
  }

  WalkStart EdgeStart(const SurfaceFace& face, const Triangle& triangle, unsigned first, unsigned second,
                      Point query) const {
    WalkWeights weights{};
    weights.at(first) = weights.at(second) = .5;
    const auto& a = triangle.at(first).binding;
    const auto& b = triangle.at(second).binding;
    if (SU2NativeGeometry::IsDirectSurfaceBinding(a) || SU2NativeGeometry::IsDirectSurfaceBinding(b))
      return Start(face, triangle, query, weights);
    if (geometry.Supports(face.facet, a) && geometry.Supports(face.facet, b))
      return Interpolated(face.facet, triangle, weights);
    Id side = UINT64_MAX;
    const auto entity = facets.at(face.facet).entity;
    geometry.ForFacets(a, [&](Id candidate) {
      if (facets.at(candidate).entity == entity && geometry.Supports(candidate, b)) side = std::min(side, candidate);
    });
    return side == UINT64_MAX ? Start(face, triangle, query, weights) : Interpolated(side, triangle, weights);
  }

  WalkResult Run(Point query, WalkStart start) const {
    if (start.facet == UINT64_MAX) return {};
    auto best = Minimize(query, start.facet, start.u, start.v);
    std::vector<Id> visited{start.facet};
    size_t changes = 0;
    constexpr size_t maximum_changes = 64;
    while (changes < maximum_changes) {
      const auto& facet = facets.at(best.facet);
      const WalkWeights weights{1 - best.u - best.v, best.u, best.v};
      WalkResult next;
      next.distance = best.distance;
      auto consider = [&](Id candidate) {
        if (candidate == UINT64_MAX || std::find(visited.begin(), visited.end(), candidate) != visited.end()) return;
        visited.push_back(candidate);
        const auto& vertices = facets.at(candidate).vertices;
        WalkWeights mapped{};
        for (unsigned i = 0; i < 3; ++i)
          for (unsigned j = 0; j < 3; ++j)
            if (facet.vertices[i] == vertices[j]) mapped[j] = weights[i];
        auto hit = Minimize(query, candidate, mapped[1], mapped[2]);
        if (hit.distance < next.distance) next = hit;
      };

      const auto zero = std::count(weights.begin(), weights.end(), 0.);
      if (zero == 0) break;
      if (zero == 1) {
        const auto opposite = std::find(weights.begin(), weights.end(), 0.) - weights.begin();
        consider(facet.neighbors[opposite]);
      } else {
        const Id vertex = facet.vertices[std::max_element(weights.begin(), weights.end()) - weights.begin()];
        for (Id candidate : Fan(best.facet, vertex)) consider(candidate);
      }
      if (next.facet == UINT64_MAX) break;
      best = next;
      ++changes;
    }
    best.converged = best.converged && changes < maximum_changes;
    return best;
  }

  SurfaceBinding Binding(const WalkResult& result) const {
    const auto& f = facets.at(result.facet);
    const auto u = result.u, v = result.v;
    auto edge = [&](unsigned a, unsigned b, double t) {
      return f.vertices[a] < f.vertices[b] ? geometry.EdgePoint({f.vertices[a], f.vertices[b]}, t)
                                           : geometry.EdgePoint({f.vertices[b], f.vertices[a]}, 1 - t);
    };
    if (u == 1) return geometry.Vertex(f.vertices[1]);
    if (v == 1) return geometry.Vertex(f.vertices[2]);
    if (u == 0 && v == 0) return geometry.Vertex(f.vertices[0]);
    if (v == 0) return edge(0, 1, u);
    if (u == 0) return edge(0, 2, v);
    if (1 - u - v == 0) return edge(1, 2, v);
    return geometry.FacetPoint(result.facet, u, v);
  }

  std::array<WalkResult, 4> Samples(const SurfaceFace& face, const Triangle& triangle) const {
    constexpr std::array<WalkWeights, 4> weights{
        {{1. / 3., 1. / 3., 1. / 3.}, {.5, .5, 0}, {0, .5, .5}, {.5, 0, .5}}};
    std::array<WalkResult, 4> results;
    for (size_t i = 0; i < weights.size(); ++i) {
      Point query;
      for (unsigned k = 0; k < 3; ++k) {
        query.x += weights[i][k] * triangle[k].node.p.x;
        query.y += weights[i][k] * triangle[k].node.p.y;
        query.z += weights[i][k] * triangle[k].node.p.z;
      }
      results[i] = Run(query, Start(face, triangle, query, weights[i]));
    }
    return results;
  }

 private:
  struct Stencil {
    WalkNet net{};
    bool curved = false;
    std::array<Id, 3> vertices;
    std::array<Id, 3> neighbors{UINT64_MAX, UINT64_MAX, UINT64_MAX};
    BoundaryState::EntityKey entity;
  };

  WalkStart Interpolated(Id side, const Triangle& triangle, const WalkWeights& weights) const {
    WalkStart result{side};
    for (size_t k = 0; k < weights.size(); ++k) {
      if (weights[k] == 0) continue;
      const auto uv = geometry.SurfaceCoordinates(side, triangle[k].binding);
      result.u += weights[k] * uv.y;
      result.v += weights[k] * uv.z;
    }
    return result;
  }

  WalkResult Minimize(Point query, Id side, double u, double v) const {
    using namespace SU2NativeCurved::detail;
    const auto& row = facets.at(side);
    const auto& original = row.net;
    if (!row.curved) {
      ClosestOnTriangle(Values(query), original[0], original[1], original[2], u, v);
      WalkWeights point{};
      for (unsigned k = 0; k < 3; ++k)
        point[k] = (1 - u - v) * original[0][k] + u * original[1][k] + v * original[2][k];
      return {side, u, v, WalkDistance(query, {point[0], point[1], point[2]}), true};
    }
    auto normalized = original;
    const auto target = NormalizeTriangleProjection(normalized, {query.x, query.y, query.z});
    ClampSimplex(u, v);
    const bool converged = MinimizeTriangle(
        target, u, v, [&](double a, double b) { return TrianglePatch(normalized, 1 - a - b, a, b); },
        [&](double a, double b, WalkWeights& first, WalkWeights& second) {
          TriangleDerivatives(normalized, a, b, first, second);
        });
    constexpr double tiny = 1e-13;
    if (u < tiny) u = 0;
    if (v < tiny) v = 0;
    if (1 - u - v < tiny) {
      const double sum = u + v;
      u /= sum;
      v = 1 - u;
    }
    const auto foot = TrianglePatch(original, 1 - u - v, u, v);
    return {side, u, v, WalkDistance(query, {foot[0], foot[1], foot[2]}), converged};
  }

  std::vector<Id> Fan(Id start, Id vertex) const {
    std::vector<Id> fan{start};
    for (size_t i = 0; i < fan.size(); ++i) {
      const auto& row = facets.at(fan[i]);
      for (unsigned k = 0; k < 3; ++k) {
        const auto next = row.neighbors[k];
        if (row.vertices[k] == vertex || next == UINT64_MAX) continue;
        if (std::find(fan.begin(), fan.end(), next) == fan.end()) fan.push_back(next);
      }
    }
    std::sort(fan.begin(), fan.end());
    return fan;
  }

  const BoundaryState& state;
  const MappedFacetReference& geometry;
  std::map<Id, Stencil> facets;
};

SurfaceEdge EdgeKey(Id a, Id b) { return {std::min(a, b), std::max(a, b)}; }

SurfaceFaceKey FaceKey(SurfaceFaceKey face) {
  std::sort(face.begin(), face.end());
  return face;
}

SurfaceFaceKey FaceOrder(SurfaceFaceKey face) {
  const auto first = std::min_element(face.begin(), face.end());
  std::rotate(face.begin(), first, face.end());
  return face;
}

bool SamePosition(Point a, Point b) {
  const auto left = Values(a), right = Values(b);
  return std::memcmp(left.data(), right.data(), sizeof(double) * 3) == 0;
}

Point Midpoint(Point a, Point b) {
  return {0.5 * (a.x + b.x), 0.5 * (a.y + b.y), 0.5 * (a.z + b.z)};
}

std::array<SurfaceFace, 4> Children(const std::array<SurfaceFace, 2>& parents, SurfaceEdge edge, Id middle) {
  std::array<SurfaceFace, 4> children;
  size_t i = 0;
  for (const auto& parent : parents)
    for (Id id : edge) {
      auto child = parent;
      *std::find(child.v.begin(), child.v.end(), id) = middle;
      children[i++] = child;
    }
  return children;
}

SurfacePlacement Refused(SurfaceRefusal refusal, std::string reason = {}) {
  SurfacePlacement result;
  result.refusal = refusal;
  result.reason = std::move(reason);
  return result;
}

const BoundaryState& GetState(const std::shared_ptr<const PlanarReference>& reference) {
  if (!reference || !reference->Parameters() || !reference->Parameters()->EntityGeometry() ||
      !reference->Parameters()->Mobility().identity)
    throw std::invalid_argument("Native surface splits require an entity geometry state and mobility policy.");
  return *reference->Parameters();
}

double Clock(bool report) { return report ? SU2_MPI::Wtime() : 0.; }

struct CreatedRecord {
  BoundaryPoint point;
  uint64_t source = 0;
  template <class Stream>
  void Fields(Stream& stream) { stream(point, source); }
};

struct RemovedRecord {
  Id id = 0;
  uint64_t source = 0;
  template <class Stream>
  void Fields(Stream& stream) { stream(id, source); }
};

struct ErasedRecord {
  SurfaceEdge edge;
  template <class Stream>
  void Fields(Stream& stream) { stream(edge); }
};

struct AtlasPage {
  uint64_t source = 0, revision = 0, identity = 0, sequence = 0, total = 0, used = 0;
  std::array<uint64_t, 64> words{};
  template <class Stream>
  void Fields(Stream& stream) { stream(source, revision, identity, sequence, total, used, words); }
};

std::vector<AtlasPage> EncodePages(const BoundaryCoverage& coverage, const BoundaryState& state, int rank,
                                  size_t ceiling, size_t caller) {
  if (coverage.traces.empty()) return {};
  const auto bytes = SU2Native3D::EncodeBoundaryAtlas(coverage, {}, ceiling, caller);
  SU2NativeBoundary2D::RecordStream input(bytes);
  constexpr size_t page_words = std::tuple_size<decltype(AtlasPage::words)>::value;
  const auto words = bytes.size() / sizeof(uint64_t);
  const auto count = transfer_memory::CeilDiv(words, page_words);
  std::vector<AtlasPage> pages(count);
  for (size_t i = 0; i < count; ++i) {
    auto& page = pages[i];
    page.source = rank;
    page.revision = state.Revision();
    page.identity = state.Mobility().identity;
    page.sequence = i;
    page.total = count;
    page.used = std::min(page_words, words - i * page_words);
    for (size_t j = 0; j < page.used; ++j) input(page.words[j]);
  }
  if (!input.End()) throw std::invalid_argument("Native local surface trace payload is not word-aligned.");
  return pages;
}

template <class Consumer>
void DecodePages(std::vector<AtlasPage>& pages, const BoundaryState& state, int ranks, size_t ceiling, size_t caller,
                 Consumer consume) {
  std::sort(pages.begin(), pages.end(), [](const auto& a, const auto& b) {
    return std::tie(a.source, a.sequence) < std::tie(b.source, b.sequence);
  });
  for (size_t first = 0; first < pages.size();) {
    const auto source = pages[first].source, total = pages[first].total;
    size_t last = first + 1;
    while (last < pages.size() && pages[last].source == source) ++last;
    if (source >= static_cast<uint64_t>(ranks) || total != last - first)
      throw std::invalid_argument("Native local surface trace payload has missing or duplicate pages.");
    std::vector<char> bytes;
    bytes.reserve(Mul(total, sizeof(AtlasPage::words)));
    SU2NativeBoundary2D::RecordStream output(bytes);
    for (size_t i = first; i < last; ++i) {
      const auto& p = pages[i];
      if (p.sequence != i - first || p.total != total || p.revision != state.Revision() ||
          p.identity != state.Mobility().identity || p.used == 0 || p.used > p.words.size() ||
          (i + 1 < last && p.used != p.words.size()))
        throw std::invalid_argument("Native local surface trace payload has stale or inconsistent pages.");
      for (size_t j = 0; j < p.used; ++j) {
        auto word = p.words[j];
        output(word);
      }
    }
    BoundaryCoverage coverage;
    SU2NativeGeometry::MobilityPolicy policy;
    SU2Native3D::DecodeBoundaryAtlas(bytes, coverage, policy, ceiling, caller);
    if (!coverage.faces.empty() || policy.identity || !policy.roles.empty() || !policy.features.empty() ||
        !policy.corners.empty() || !policy.bodies.empty() || !policy.sheets.empty())
      throw std::invalid_argument("Native local surface trace payload attempts a face or policy edit.");
    consume(source, std::move(coverage));
    first = last;
  }
}

SurfaceFace OwnedFace(const SU2Native3D::OwnedCell& row, unsigned k) {
  const auto order = OrientedFace({0, 1, 2, 3}, k);
  return {{row.cell.v[order[0]].id, row.cell.v[order[1]].id, row.cell.v[order[2]].id}, row.physical[k].facet};
}

std::vector<SurfaceFace> OwnedFaces(const Owned& owned) {
  std::vector<SurfaceFace> faces;
  for (const auto& entry : owned)
    for (unsigned k = 0; k < 4; ++k)
      if (entry.second.physical[k].present) faces.push_back(OwnedFace(entry.second, k));
  return faces;
}

size_t CheckOwnedFaces(const Owned& owned, const BoundaryState& next) {
  size_t faces = 0;
  for (const auto& entry : owned) {
    const auto& row = entry.second;
    for (unsigned k = 0; k < 4; ++k) {
      if (!row.physical[k].present) continue;
      ++faces;
      const auto face = OwnedFace(row, k);
      const auto& checked = next.Surface().at(FaceKey(face.v));
      if (checked.v != FaceOrder(face.v) || checked.facet != next.Geometry().Canonical(face.facet))
        throw std::invalid_argument("Native local surface state has a different owned face order or anchor.");
      for (auto index : OrientedFace({0, 1, 2, 3}, k)) {
        const auto& node = row.cell.v[index];
        const auto* point = next.Find(node.id);
        if (!point || point->node.id != node.id || !SamePosition(node.p, point->node.p))
          throw std::invalid_argument("Native local surface state has a different owned boundary point.");
      }
    }
  }
  return faces;
}
}  // namespace

SurfaceQueryScratch::SurfaceQueryScratch(size_t* maximum) : previous_(query_scratch_maximum) {
  query_scratch_maximum = maximum;
}

SurfaceQueryScratch::~SurfaceQueryScratch() { query_scratch_maximum = previous_; }

struct StateSurfaceGeometry::Impl {
  Impl(std::shared_ptr<const PlanarReference> reference, AtlasBudget input)
      : original(std::move(reference)), state(GetState(original)), walker(state), budget(std::move(input)),
        caller_bytes(budget.caller_bytes) {
    for (const auto& entry : state.Records()) AddKeys(entry.second.point);
    for (const auto& tr : state.Coverage().traces) {
      for (Id vid : tr.first) {
        const auto* bp = state.Find(vid);
        if (bp && SU2NativeGeometry::IsCADBinding(bp->binding) && bp->binding.dimension == 2)
          cad_feature_points.insert(vid);
      }
    }
    if (state.CADAttachment() && state.CADAttachment()->model) cad = std::make_unique<CADState>(state);
  }

  const BoundaryPoint* Find(Id id) const {
    if (removed.count(id)) return nullptr;
    const auto found = created.find(id);
    return found == created.end() ? state.Find(id) : &found->second;
  }

  const BoundaryPoint& At(Id id) const {
    const auto* point = Find(id);
    if (!point) throw std::invalid_argument("Native local surface point has no persistent association.");
    return *point;
  }

  const EdgeTrace* Trace(const SurfaceEdge& edge) const {
    if (erased.count(edge)) return nullptr;
    const auto added = overlay.traces.find(edge);
    if (added != overlay.traces.end()) return &added->second;
    const auto found = state.Coverage().traces.find(edge);
    return found == state.Coverage().traces.end() ? nullptr : &found->second;
  }

  Triangle Corners(const SurfaceFace& face, const BoundaryPoint* middle = nullptr) const {
    Triangle result;
    for (unsigned k = 0; k < 3; ++k) {
      const Id id = face.v[k];
      result[k] = middle && id == middle->node.id ? *middle : At(id);
    }
    return result;
  }

  bool Duplicate(const BoundaryPoint& point) const {
    return supports.count(BoundaryState::BindingKey(point)) || coordinates.count(Values(point.node.p));
  }

  void AddKeys(const BoundaryPoint& point) {
    supports.insert(BoundaryState::BindingKey(point));
    coordinates.insert(Values(point.node.p));
  }

  size_t ResidentBytes() const {
    // The patch and cad pointers are the last members and pointer-aligned, so sizeof without them is the legacy size (ZR1-26).
    static_assert(alignof(std::remove_reference_t<decltype(*this)>) == alignof(std::unique_ptr<PatchState>),
                  "Native local surface geometry layout changed; recheck the legacy byte charge.");
    static_assert(alignof(std::unique_ptr<CADState>) == alignof(std::unique_ptr<PatchState>),
                  "Native local surface CAD pointer alignment mismatch.");
    const size_t patch_bytes = patch ? Add(sizeof(PatchState), transfer_memory::Bytes(patch->journal)) : 0;
    const size_t cad_bytes = cad ? Add(sizeof(CADState), MapBytes(cad->owners),
                                       transfer_memory::Bytes(cad->face_normal_sign)) : 0;
    return Add(sizeof(*this) - sizeof(patch) - sizeof(cad), patch_bytes, cad_bytes, walker.ResidentBytes(),
               MapBytes(created), MapBytes(removed), MapBytes(erased), MapBytes(supports), MapBytes(coordinates),
               SU2Native3D::BoundaryCoverageBytes(overlay), transfer_memory::Bytes(pending_points),
               transfer_memory::Bytes(pending_removed), transfer_memory::Bytes(pending_traces),
               transfer_memory::Bytes(pending_erased));
  }

  void CheckBudget() {
    if (budget.work_exhausted) throw std::length_error("Native local surface work_exhausted.");
    if (budget.time_exhausted) throw std::length_error("Native local surface time_exhausted.");
  }

  void BeginQuery() {
    budget.CheckTime();
    const auto* certificates = SU2Native3D::geometry_certificates::active;
    const auto new_bytes = certificates && certificates->SameStage(state)
        ? transfer_memory::Bytes(certificates->core) - certificates->core_charged_bytes : 0;
    budget.caller_bytes = Add(caller_bytes, ResidentBytes(), new_bytes);
    if (budget.caller_bytes == SIZE_MAX || budget.caller_bytes > budget.maximum_bytes)
      throw std::length_error("Native local surface overlay exceeds its working-storage ceiling.");
  }

  bool Propose(const std::array<Node, 2>& ends, const EdgeTrace& trace, Id id, BoundaryPoint& point,
               std::string& reason, const SU2NativeGeometry::SeamInterval* split = nullptr,
               const std::array<SurfaceFace, 2>* parents = nullptr) {
    const auto a = ends[0].p, b = ends[1].p;
    // CAD-7C.3: When a CAD B-Rep curve applies to this feature/seam edge, project Midpoint(a, b) strictly
    // inside the oriented B-Rep parameter interval and evaluate the STEP curve directly (persistent dim=1 binding).
    if (cad && cad->attachment.model) {
      const auto edge = EdgeKey(ends[0].id, ends[1].id);
      SU2NativeCAD::CADCurveSplit proposal;
      if (parents) {
        proposal = SU2NativeCAD::ProjectCurveSplit(state, At(edge[0]), At(edge[1]), (*parents)[0].facet,
                                                  (*parents)[1].facet, {id, Midpoint(a, b)});
      }
      if (proposal.interval || (split && split->is_cad)) {
        if (proposal.point) {
          point = *proposal.point;
          reason.clear();
          return true;
        }
      } else if (!split && parents && IsCADFacet((*parents)[0].facet) && IsCADFacet((*parents)[1].facet)) {
        // Non-seam feature trace running across the interior of a single smooth CAD face (e.g. sharp initial-mesh
        // dihedral on a curved WingTip): project directly onto the exact CAD face instead of the coarse polyline.
        const auto it0 = cad->attachment.facet_to_cad_face.find((*parents)[0].facet);
        const auto it1 = cad->attachment.facet_to_cad_face.find((*parents)[1].facet);
        if (it0 != cad->attachment.facet_to_cad_face.end() && it1 != cad->attachment.facet_to_cad_face.end() &&
            it0->second >= 0 && it0->second == it1->second) {
          const int cf = it0->second;
          const Point mid = Midpoint(a, b);
          const auto pr = cad->attachment.model->ProjectOnSpecificFace(mid, cf, /*require_in_trim=*/true,
                                                                       /*compute_normal=*/false);
          if (pr.valid && pr.in_trim) {
            const SU2NativeGeometry::SurfaceBinding cand_b{Id(cf), SU2NativeGeometry::kCADBindingVersion, 2, pr.u, pr.v};
            point = BoundaryPoint{{id, pr.point}, cand_b};
            reason.clear();
            return true;
          }
        }
      }
      // The CAD trace cut is a surrogate and cannot represent a mapped midpoint's exact key.
      if ((split && split->is_cad) || SU2NativeGeometry::IsCADBinding(At(edge[0]).binding) ||
          SU2NativeGeometry::IsCADBinding(At(edge[1]).binding)) {
        reason = "CAD feature has no admissible projection on its prescribed support.";
        return false;
      }
    }
    bool accepted = false;
    try {
      accepted = SU2NativeGeometry::ProposeFeaturePoint(state.Geometry(), state.Mobility(), {trace}, a, b,
                                                       {id, Midpoint(a, b)}, point, budget, reason, split);
    } catch (const std::exception& e) {
      reason = e.what();
    }
    CheckBudget();
    return accepted;
  }

  SurfacePlacement PlaceOnFeature(const std::array<Node, 2>& ends, const std::array<SurfaceFace, 2>& parents,
                                  Id id, const EdgeTrace& trace, const SU2NativeGeometry::SeamInterval* split) {
    BoundaryPoint middle;
    std::string reason;
    if (!Propose(ends, trace, id, middle, reason, split, &parents)) return Refused(SurfaceRefusal::Feature, reason);
    if (Duplicate(middle)) return Refused(SurfaceRefusal::Duplicate);

    const auto edge = EdgeKey(ends[0].id, ends[1].id);
    Patch old;
    old.surface.assign(parents.begin(), parents.end());
    for (const auto& parent : parents)
      for (Id vertex : parent.v) old.parameters.emplace(vertex, At(vertex));
    old.coverage.traces.emplace(edge, trace);
    auto points = old.parameters;
    points.emplace(id, middle);
    const auto children = Children(parents, edge, id);
    if (split) {
      try {
        state.CheckSeamSplit(edge, parents, children, points, id);
      } catch (const std::invalid_argument& e) {
        return Refused(SurfaceRefusal::Feature, e.what());
      }
    }
    const std::vector<SurfaceFace> faces(children.begin(), children.end());
    std::map<SurfaceEdge, EdgeTrace> traces;
    bool accepted = false;
    try {
      if (SU2NativeGeometry::IsCADBinding(middle.binding)) {
        accepted = SU2NativeGeometry::SplitCADFeatureTrace(state.Geometry(), state.Mobility(), trace, edge, id,
                                                           middle.node.p, traces, budget, reason);
        if (accepted)
          for (auto& child : traces) state.BindCADTraceEnds(child.first, child.second, points, budget);
      } else {
        accepted = SU2NativeGeometry::RebuildFeatureTraces(old, faces, points, *original, traces, budget, reason);
      }
    } catch (const std::exception& e) {
      reason = e.what();
    }
    CheckBudget();
    if (!accepted) return Refused(SurfaceRefusal::Trace, reason);

    SurfacePlacement result;
    result.point = middle;
    result.parent = edge;
    for (Id end : edge) {
      auto child = traces.extract(EdgeKey(end, id));
      if (child.empty()) return Refused(SurfaceRefusal::Trace, "Feature replacement omitted a child trace.");
      result.children.insert(std::move(child));
    }
    return result;
  }

  double ProjectorBound(Point query, const SurfaceBinding& binding) const {
    // As in the engine's projector, a model foot within its tol/8 accuracy needs no further
    // optimality proof. Distance plus the realization error bounds the distance to a model point.
    const auto& geometry = state.Geometry();
    const auto point = geometry.Realize(binding);
    const long double distance = std::hypot(static_cast<long double>(query.x) - point.x,
                                            static_cast<long double>(query.y) - point.y,
                                            static_cast<long double>(query.z) - point.z);
    return std::nextafter(double(distance + geometry.ErrorBound(binding, point)), INFINITY);
  }

  bool IsCADFacet(Id facet) const {
    if (!cad || state.Geometry().Reference().Affine().count(facet)) return false;
    const auto it = cad->attachment.facet_to_cad_face.find(facet);
    return it != cad->attachment.facet_to_cad_face.end() && it->second >= 0;
  }

  SU2NativeCAD::CADEntityAssociation CADHintForPoint(const BoundaryPoint& bp, Id fallback_facet) const {
    if (SU2NativeGeometry::IsCADBinding(bp.binding)) {
      SU2NativeCAD::CADEntityAssociation a;
      a.dim = uint8_t(bp.binding.dimension);
      a.entity_id = int(bp.binding.feature);
      a.u = bp.binding.u;
      a.v = bp.binding.v;
      a.in_trim = true;
      return a;
    }
    if (cad) {
      const auto vit = cad->attachment.vertex_associations.find(bp.node.id);
      if (vit != cad->attachment.vertex_associations.end() && vit->second.Valid()) return vit->second;
      const auto fit = cad->attachment.facet_to_cad_face.find(fallback_facet);
      if (fit != cad->attachment.facet_to_cad_face.end() && fit->second >= 0) {
        SU2NativeCAD::CADEntityAssociation a;
        a.dim = 2;
        a.entity_id = fit->second;
        a.in_trim = true;
        return a;
      }
    }
    return {};
  }

  std::vector<int> SheetNeighbors(Id facet, int primary, Point query) const {
    if (cad->owners.empty()) return {};
    const auto owner = state.Entity(facet);
    auto faces = cad->attachment.model->SmoothAdjacentFaces(primary, query);
    faces.erase(std::remove_if(faces.begin(), faces.end(), [&](int face) {
      return face == primary || !cad->owners.count({face, owner});
    }), faces.end());
    return faces;
  }

  // A persistent UV is a seed. Across a smooth seam it can converge to a distant local minimum.
  SU2NativeCAD::CADProjection SheetFoot(Id facet, Point query, double limit, const Point* oriented,
                                       size_t* projections = nullptr) const {
    const auto& model = *cad->attachment.model;
    const int primary = cad->attachment.facet_to_cad_face.at(facet);
    SU2NativeCAD::CADProjection best;
    const auto consider = [&](int face) {
      if (projections) ++*projections;
      const auto p = model.ProjectOnSpecificFace(query, face, false, oriented != nullptr);
      if (!p.valid || !p.in_trim || !(p.distance <= limit) || (best.valid && p.distance >= best.distance)) return;
      if (oriented) {
        const double dot = oriented->x * p.normal.x + oriented->y * p.normal.y + oriented->z * p.normal.z;
        if (!(cad->face_normal_sign.at(face) * dot > 0.05)) return;
      }
      best = p;
    };
    consider(primary);
    const double tol = SU2Native3D::FaceTolerance(state.Geometry().Reference(), facet, state.GeometryTolerance());
    if (!best.valid || best.distance > SurfaceDistanceFactor * tol) {
      for (int face : SheetNeighbors(facet, primary, query))
        if (model.FaceInRange(query, face, best.valid ? best.distance : limit)) consider(face);
    }
    return best;
  }

  double SampleBound(Id facet, Point q, double tol, double max_d, double best, size_t* projections = nullptr) {
    const double limit = SurfaceDistanceFactor * tol;
    if (best <= limit) return best;
    CheckBudget();
    if (Add(budget.caller_bytes, 2 * sizeof(SU2NativeCAD::CADProjection)) > budget.maximum_bytes)
      throw std::length_error("CAD sample storage exhausted.");
    const auto foot = SheetFoot(facet, q, std::min(max_d, best), nullptr, projections);
    if (foot.valid) best = foot.distance;
    if (best <= limit) return best;
    // A distant surface foot can hide a nearer trim. Its point bounds distance only, never a normal or binding.
    const int primary = cad->attachment.facet_to_cad_face.at(facet);
    const auto& model = *cad->attachment.model;
    const auto radius = [&] { return std::min({max_d, tol, best}); };
    best = std::min(best, model.TrimDistance(q, primary, radius(), &budget));
    // The parent facet can span a smooth chart boundary even after its feature edge was split.
    if (best > limit) {
      for (int face : SheetNeighbors(facet, primary, q))
        if (model.FaceInRange(q, face, radius())) best = std::min(best, model.TrimDistance(q, face, radius(), &budget));
    }
    return best;
  }

  SurfaceSamples CADSamples(const SurfaceFace& face) {
    SurfaceSamples samples;
    const auto tri = Corners(face);
    const double tol = SU2Native3D::FaceTolerance(state.Geometry().Reference(), face.facet, state.GeometryTolerance());
    std::array<SU2NativeCAD::CADEntityAssociation, 3> hints;
    for (unsigned k = 0; k < 3; ++k) hints[k] = CADHintForPoint(tri[k], face.facet);
    const Point e1{tri[1].node.p.x - tri[0].node.p.x, tri[1].node.p.y - tri[0].node.p.y,
                   tri[1].node.p.z - tri[0].node.p.z};
    const Point e2{tri[2].node.p.x - tri[0].node.p.x, tri[2].node.p.y - tri[0].node.p.y,
                   tri[2].node.p.z - tri[0].node.p.z};
    Point tn{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
    const double tnl = std::hypot(tn.x, tn.y, tn.z);
    const Point* ref_n = nullptr;
    if (tnl > 1e-30 && std::isfinite(tnl)) {
      tn = {tn.x / tnl, tn.y / tnl, tn.z / tnl};
      ref_n = &tn;
    }
    const double l01 = WalkDistance(tri[0].node.p, tri[1].node.p);
    const double l12 = WalkDistance(tri[1].node.p, tri[2].node.p);
    const double l20 = WalkDistance(tri[2].node.p, tri[0].node.p);
    const double max_d = std::max(0.5 * std::max({l01, l12, l20}), 1.0);
    constexpr std::array<WalkWeights, 4> weights{
        {{1. / 3., 1. / 3., 1. / 3.}, {.5, .5, 0}, {0, .5, .5}, {.5, 0, .5}}};
    for (size_t i = 0; i < weights.size(); ++i) {
      Point q{};
      for (unsigned k = 0; k < 3; ++k) {
        q.x += weights[i][k] * tri[k].node.p.x;
        q.y += weights[i][k] * tri[k].node.p.y;
        q.z += weights[i][k] * tri[k].node.p.z;
      }
      // Build initial guess from active corners' persistent CAD associations (midpoint UV only as NextValueOfUV seed).
      SU2NativeCAD::CADEntityAssociation seed;
      bool same_face = true;
      int common_cf = -1;
      double su = 0.0, sv = 0.0, sw = 0.0;
      for (unsigned k = 0; k < 3; ++k) {
        if (weights[i][k] == 0.0) continue;
        if (hints[k].dim == 2 && hints[k].entity_id >= 0) {
          if (common_cf < 0) common_cf = hints[k].entity_id;
          else if (hints[k].entity_id != common_cf) same_face = false;
          su += weights[i][k] * hints[k].u;
          sv += weights[i][k] * hints[k].v;
          sw += weights[i][k];
        } else {
          same_face = false;
        }
      }
      if (same_face && common_cf >= 0 && sw > 0.0) {
        seed.dim = 2;
        seed.entity_id = common_cf;
        seed.u = su / sw;
        seed.v = sv / sw;
        seed.in_trim = true;
      } else {
        // Always prefer an active or corner dim-2 face seed (with persistent u, v for L0 NextValueOfUV)
        // over a dim-1/dim-0 feature seed so Samples avoids unnecessary global ValueOfUV scans.
        for (unsigned k = 0; k < 3; ++k) {
          if (weights[i][k] > 0.0 && hints[k].dim == 2 && hints[k].Valid()) {
            seed = hints[k];
            break;
          }
        }
        if (!seed.Valid()) {
          for (unsigned k = 0; k < 3; ++k) {
            if (hints[k].dim == 2 && hints[k].Valid()) {
              seed = hints[k];
              break;
            }
          }
        }
        if (!seed.Valid()) {
          for (unsigned k = 0; k < 3; ++k) {
            if (weights[i][k] > 0.0 && hints[k].Valid()) {
              seed = hints[k];
              break;
            }
          }
        }
      }
      SU2NativeCAD::CADProjection pr;
      std::string reason;
      const Point* sample_ref_n = (seed.dim == 2) ? nullptr : ref_n;
      const bool ok = seed.Valid() && cad->backend.ProjectFromCADHint(q, seed, max_d, sample_ref_n, pr, budget, reason);
      const double hint = ok ? pr.distance : std::numeric_limits<double>::infinity();
      samples.distances[i] = SampleBound(face.facet, q, tol, max_d, hint);
      if (!std::isfinite(samples.distances[i])) ++samples.unconverged;
    }
    return samples;
  }

  SurfacePlacement CADPlaceOnSheet(const std::array<Node, 2>& ends, const std::array<SurfaceFace, 2>& parents, Id id,
                                     double fraction = 0.5) {
    const auto a = ends[0].p, b = ends[1].p;
    const auto mix = [fraction](double x, double y) { return x + fraction * (y - x); };
    const Point query = fraction == 0.5 ? Midpoint(a, b) : Point{mix(a.x, b.x), mix(a.y, b.y), mix(a.z, b.z)};
    const auto refused = [](SurfaceRefusal reason, SurfaceWalk walk, std::string message = {}) {
      auto result = Refused(reason, std::move(message));
      result.walk = walk;
      return result;
    };
    try {
      const auto h0 = CADHintForPoint(At(ends[0].id), parents[0].facet);
      const auto h1 = CADHintForPoint(At(ends[1].id), parents[1].facet);
      SU2NativeCAD::CADEntityAssociation seed;
      if (h0.dim == 2 && h1.dim == 2 && h0.entity_id == h1.entity_id && h0.entity_id >= 0) {
        // Midpoint (u0+u1)/2, (v0+v1)/2 used strictly as initial guess to NextValueOfUV + FClass2d.
        seed.dim = 2;
        seed.entity_id = h0.entity_id;
        seed.u = fraction == 0.5 ? 0.5 * (h0.u + h1.u) : mix(h0.u, h1.u);
        seed.v = fraction == 0.5 ? 0.5 * (h0.v + h1.v) : mix(h0.v, h1.v);
        seed.in_trim = true;
      } else if (h0.dim == 2 && h0.Valid()) {
        seed = h0;
      } else if (h1.dim == 2 && h1.Valid()) {
        seed = h1;
      } else if (h0.Valid()) {
        seed = h0;
      } else if (h1.Valid()) {
        seed = h1;
      }
      if (!seed.Valid()) return refused(SurfaceRefusal::Walk, SurfaceWalk::NoStart);
      const auto tri0 = Corners(parents[0]);
      const Point e1{tri0[1].node.p.x - tri0[0].node.p.x, tri0[1].node.p.y - tri0[0].node.p.y,
                     tri0[1].node.p.z - tri0[0].node.p.z};
      const Point e2{tri0[2].node.p.x - tri0[0].node.p.x, tri0[2].node.p.y - tri0[0].node.p.y,
                     tri0[2].node.p.z - tri0[0].node.p.z};
      Point tn{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
      const double tnl = std::hypot(tn.x, tn.y, tn.z);
      const Point* ref_n = nullptr;
      if (tnl > 1e-30 && std::isfinite(tnl)) {
        tn = {tn.x / tnl, tn.y / tnl, tn.z / tnl};
        ref_n = &tn;
      }
      const double edge_len = WalkDistance(ends[0].p, ends[1].p);
      const double max_d = std::max(0.5 * edge_len, 1e-3);
      SU2NativeCAD::CADProjection pr;
      std::string reason;
      if (!cad->backend.ProjectFromCADHint(query, seed, max_d, ref_n, pr, budget, reason))
        return refused(SurfaceRefusal::Walk, SurfaceWalk::Far, reason);
      if (ref_n) {
        const auto candidate = SheetFoot(parents[0].facet, query, pr.distance, ref_n);
        if (candidate.valid && candidate.distance < pr.distance) pr = candidate;
      }
      // Guard against folding any of the 4 child triangles relative to its parent triangle normal.
      auto tri_normal = [](Point p0, Point p1, Point p2, Point& n_out) -> bool {
        const Point a{p1.x - p0.x, p1.y - p0.y, p1.z - p0.z};
        const Point b{p2.x - p0.x, p2.y - p0.y, p2.z - p0.z};
        const Point c{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
        const double l = std::hypot(c.x, c.y, c.z);
        if (!(l > 1e-30) || !std::isfinite(l)) return false;
        n_out = {c.x / l, c.y / l, c.z / l};
        return true;
      };
      for (size_t pi = 0; pi < 2; ++pi) {
        const auto tri_p = Corners(parents[pi]);
        Point p_opp{};
        bool found_opp = false;
        for (unsigned k = 0; k < 3; ++k) {
          if (tri_p[k].node.id != ends[0].id && tri_p[k].node.id != ends[1].id) {
            p_opp = tri_p[k].node.p;
            found_opp = true;
            break;
          }
        }
        if (!found_opp) continue;
        Point np{}, nc0{}, nc1{};
        if (!tri_normal(ends[0].p, ends[1].p, p_opp, np)) continue;
        if (!tri_normal(ends[0].p, pr.point, p_opp, nc0) ||
            !tri_normal(pr.point, ends[1].p, p_opp, nc1))
          return refused(SurfaceRefusal::Walk, SurfaceWalk::Far, "CAD placement degenerates child triangle.");
        const double dot0 = np.x * nc0.x + np.y * nc0.y + np.z * nc0.z;
        const double dot1 = np.x * nc1.x + np.y * nc1.y + np.z * nc1.z;
        // Guard against true child triangle folding/inversion without rejecting legitimate high-sagitta
        // curvature recovery on high-aspect-ratio parent triangles (where child normal tilts > 60 deg
        // toward the exact CAD surface while remaining strictly uninverted, dot > 0.05).
        if (dot0 <= 0.05 || dot1 <= 0.05)
          return refused(SurfaceRefusal::Walk, SurfaceWalk::Far, "CAD placement folds child triangle normal.");
      }
      const SurfaceBinding binding{Id(pr.face_id), SU2NativeGeometry::kCADBindingVersion, 2, pr.u, pr.v};
      SurfacePlacement result;
      result.point = {{id, pr.point}, binding};
      if (Duplicate(result.point)) return refused(SurfaceRefusal::Duplicate, SurfaceWalk::None);
      result.walk = SurfaceWalk::None;
      return result;
    } catch (const std::exception& e) {
      return refused(SurfaceRefusal::Walk, SurfaceWalk::Exception, e.what());
    }
  }

  SurfacePlacement PlaceOnSheet(const std::array<Node, 2>& ends, const std::array<SurfaceFace, 2>& parents, Id id) {
    if (IsCADFacet(parents[0].facet) && IsCADFacet(parents[1].facet)) return CADPlaceOnSheet(ends, parents, id);
    const auto& first = FaceKey(parents[0].v) < FaceKey(parents[1].v) ? parents[0] : parents[1];
    const auto corner = [&](Id vertex) { return std::find(first.v.begin(), first.v.end(), vertex) - first.v.begin(); };
    const auto query = Midpoint(ends[0].p, ends[1].p);
    const auto refused = [](SurfaceRefusal reason, SurfaceWalk walk, std::string message = {}) {
      auto result = Refused(reason, std::move(message));
      result.walk = walk;
      return result;
    };
    try {
      for (const auto& end : ends) {
        const auto& b = At(end.id).binding;
        if (!SU2NativeGeometry::IsAffinePlaneBinding(b)) continue;
        for (const auto& face : parents)
          if (!state.Geometry().Reference().Affine().count(face.facet) || state.Entity(face.facet) != state.Entity(b.feature))
            return refused(SurfaceRefusal::Protected, SurfaceWalk::None);
        SurfacePlacement result;
        result.point = state.ProjectAffinePoint(b.feature, {id, query});
        if (Duplicate(result.point)) return refused(SurfaceRefusal::Duplicate, SurfaceWalk::None);
        return result;
      }
      const auto hit = walker.Run(query, walker.EdgeStart(first, Corners(first), corner(ends[0].id),
                                                          corner(ends[1].id), query));
      if (hit.facet == UINT64_MAX) return refused(SurfaceRefusal::Walk, SurfaceWalk::NoStart);
      const auto binding = walker.Binding(hit);
      auto walk = SurfaceWalk::None;
      if (!hit.converged) {
        const double upper = ProjectorBound(query, binding);
        if (!std::isfinite(upper)) return refused(SurfaceRefusal::Walk, SurfaceWalk::Exception);
        if (upper > state.GeometryTolerance() / 8) return refused(SurfaceRefusal::Walk, SurfaceWalk::Far);
        walk = SurfaceWalk::Tolerance;
      }
      if (state.Geometry().MobilityDimension(binding, state.Mobility()) != 2)
        return refused(SurfaceRefusal::Protected, walk);
      SurfacePlacement result;
      result.point = {{id, state.Geometry().Realize(binding)}, binding};
      if (Duplicate(result.point)) return refused(SurfaceRefusal::Duplicate, walk);
      result.walk = walk;
      return result;
    } catch (const std::exception& e) {
      return refused(SurfaceRefusal::Walk, SurfaceWalk::Exception, e.what());
    }
  }

  std::shared_ptr<const PlanarReference> original;
  const SU2Native3D::BoundaryParameterState& state;
  Walker walker;
  AtlasBudget budget;
  size_t caller_bytes;
  BoundaryPoints created;
  std::set<Id> created_frozen_seam_points;
  std::set<SurfaceEdge> created_frozen_seam_edges;
  std::set<Id> cad_feature_points;
  std::set<Id> removed;
  BoundaryCoverage overlay;
  std::set<SurfaceEdge> erased;
  std::set<BoundaryState::Coordinate> coordinates;
  std::set<BoundaryState::Support> supports;
  size_t local_splits = 0, local_removals = 0;
  std::vector<Id> pending_points, pending_removed;
  std::vector<SurfaceEdge> pending_traces, pending_erased;
  // Undoes one journaled Accept; erase and resize never allocate.
  void Undo(const SurfaceTrialStep& step) noexcept {
    const auto found = created.find(step.id);
    if (found != created.end()) {
      if (step.support_inserted) supports.erase(BoundaryState::BindingKey(found->second));
      if (step.coordinate_inserted) coordinates.erase(Values(found->second.node.p));
      created.erase(found);
    }
    pending_points.resize(step.pending_points);
    pending_traces.resize(step.pending_traces);
    pending_erased.resize(step.pending_erased);
    local_splits = step.local_splits;
  }

  // Patch repair state (ZR1 2.7), allocated only when a patch step uses this geometry (ADAP_NATIVE_LOCAL_PATCH):
  // the open trial's undo journal, the open patch scope and the face-only skin edits. It is the LAST member, so
  // ResidentBytes can charge the legacy layout without it (ZR1-26: the default path keeps its modelled bytes).
  struct PatchState {
    bool trial = false, scope = false;
    std::vector<SurfaceTrialStep> journal;
    size_t skin_edits = 0;
  };
  struct CADState {
    SU2NativeGeometry::NativeCADGeometryBackend3D backend;
    const SU2NativeCAD::CADReferenceAttachment& attachment;
    // CAD-5D: per-CAD-face fluid-side orientation sign (+1 or -1; 0 = ambiguous -> refuse).
    std::vector<double> face_normal_sign;
    std::set<std::pair<int, BoundaryState::EntityKey>> owners;
    explicit CADState(const SU2Native3D::BoundaryParameterState& s)
        : backend(s.CADAttachment(), s.Authority(), s.Mobility()), attachment(*s.CADAttachment()) {
      if (!attachment.model) return;
      const auto& model = *attachment.model;
      const size_t nf = model.NumFaces();
      face_normal_sign.assign(nf, 0.0);
      if (s.Mobility().identity)
        for (const auto& [facet, face] : attachment.facet_to_cad_face)
          if (face >= 0 && !s.Geometry().Reference().Affine().count(facet)) owners.emplace(face, s.Entity(facet));
      std::vector<int> pos_votes(nf, 0), neg_votes(nf, 0), seen(nf, 0);
      for (const auto& entry : s.Surface()) {
        const auto& sf = entry.second;
        const auto fit = attachment.facet_to_cad_face.find(sf.facet);
        if (fit == attachment.facet_to_cad_face.end() || fit->second < 0 || size_t(fit->second) >= nf) continue;
        const int fid = fit->second;
        if (seen[size_t(fid)] >= 64) continue;
        const auto* bp0 = s.Find(sf.v[0]);
        const auto* bp1 = s.Find(sf.v[1]);
        const auto* bp2 = s.Find(sf.v[2]);
        if (!bp0 || !bp1 || !bp2) continue;
        const Point p0 = bp0->node.p, p1 = bp1->node.p, p2 = bp2->node.p;
        const Point a{p1.x - p0.x, p1.y - p0.y, p1.z - p0.z};
        const Point b{p2.x - p0.x, p2.y - p0.y, p2.z - p0.z};
        Point nt{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
        const double nl = std::hypot(nt.x, nt.y, nt.z);
        if (!(nl > 1e-30) || !std::isfinite(nl)) continue;
        nt = {nt.x / nl, nt.y / nl, nt.z / nl};
        const Point cen{(p0.x + p1.x + p2.x) / 3.0, (p0.y + p1.y + p2.y) / 3.0, (p0.z + p1.z + p2.z) / 3.0};
        const auto pr = model.ProjectOnSpecificFace(cen, fid, false, /*need_normal=*/true);
        if (!pr.valid || !pr.in_trim) continue;
        const double d = nt.x * pr.normal.x + nt.y * pr.normal.y + nt.z * pr.normal.z;
        if (d > 0.25) {
          ++pos_votes[size_t(fid)];
          ++seen[size_t(fid)];
        } else if (d < -0.25) {
          ++neg_votes[size_t(fid)];
          ++seen[size_t(fid)];
        }
      }
      for (size_t fid = 0; fid < nf; ++fid) {
        if (pos_votes[fid] + neg_votes[fid] > 0)
          face_normal_sign[fid] = (pos_votes[fid] >= neg_votes[fid]) ? 1.0 : -1.0;
      }
    }
  };
  std::unique_ptr<PatchState> patch;
  std::unique_ptr<CADState> cad;
  PatchState& Patching() {
    if (!patch) patch = std::make_unique<PatchState>();
    return *patch;
  }
  bool Trial() const { return patch && patch->trial; }
};

/*! Charges one patch's live bytes to the geometry's own caller bytes (ZR1 2.4). The live core arrays are part of
 *  those bytes while the scope is open, so the certificate event does not add them again. */
class StateSurfaceGeometry::PatchScope final : public SurfacePatchScope {
 public:
  PatchScope(Impl& geometry, size_t live)
      : geometry_(geometry), event_(SU2Native3D::geometry_certificates::active),
        caller_(geometry.caller_bytes), budget_caller_(geometry.budget.caller_bytes),
        live_extra_(event_ ? event_->core_live_extra : 0), view_bound_(SU2Native3D::patch_view_bound) {
    if (geometry.Patching().scope) throw std::logic_error("Native local surface patch scope is already open.");
    geometry.Patching().scope = true;
    SU2Native3D::patch_view_bound = true;
    geometry.caller_bytes = Add(caller_, live);
    if (event_) event_->core_live_extra = 0;
    try {
      geometry.BeginQuery();
    } catch (...) {
      Restore();  // BeginQuery writes budget.caller_bytes before its ceiling check.
      throw;
    }
  }
  ~PatchScope() override { Restore(); }
  PatchScope(const PatchScope&) = delete;
  PatchScope& operator=(const PatchScope&) = delete;

 private:
  // Plain assignments only: the next normal query re-runs the deadline and ceiling checks.
  void Restore() noexcept {
    geometry_.caller_bytes = caller_;
    geometry_.budget.caller_bytes = budget_caller_;
    if (event_) event_->core_live_extra = live_extra_;
    geometry_.Patching().scope = false;
    SU2Native3D::patch_view_bound = view_bound_;
  }

  Impl& geometry_;
  SU2Native3D::geometry_certificates::Event* event_;
  size_t caller_, budget_caller_, live_extra_;
  bool view_bound_;
};

StateSurfaceGeometry::StateSurfaceGeometry(std::shared_ptr<const PlanarReference> reference, AtlasBudget budget)
    : impl_(new Impl(std::move(reference), std::move(budget))) {
  impl_->BeginQuery();
}

StateSurfaceGeometry::~StateSurfaceGeometry() = default;

double StateSurfaceGeometry::Tolerance() const { return impl_->state.GeometryTolerance(); }
double StateSurfaceGeometry::Tolerance(Id facet) const {
  return SU2Native3D::FaceTolerance(impl_->state.Geometry().Reference(), facet, Tolerance());
}
bool StateSurfaceGeometry::Feature(const SurfaceEdge& edge) const { return FindTrace(edge) != nullptr; }
const BoundaryPoint* StateSurfaceGeometry::Find(Id id) const { return impl_->Find(id); }
const EdgeTrace* StateSurfaceGeometry::FindTrace(const SurfaceEdge& edge) const { return impl_->Trace(edge); }
const SU2Native3D::BoundaryParameterState& StateSurfaceGeometry::State() const { return impl_->state; }
size_t StateSurfaceGeometry::ResidentBytes() const { return Add(sizeof(*this), impl_->ResidentBytes()); }
size_t StateSurfaceGeometry::PeakBytes() const { return impl_->budget.peak_bytes; }
size_t StateSurfaceGeometry::Splits() const { return impl_->local_splits; }
size_t StateSurfaceGeometry::Removals() const { return impl_->local_removals; }

void StateSurfaceGeometry::SetCallerBytes(size_t caller) {
  impl_->caller_bytes = caller;
  impl_->BeginQuery();
}

SurfaceSamples StateSurfaceGeometry::Samples(const SurfaceFace& face) {
  Scope timing(Operation::GeometryBound);
  impl_->budget.CheckTime();
  if (impl_->IsCADFacet(face.facet)) return impl_->CADSamples(face);
  const auto hits = impl_->walker.Samples(face, impl_->Corners(face));
  SurfaceSamples samples;
  for (size_t k = 0; k < hits.size(); ++k) {
    samples.distances[k] = hits[k].distance;
    samples.unconverged += !hits[k].converged;
  }
  return samples;
}

std::optional<double> StateSurfaceGeometry::Chord(const std::array<Node, 2>& ends) {
  Scope timing(Operation::GeometryBound);
  impl_->BeginQuery();
  const QueryPeak query_peak(impl_->budget);
  const auto edge = EdgeKey(ends[0].id, ends[1].id);
  const auto* trace = impl_->Trace(edge);
  if (!trace) return std::nullopt;
  std::array<SurfaceFace, 2> parents{};
  const std::array<SurfaceFace, 2>* parents_ptr = nullptr;
  if (impl_->cad) {
    const auto inc = impl_->state.IncidentFaces(edge);
    if (inc[0] && inc[1]) {
      parents = {*inc[0], *inc[1]};
      parents_ptr = &parents;
    }
  }
  BoundaryPoint middle;
  std::string reason;
  if (!impl_->Propose(ends, *trace, 0, middle, reason, nullptr, parents_ptr)) return std::nullopt;
  return WalkDistance(Midpoint(ends[0].p, ends[1].p), middle.node.p);
}

SurfacePlacement StateSurfaceGeometry::Place(const std::array<Node, 2>& ends,
                                               const std::array<SurfaceFace, 2>& parents, Id id) {
  Scope timing(Operation::GeometryBound);
  const auto edge = EdgeKey(ends[0].id, ends[1].id);
  impl_->BeginQuery();
  const QueryPeak query_peak(impl_->budget);
  const auto* trace = impl_->Trace(edge);
  const auto& state = impl_->state;
  std::optional<SU2NativeGeometry::SeamInterval> split;
  if (SU2NativeGeometry::MixedRoleClasses(state.Mobility()) && state.MixedSeamFaces(parents[0].facet, parents[1].facet)) {
    const auto& bp0 = impl_->At(edge[0]);
    const auto& bp1 = impl_->At(edge[1]);
    // CAD-7C.5: Resolve canonical CAD curve interval first (works for all 6 mapped/CAD endpoint combinations!).
    if (impl_->cad && impl_->cad->attachment.model) {
      split = state.ResolveCADCurveInterval(bp0, bp1, parents[0].facet, parents[1].facet);
    }
    if (!split && !SU2NativeGeometry::IsDirectSurfaceBinding(bp0.binding) &&
        !SU2NativeGeometry::IsDirectSurfaceBinding(bp1.binding)) {
      split = state.Geometry().FrozenSeamInterval(bp0.binding, bp1.binding, state.Mobility());
    }
    const auto has_edge = [&](const SurfaceFace& face) {
      return std::find(face.v.begin(), face.v.end(), edge[0]) != face.v.end() &&
             std::find(face.v.begin(), face.v.end(), edge[1]) != face.v.end();
    };
    if (!split || !trace || !has_edge(parents[0]) || !has_edge(parents[1])) {
      SU2NativeGeometry::CountFrozenSeamRefusal();
      return Refused(SurfaceRefusal::Feature, SU2NativeGeometry::FrozenSeamChanged);
    }
  }
  auto placement = trace ? impl_->PlaceOnFeature(ends, parents, id, *trace, split ? &*split : nullptr)
                         : impl_->PlaceOnSheet(ends, parents, id);
  if (!split && placement.Accepted() && !SU2NativeGeometry::IsDirectSurfaceBinding(placement.point.binding) &&
      state.Geometry().FrozenSeamPoint(placement.point.binding, state.Mobility())) {
    SU2NativeGeometry::CountFrozenSeamRefusal();
    return Refused(SurfaceRefusal::Feature, SU2NativeGeometry::FrozenSeamChanged);
  }
  return placement;
}

SurfacePlacement StateSurfaceGeometry::PlaceOnChord(const std::array<Node, 2>& ends,
                                                      const std::array<SurfaceFace, 2>& parents, Id id, double fraction) {
  if (fraction == 0.5) return Place(ends, parents, id);
  const auto edge = EdgeKey(ends[0].id, ends[1].id);
  if (!(fraction > 0. && fraction < 1.) || Feature(edge) || FrozenSeamEdge(edge) || impl_->Trace(edge) ||
      !impl_->IsCADFacet(parents[0].facet) || !impl_->IsCADFacet(parents[1].facet) ||
      impl_->state.Entity(parents[0].facet) != impl_->state.Entity(parents[1].facet))
    return Refused(SurfaceRefusal::Protected);
  Scope timing(Operation::GeometryBound);
  impl_->BeginQuery();
  const QueryPeak query_peak(impl_->budget);
  return impl_->CADPlaceOnSheet(ends, parents, id, fraction);
}

bool StateSurfaceGeometry::FrozenSeamPoint(Id id) const {
  const auto& state = impl_->state;
  if (!SU2NativeGeometry::MixedRoleClasses(state.Mobility())) return false;
  if (impl_->created_frozen_seam_points.count(id)) return true;
  const auto& b = impl_->At(id).binding;
  if (!SU2NativeGeometry::IsDirectSurfaceBinding(b)) return state.Geometry().FrozenSeamPoint(b, state.Mobility());
  return state.FrozenSeamPoint(id);
}

bool StateSurfaceGeometry::FrozenSeamEdge(const SurfaceEdge& edge) const {
  const auto& state = impl_->state;
  if (!SU2NativeGeometry::MixedRoleClasses(state.Mobility())) return false;
  if (impl_->created_frozen_seam_edges.count(edge) || state.FrozenSeamEdge(edge)) return true;
  const auto& b0 = impl_->At(edge[0]).binding;
  const auto& b1 = impl_->At(edge[1]).binding;
  return !SU2NativeGeometry::IsDirectSurfaceBinding(b0) && !SU2NativeGeometry::IsDirectSurfaceBinding(b1) &&
         state.Geometry().FrozenSeamEdge(b0, b1, state.Mobility());
}

bool StateSurfaceGeometry::OnEntity(const SurfaceFace& face, const BoundaryPoint& middle) {
  return impl_->state.ContainsEntityFace(face.facet, impl_->Corners(face, &middle));
}

void StateSurfaceGeometry::Accept(SurfacePlacement&& placement) {
  auto& geometry = *impl_;
  const Id id = placement.point.node.id;
  // In a trial (ZR1 2.7) the undo step is recorded before the publication mutates anything.
  SurfaceTrialStep step;
  const bool trial = geometry.Trial();
  if (trial) {
    // A patch point has no parent edge (ZR1 2.6 step 10), so its undo needs no trace state.
    if (placement.parent) throw std::logic_error("Native local surface trial cannot accept a feature split.");
    step.id = id;
    step.support_inserted = !geometry.supports.count(BoundaryState::BindingKey(placement.point));
    step.coordinate_inserted = !geometry.coordinates.count(Values(placement.point.node.p));
    step.pending_points = geometry.pending_points.size();
    step.pending_traces = geometry.pending_traces.size();
    step.pending_erased = geometry.pending_erased.size();
    step.local_splits = geometry.local_splits;
  }
  if (!placement.Accepted() || geometry.removed.count(id) || geometry.Duplicate(placement.point) ||
      !geometry.created.emplace(id, placement.point).second)
    throw std::invalid_argument("Native local surface attempted a duplicate or refused publication.");
  if (placement.parent && FrozenSeamEdge(*placement.parent)) {
    geometry.created_frozen_seam_points.insert(id);
    geometry.created_frozen_seam_edges.insert(EdgeKey((*placement.parent)[0], id));
    geometry.created_frozen_seam_edges.insert(EdgeKey((*placement.parent)[1], id));
  }
  if (trial) geometry.Patching().journal.push_back(step);  // capacity reserved by ReserveTrial: no reallocation
  geometry.AddKeys(placement.point);
  ++geometry.local_splits;
  geometry.pending_points.push_back(placement.point.node.id);
  if (placement.parent) {
    if (SU2NativeGeometry::IsCADBinding(placement.point.binding) && placement.point.binding.dimension == 2)
      geometry.cad_feature_points.insert(id);
    geometry.erased.insert(*placement.parent);
    geometry.pending_erased.push_back(*placement.parent);
    geometry.overlay.traces.erase(*placement.parent);
    for (const auto& child : placement.children) geometry.pending_traces.push_back(child.first);
    geometry.overlay.traces.merge(placement.children);
    if (!placement.children.empty()) throw std::invalid_argument("Native local surface child trace already exists.");
  }
}

unsigned StateSurfaceGeometry::Dimension(Id id) const {
  if (impl_->cad_feature_points.count(id)) return 1;
  const auto& b = impl_->At(id).binding;
  if (SU2NativeGeometry::IsDirectSurfaceBinding(b)) return b.dimension;
  return impl_->state.Geometry().MobilityDimension(b, impl_->state.Mobility());
}

void StateSurfaceGeometry::Remove(Id id) {
  auto& g = *impl_;
  if (g.Trial()) throw std::logic_error("Native local surface trial cannot remove a point.");
  if (g.removed.count(id))
    throw std::invalid_argument("Native local surface point was already removed.");
  const auto created = g.created.find(id);
  if (created == g.created.end() && !g.state.Find(id))
    throw std::invalid_argument("Native local surface removed point has no persistent association.");
  if (FrozenSeamPoint(id)) SU2NativeGeometry::RejectFrozenSeam();
  const auto pending = std::find(g.pending_points.begin(), g.pending_points.end(), id);
  if (pending != g.pending_points.end()) {
    const auto& point = g.created.at(id);
    g.supports.erase(BoundaryState::BindingKey(point));
    g.coordinates.erase(Values(point.node.p));
    g.pending_points.erase(pending);
  } else {
    g.pending_removed.push_back(id);
  }
  if (created != g.created.end()) g.created.erase(created);
  g.removed.insert(id);
  ++g.local_removals;
}

std::unique_ptr<SurfacePatchScope> StateSurfaceGeometry::OpenPatchScope(size_t live) {
  return std::make_unique<PatchScope>(*impl_, live);
}

std::unique_ptr<PlanarReference> StateSurfaceGeometry::PatchParameters(const Patch& patch) {
  // The private context stands on the geometry's own reservation (work ledger and deadline) and on the patch scope.
  if (!impl_->patch || !impl_->patch->scope) throw std::logic_error("Native local surface patch parameters need an open patch scope.");
  impl_->BeginQuery();
  return impl_->original->PrivateParameters(patch, &impl_->budget);
}

void StateSurfaceGeometry::ReserveTrial(size_t points) {
  auto& g = *impl_;
  auto& journal = g.Patching().journal;
  journal.reserve(Add(journal.size(), points));
  g.pending_points.reserve(Add(g.pending_points.size(), points));
  g.pending_traces.reserve(Add(g.pending_traces.size(), points));
  g.pending_erased.reserve(Add(g.pending_erased.size(), points));
}

void StateSurfaceGeometry::BeginTrial() {
  auto& state = impl_->Patching();
  if (state.trial) throw std::logic_error("Native local surface trial is already open.");
  state.journal.clear();
  state.trial = true;
}

void StateSurfaceGeometry::EndTrial(bool keep) {
  auto& g = *impl_;
  if (!g.Trial()) throw std::logic_error("Native local surface trial is not open.");
  auto& state = *g.patch;
  if (!keep)
    for (auto step = state.journal.rbegin(); step != state.journal.rend(); ++step) g.Undo(*step);
  state.journal.clear();
  state.trial = false;
}

void StateSurfaceGeometry::MarkSkinChanged() { ++impl_->Patching().skin_edits; }
bool StateSurfaceGeometry::HasCAD() const { return impl_->cad && impl_->cad->attachment.model != nullptr; }
int StateSurfaceGeometry::CADFaceForFacet(Id facet) const {
  if (!impl_->cad || !impl_->cad->attachment.model) return -1;
  if (impl_->state.Geometry().Reference().Affine().count(facet)) return -1;
  const auto it = impl_->cad->attachment.facet_to_cad_face.find(facet);
  return (it != impl_->cad->attachment.facet_to_cad_face.end()) ? it->second : -1;
}
double StateSurfaceGeometry::CADWallDistance(Id facet, Point query, size_t* projections) const {
  if (!impl_->IsCADFacet(facet)) return std::numeric_limits<double>::infinity();
  const auto inf = std::numeric_limits<double>::infinity();
  return impl_->SampleBound(facet, query, Tolerance(facet), inf, inf, projections);
}

double StateSurfaceGeometry::CADRimDistance(int face, Point query, double limit) const {
  if (!impl_->cad || !impl_->cad->attachment.model) return std::numeric_limits<double>::infinity();
  impl_->CheckBudget();
  return impl_->cad->attachment.model->TrimDistance(query, face, limit, &impl_->budget);
}

std::vector<int> StateSurfaceGeometry::CADPatchFaces(Id facet) const {
  if (!impl_->cad || impl_->cad->attachment.patch_pairs.empty()) return {};
  const int fid = CADFaceForFacet(facet);
  const auto owner = impl_->state.Entity(facet);
  std::vector<int> charts;
  for (const auto& pair : impl_->cad->attachment.patch_pairs) {
    if (fid != pair.a && fid != pair.b) continue;
    if (impl_->state.Entity(pair.facet_a) != owner || impl_->state.Entity(pair.facet_b) != owner ||
        !(pair.resolution <= Tolerance(facet) / 8) ||
        CADFaceNormalSign(pair.a) * CADFaceNormalSign(pair.b) != pair.relative_sign) continue;
    charts.push_back(fid == pair.a ? pair.b : pair.a);
  }
  return charts;
}

double StateSurfaceGeometry::CADFaceNormalSign(int cad_face) const {
  if (!impl_->cad || cad_face < 0 || size_t(cad_face) >= impl_->cad->face_normal_sign.size()) return 0.0;
  return impl_->cad->face_normal_sign[size_t(cad_face)];
}
bool StateSurfaceGeometry::CADProjectOnFace(Point query, int cad_face, Point& out_p, double& out_u, double& out_v,
                                            double& out_dist, Point* out_normal, bool& out_in_trim) const {
  if (!impl_->cad || !impl_->cad->attachment.model || cad_face < 0) return false;
  const auto pr = impl_->cad->attachment.model->ProjectOnSpecificFace(query, cad_face, false, out_normal != nullptr);
  if (!pr.valid) return false;
  out_p = pr.point;
  out_u = pr.u;
  out_v = pr.v;
  out_dist = pr.distance;
  out_in_trim = pr.in_trim;
  if (out_normal) *out_normal = pr.normal;
  return true;
}
bool StateSurfaceGeometry::CADEvaluateFace(int cad_face, double u, double v, Point& out_p, Point* out_normal,
                                           bool& out_in_trim) const {
  if (!impl_->cad || !impl_->cad->attachment.model || cad_face < 0) return false;
  const auto pr = impl_->cad->attachment.model->EvaluateFace(cad_face, u, v, false, out_normal != nullptr);
  if (!pr.valid) return false;
  out_p = pr.point;
  out_in_trim = pr.in_trim;
  if (out_normal) *out_normal = pr.normal;
  return true;
}
bool StateSurfaceGeometry::CADFacePeriodicity(int cad_face, bool& u_periodic, double& u_period, bool& v_periodic,
                                              double& v_period) const {
  if (!impl_->cad || !impl_->cad->attachment.model || cad_face < 0) return false;
  return impl_->cad->attachment.model->FacePeriodicity(cad_face, u_periodic, u_period, v_periodic, v_period);
}
bool StateSurfaceGeometry::CADVertexUV(Id vertex_id, int cad_face, double& out_u, double& out_v) const {
  if (!impl_->cad || cad_face < 0) return false;
  // 1. Check live BoundaryPoint (including newly created CAD vertices from this pass)
  if (const auto* bp = Find(vertex_id)) {
    if (SU2NativeGeometry::IsCADBinding(bp->binding) && bp->binding.dimension == 2 &&
        int(bp->binding.feature) == cad_face && std::isfinite(bp->binding.u) && std::isfinite(bp->binding.v)) {
      out_u = bp->binding.u;
      out_v = bp->binding.v;
      return true;
    }
  }
  // 2. Check immutable persistent vertex_associations on the CAD attachment
  const auto vit = impl_->cad->attachment.vertex_associations.find(vertex_id);
  if (vit != impl_->cad->attachment.vertex_associations.end() && vit->second.Valid() && vit->second.dim == 2 &&
      vit->second.entity_id == cad_face && vit->second.in_trim && std::isfinite(vit->second.u) &&
      std::isfinite(vit->second.v)) {
    out_u = vit->second.u;
    out_v = vit->second.v;
    return true;
  }
  return false;
}
size_t StateSurfaceGeometry::SkinEdits() const { return impl_->patch ? impl_->patch->skin_edits : 0; }
std::array<size_t, 4> StateSurfaceGeometry::PendingCounts() const {
  const auto& g = *impl_;
  return {g.pending_points.size(), g.pending_removed.size(), g.pending_traces.size(), g.pending_erased.size()};
}

bool StateSurfaceGeometry::OnEntityFace(const SurfaceFace& face) const {
  return impl_->state.ContainsEntityFace(face.facet, impl_->Corners(face));
}

bool StateSurfaceGeometry::WithinTolerance(const SurfaceFace& face) {
  Scope timing(Operation::GeometryBound);
  impl_->BeginQuery();
  const QueryPeak query_peak(impl_->budget);
  auto& state = impl_->state;
  // Support selection depends on the first vertex. Match the rebuilt census inputs.
  // Admission can change its traversal, so the rebuilt proof remains the gate.
  const auto facet = state.Geometry().Canonical(face.facet);
  const auto corners = impl_->Corners({FaceOrder(face.v), facet});
  std::array<SurfaceBinding, 3> bindings;
  std::array<Point, 3> points;
  for (size_t k = 0; k < corners.size(); ++k) {
    bindings[k] = corners[k].binding;
    points[k] = corners[k].node.p;
  }
  const auto bound = state.EntityFaceError(facet, bindings, points, &impl_->budget,
                                         SU2NativeGeometry::SurfaceQueryNeed::Classify().ForMarker());
  impl_->CheckBudget();
  const auto allowed = Tolerance(facet);
  namespace cert = SU2Native3D::geometry_certificates;
  if (auto* event = cert::active; event && event->SameStage(state) && cert::Qualified(bound, allowed)) {
    Scope staging(Operation::Topology);
    const auto live = Add(impl_->budget.caller_bytes, event->core_live_extra);
    event->Push(event->core, {cert::FaceKey(state, facet, bindings, points), cert::Origin::StepC}, live,
                impl_->budget.maximum_bytes);
    // Design F1: keep the bound with its exact query (vertex order of this call) for the final reverse proof.
    if (auto* held = cert::held_bounds)
      held->Add(cert::MakeBoundQuery(state, facet, bindings, points), bound,
                Add(live, transfer_memory::Bytes(event->core)), impl_->budget.maximum_bytes);
  }
  return bound <= allowed;
}

void StateSurfaceGeometry::Exchange(World& world, MemoryBudget& budget, size_t caller) {
  if (world.size == 1) return;
  auto& g = *impl_;
  const auto baseline = Add(caller, ResidentBytes());
  std::vector<CreatedRecord> local_points;
  std::vector<RemovedRecord> local_removed;
  std::vector<ErasedRecord> local_erased;
  std::vector<AtlasPage> local_pages;
  budget.Require(world, Add(baseline, Mul(2, SU2Native3D::BoundaryCoverageBytes(g.overlay)),
                            Mul(g.pending_points.size(), sizeof(CreatedRecord)),
                            Mul(g.pending_removed.size(), sizeof(RemovedRecord)),
                            Mul(g.pending_erased.size(), sizeof(ErasedRecord))),
                 "Native local surface overlay send preparation exceeds working-storage admission.");
  LocalStep(world, [&] {
    local_points.reserve(g.pending_points.size());
    for (Id id : g.pending_points) local_points.push_back({g.created.at(id), static_cast<uint64_t>(world.rank)});
    local_removed.reserve(g.pending_removed.size());
    for (Id id : g.pending_removed) local_removed.push_back({id, static_cast<uint64_t>(world.rank)});
    local_erased.reserve(g.pending_erased.size());
    for (const auto& edge : g.pending_erased) local_erased.push_back({edge});
    BoundaryCoverage recent;
    // An edge created and split again in one pass is already absent from the outgoing live traces.
    for (const auto& edge : g.pending_traces)
      if (const auto* trace = g.Trace(edge)) recent.traces.emplace(edge, *trace);
    const auto live = Add(baseline, transfer_memory::Bytes(local_points), transfer_memory::Bytes(local_removed),
                          transfer_memory::Bytes(local_erased), SU2Native3D::BoundaryCoverageBytes(recent));
    const auto encoded = recent.traces.empty() ? 0 : SU2Native3D::BoundaryAtlasBytes(recent, {});
    const auto peak = Add(live, Mul(4, encoded));
    if (peak == SIZE_MAX || peak > budget.ceiling)
      throw std::length_error("Native local surface trace packing exceeds working-storage admission.");
    budget.maximum_bytes = std::max(budget.maximum_bytes, peak);
    local_pages = EncodePages(recent, g.state, world.rank, budget.ceiling, live);
  });
  const auto send_live = Add(baseline, transfer_memory::Bytes(local_points), transfer_memory::Bytes(local_removed),
                             transfer_memory::Bytes(local_erased), transfer_memory::Bytes(local_pages));
  auto points = SendEverywhere(world, local_points, budget, send_live);
  const auto points_live = Add(send_live, transfer_memory::Bytes(points));
  auto removed = SendEverywhere(world, local_removed, budget, points_live);
  const auto removals_live = Add(points_live, transfer_memory::Bytes(removed));
  auto erased = SendEverywhere(world, local_erased, budget, removals_live);
  const auto lists = Add(removals_live, transfer_memory::Bytes(erased));
  auto pages = SendEverywhere(world, local_pages, budget, lists);
  const auto decode_base = Add(lists, transfer_memory::Bytes(pages));
  const auto merge_bound = Add(decode_base, Mul(4, transfer_memory::Bytes(pages)),
                               Mul(points.size(), 512), Mul(removed.size(), sizeof(Id) + 4 * sizeof(void*)),
                               Mul(erased.size(), 128));
  budget.Require(world, merge_bound, "Native local surface overlay merge exceeds working-storage admission.");

  LocalStep(world, [&] {
    BoundaryCoverage incoming;
    std::set<SurfaceEdge> own_traces;
    DecodePages(pages, g.state, world.size, budget.ceiling, merge_bound,
                [&](uint64_t source, BoundaryCoverage&& decoded) {
      for (const auto& row : decoded.traces)
        if (source == static_cast<uint64_t>(world.rank)) own_traces.insert(row.first);
      incoming.traces.merge(decoded.traces);
      if (!decoded.traces.empty()) throw std::invalid_argument("Duplicate native local surface child edge from workers.");
    });

    std::sort(points.begin(), points.end(), [](const auto& a, const auto& b) { return a.point.node.id < b.point.node.id; });
    for (size_t i = 0; i < points.size(); ++i) {
      const auto& row = points[i];
      const auto id = row.point.node.id;
      if (i && points[i - 1].point.node.id == id)
        throw std::invalid_argument("Duplicate native local surface point id from workers.");
      if (g.removed.count(id))
        throw std::invalid_argument("Removed native local surface point id from workers.");
      if (row.source >= static_cast<uint64_t>(world.size))
        throw std::invalid_argument("Invalid native local surface point source.");
      if (row.source == static_cast<uint64_t>(world.rank)) {
        const auto& previous = g.created.at(id);
        if (!SamePosition(previous.node.p, row.point.node.p) || BoundaryState::BindingKey(previous) != BoundaryState::BindingKey(row.point) ||
            previous.binding.version != row.point.binding.version)
          throw std::invalid_argument("Native local surface point changed on its round trip.");
      } else {
        if (g.Find(id) || g.Duplicate(row.point) || !g.created.emplace(id, row.point).second)
          throw std::invalid_argument("Duplicate native local surface point association from workers.");
        g.AddKeys(row.point);
      }
    }

    for (const auto& row : removed) {
      if (row.source >= static_cast<uint64_t>(world.size))
        throw std::invalid_argument("Invalid native local surface removal source.");
      if (row.source == static_cast<uint64_t>(world.rank)) continue;
      if (!g.Find(row.id))
        throw std::invalid_argument("Duplicate or unknown native local surface removal from workers.");
      if (FrozenSeamPoint(row.id)) SU2NativeGeometry::RejectFrozenSeam();
      g.created.erase(row.id);
      g.removed.insert(row.id);
    }

    for (const auto& edge : own_traces) incoming.traces.erase(edge);
    for (const auto& tr : incoming.traces) {
      for (Id vid : tr.first) {
        const auto* bp = g.Find(vid);
        if (bp && SU2NativeGeometry::IsCADBinding(bp->binding) && bp->binding.dimension == 2)
          g.cad_feature_points.insert(vid);
      }
    }
    g.overlay.traces.merge(incoming.traces);
    if (!incoming.traces.empty()) throw std::invalid_argument("Native local surface child edge was already stored.");
    for (const auto& row : erased) {
      g.erased.insert(row.edge);
      g.overlay.traces.erase(row.edge);
    }
    g.pending_points.clear();
    g.pending_removed.clear();
    g.pending_traces.clear();
    g.pending_erased.clear();
  });
}

SurfaceEdits StateSurfaceGeometry::GatherEdits(const std::vector<SurfaceFace>& faces) const {
  SurfaceEdits edits;
  edits.faces = faces;
  std::set<SurfaceFaceKey> seen;
  for (const auto& face : faces) {
    if (!seen.insert(FaceKey(face.v)).second) throw std::invalid_argument("Duplicate gathered native surface face.");
    for (unsigned k = 0; k < 3; ++k) {
      edits.points.try_emplace(face.v[k], impl_->At(face.v[k]));
      const auto edge = EdgeKey(face.v[k], face.v[(k + 1) % 3]);
      const auto* trace = impl_->Trace(edge);
      if (trace) edits.coverage.traces.try_emplace(edge, *trace);
    }
  }
  for (const auto& entry : impl_->created)
    if (!edits.points.count(entry.first)) throw std::invalid_argument("New native surface point has no gathered face.");
  return edits;
}

size_t SurfaceAtlasIntegerBits() {
  constexpr size_t scratch = size_t{16} << 20;
  size_t low = 0, high = scratch * 8;
  while (low < high) {
    const size_t middle = low + (high - low + 1) / 2;
    if (Mul(2, SU2NativeGeometry::CurvedAtlasWorkspaceBytes(middle)) <= scratch / 2)
      low = middle;
    else
      high = middle - 1;
  }
  return low;
}

void StateSurfaceGeometry::CheckSeam(const SurfaceEdits& edits) const {
  impl_->state.CheckFrozenSeam(edits.points, edits.faces, &impl_->created);
}

SurfaceStateResult BuildSurfaceState(const StateSurfaceGeometry& geometry, const SurfaceEdits& edits, size_t ceiling,
                                     size_t caller, bool report) {
  const auto start = Clock(report);
  const auto& state = geometry.State();
  if (state.Revision() == UINT64_MAX) throw std::invalid_argument("Native surface state exhausted its revision.");
  const auto points = edits.points.size(), faces = edits.faces.size();
  const auto live = Add(caller, geometry.ResidentBytes(), Mul(256, points), Mul(sizeof(SurfaceFace), faces),
                        Mul(4, SU2Native3D::BoundaryCoverageBytes(edits.coverage)));
  const auto bound = Add(live, state.Authority()->ResidentBytes(), Mul(2048, points), Mul(8192, faces),
                         Mul(4, SU2Native3D::BoundaryAtlasBytes({}, state.Mobility())));
  if (bound == SIZE_MAX || bound > ceiling)
    throw std::length_error("Native surface state rebuild exceeds storage admission.");
  auto reservation = SU2Native3D::BoundaryAtlasBudget(SU2Native3D::BoundaryAtlasBytes(edits.coverage, state.Mobility()),
                                                      ceiling, bound);
  geometry.CheckSeam(edits);
  SurfaceStateResult result;
  result.state = std::make_shared<SU2Native3D::BoundaryParameterState>(
      state.Authority(), edits.points, edits.faces, state.Revision() + 1, ceiling, live, edits.coverage,
      state.Mobility(), &reservation, state.GeometryTolerance(), nullptr, state.CADAttachment());
  result.splits = geometry.Splits();
  result.removals = geometry.Removals();
  result.modeled_peak = std::max(bound, reservation.peak_bytes);
  result.seconds_build = Clock(report) - start;
  return result;
}

SurfaceStateResult BuildSurfaceState(World& world, const Owned& owned, const StateSurfaceGeometry& geometry,
                                     MemoryBudget& budget, size_t caller, bool report, bool skin_edits_reduced) {
  const auto splits = world.size == 1 ? geometry.Splits()
                                      : world.reduce<uint64_t>(geometry.Splits(), CPassiveComm::Op::SUM);
  const auto removals = world.size == 1 ? geometry.Removals()
                                       : world.reduce<uint64_t>(geometry.Removals(), CPassiveComm::Op::SUM);
  // A patch can change the physical skin without a point edit (ZR1-12). The third reduction runs only when the
  // rank-agreed patch step ran (ZR1-25), so the default adds no collective.
  const auto skin_edits = !skin_edits_reduced ? uint64_t(0)
                          : world.size == 1   ? uint64_t(geometry.SkinEdits())
                                              : world.reduce<uint64_t>(geometry.SkinEdits(), CPassiveComm::Op::SUM);
  if (!splits && !removals && !skin_edits) return {};
  const auto begin = Clock(report);
  const auto baseline = Add(caller, geometry.ResidentBytes());
  std::vector<SurfaceFace> local;
  LocalStep(world, [&] {
    size_t count = 0;
    for (const auto& entry : owned)
      for (const auto& binding : entry.second.physical) count += binding.present;
    const auto bound = Add(baseline, transfer_memory::GrowthBound(count, sizeof(SurfaceFace)));
    if (bound == SIZE_MAX || bound > budget.ceiling)
      throw std::length_error("Native local owned face list exceeds working-storage admission.");
    budget.maximum_bytes = std::max(budget.maximum_bytes, bound);
    local = OwnedFaces(owned);
  });
  auto faces = world.size == 1 ? std::move(local)
                               : SendEverywhere(world, local, budget, Add(baseline, transfer_memory::Bytes(local)));
  const auto lists = Add(transfer_memory::Bytes(local), transfer_memory::Bytes(faces));
  SurfaceEdits edits;
  LocalStep(world, [&] {
    const auto face_scratch = Add(Mul(3, 256), sizeof(SurfaceFace) + sizeof(SurfaceFaceKey) + 4 * sizeof(void*));
    const auto bound = Add(baseline, lists, Mul(faces.size(), face_scratch),
                           SU2Native3D::BoundaryCoverageBytes(geometry.State().Coverage()), geometry.ResidentBytes());
    if (bound == SIZE_MAX || bound > budget.ceiling)
      throw std::length_error("Native local surface edit assembly exceeds working-storage admission.");
    budget.maximum_bytes = std::max(budget.maximum_bytes, bound);
    edits = geometry.GatherEdits(faces);
  });
  const auto gather = Clock(report) - begin;
  SurfaceStateResult result;
  LocalStep(world, [&] { result = BuildSurfaceState(geometry, edits, budget.ceiling, Add(caller, lists), report); });
  const auto check = Clock(report);
  size_t counted = 0;
  LocalStep(world, [&] { counted = CheckOwnedFaces(owned, *result.state); });
  if (world.size > 1) counted = world.reduce<uint64_t>(counted, CPassiveComm::Op::SUM);
  LocalStep(world, [&] {
    if (counted != result.state->Surface().size())
      throw std::invalid_argument("Owned physical face count differs from native surface state.");
  });
  budget.maximum_bytes = std::max(result.modeled_peak, budget.maximum_bytes);
  result.splits = splits;
  result.removals = removals;
  result.modeled_peak = budget.maximum_bytes;
  result.seconds_gather = gather;
  result.seconds_check = Clock(report) - check;
  return result;
}
}  // namespace SU2NativeLocal3D
