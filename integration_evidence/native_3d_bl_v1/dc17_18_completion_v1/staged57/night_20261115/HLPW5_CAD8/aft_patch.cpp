// Single-owner diagnostic. The OCCT adapter follows cad6_prod_replay.cpp in the HLPW5 study.
// Only constrained faces of the same regular CAD patch can change.
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "adaptation/CNativeCADReference3D.hpp"
#include "adaptation/CNativeLocalContact3D.hpp"
#include "adaptation/CNativeLocalCore3D.hpp"
#include "adaptation/CNativeLocalSurface3D.hpp"
#include "parallelization/mpi_structure.hpp"

using namespace SU2NativeLocal3D;
using SU2Native3D::BoundaryPoint;
using SU2Native3D::Cell;
using SU2Native3D::Id;
using SU2Native3D::Node;
using SU2Native3D::Owned;
using SU2Native3D::OwnedCell;
using SU2Native3D::Point;
using SU2Native3D::SurfaceFace;
using SU2Native3D::Tensor;
using SU2NativeCAD::CADModel3D;

static double Tri13Pt(const CADModel3D& model, int fid, Point p0, Point p1, Point p2) {
  static constexpr double w[13][3] = {
      {1, 0, 0},
      {0, 1, 0},
      {0, 0, 1},
      {0.5, 0.5, 0},
      {0, 0.5, 0.5},
      {0.5, 0, 0.5},
      {1.0 / 3, 1.0 / 3, 1.0 / 3},
      {2. / 3, 1. / 6, 1. / 6},
      {1. / 6, 2. / 3, 1. / 6},
      {1. / 6, 1. / 6, 2. / 3},
      {0.25, .375, .375},
      {.375, .25, .375},
      {.375, .375, .25},
  };
  double mx = 0.0;
  for (int i = 0; i < 13; ++i) {
    Point q{w[i][0] * p0.x + w[i][1] * p1.x + w[i][2] * p2.x, w[i][0] * p0.y + w[i][1] * p1.y + w[i][2] * p2.y,
            w[i][0] * p0.z + w[i][1] * p1.z + w[i][2] * p2.z};
    auto pr = model.ProjectOnSpecificFace(q, fid, false, false);
    if (!pr.valid || !pr.in_trim) throw std::runtime_error("Invalid sample");
    mx = std::max(mx, pr.distance);
  }
  return mx;
}

class SnapshotCADGeometry final : public SurfaceGeometry {
 public:
  const CADModel3D& model;
  std::set<SurfaceEdge> blocked;
  std::set<Id> facets;
  std::map<Id, BoundaryPoint> points;
  std::vector<Id> trial_journal;
  bool in_trial = false;
  explicit SnapshotCADGeometry(const CADModel3D& m) : model(m) {}
  double Tolerance() const override { return 0.05; }
  bool Feature(const SurfaceEdge& e) const override { return blocked.count(e); }
  bool FrozenSeamEdge(const SurfaceEdge& e) const override { return Feature(e); }
  double winding = 0;
  SurfaceSamples Samples(const SurfaceFace& face) override {
    SurfaceSamples s;
    s.distances = {0, 0, 0, 0};
    int fid = CADFaceForFacet(face.facet);
    if (fid < 0) return s;
    auto it0 = points.find(face.v[0]);
    auto it1 = points.find(face.v[1]);
    auto it2 = points.find(face.v[2]);
    if (it0 == points.end() || it1 == points.end() || it2 == points.end())
      throw std::runtime_error("missing boundary point");
    Point p0 = it0->second.node.p, p1 = it1->second.node.p, p2 = it2->second.node.p;
    Point pts[4] = {
        {(p0.x + p1.x + p2.x) / 3.0, (p0.y + p1.y + p2.y) / 3.0, (p0.z + p1.z + p2.z) / 3.0},
        {0.5 * (p0.x + p1.x), 0.5 * (p0.y + p1.y), 0.5 * (p0.z + p1.z)},
        {0.5 * (p1.x + p2.x), 0.5 * (p1.y + p2.y), 0.5 * (p1.z + p2.z)},
        {0.5 * (p2.x + p0.x), 0.5 * (p2.y + p0.y), 0.5 * (p2.z + p0.z)},
    };
    for (int i = 0; i < 4; ++i) {
      auto pr = model.ProjectOnSpecificFace(pts[i], fid, false, false);
      s.distances[i] = pr.valid && pr.in_trim ? pr.distance : std::numeric_limits<double>::infinity();
    }
    return s;
  }
  std::optional<double> Chord(const std::array<Node, 2>&) override { return std::nullopt; }
  SurfacePlacement Place(const std::array<Node, 2>& v, const std::array<SurfaceFace, 2>& parents, Id id) override {
    SurfacePlacement out;
    out.refusal = SurfaceRefusal::Protected;
    SurfaceEdge key{v[0].id, v[1].id};
    std::sort(key.begin(), key.end());
    if (Feature(key) || !facets.count(parents[0].facet) || !facets.count(parents[1].facet)) return out;
    auto normal = [](Point a, Point b, Point c) {
      Point x{b.x - a.x, b.y - a.y, b.z - a.z}, y{c.x - a.x, c.y - a.y, c.z - a.z};
      Point n{x.y * y.z - x.z * y.y, x.z * y.x - x.x * y.z, x.x * y.y - x.y * y.x};
      double len = std::hypot(n.x, n.y, n.z);
      return len > 1e-30 ? Point{n.x / len, n.y / len, n.z / len} : Point{};
    };
    auto dot = [](Point n, Point m) { return n.x * m.x + n.y * m.y + n.z * m.z; };
    auto p = [&](Id i) { return points.at(i).node.p; };
    auto n = [&](const SurfaceFace& f) { return normal(p(f.v[0]), p(f.v[1]), p(f.v[2])); };
    const Point a = v[0].p, b = v[1].p;
    const auto& u = points.at(v[0].id).binding;
    const auto& w = points.at(v[1].id).binding;
    SU2NativeCAD::CADEntityAssociation seed{2, 7, (u.u + w.u) / 2, (u.v + w.v) / 2, 0., true};
    const auto ref = n(parents[0]);
    const auto q = model.ProjectLocal({(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2}, seed,
                                      std::max(.001, .5 * std::hypot(a.x - b.x, a.y - b.y, a.z - b.z)), &ref, false);
    out.refusal = SurfaceRefusal::Walk;
    if (!q.valid || !q.in_trim || q.face_id != 7) return out;
    for (const auto& f : parents) {
      for (int j = 0; j < 3; ++j) {
        if (f.v[j] == key[0] || f.v[j] == key[1]) continue;
        const auto c = p(f.v[j]);
        if (dot(n(f), normal(c, p(f.v[(j + 1) % 3]), q.point)) <= .05 ||
            dot(n(f), normal(c, q.point, p(f.v[(j + 2) % 3]))) <= .05)
          return out;
      }
    }
    out.refusal = SurfaceRefusal::None;
    out.point = {{id, q.point}, {7, SU2NativeGeometry::kCADBindingVersion, 2, q.u, q.v}};
    return out;
  }
  bool OnEntity(const SurfaceFace& f, const BoundaryPoint& p) override {
    const auto q = model.ProjectOnSpecificFace(p.node.p, 7, false, false);
    return facets.count(f.facet) && q.valid && q.in_trim && q.distance <= Tolerance();
  }
  bool OnEntityFace(const SurfaceFace& f) const override {
    if (!facets.count(f.facet)) return false;
    Point c{};
    for (Id v : f.v) {
      const auto& p = points.at(v).node.p;
      const auto q = model.ProjectOnSpecificFace(p, 7, false, false);
      if (!q.valid || !q.in_trim || q.distance > Tolerance()) return false;
      c.x += p.x / 3;
      c.y += p.y / 3;
      c.z += p.z / 3;
    }
    const auto q = model.ProjectOnSpecificFace(c, 7, false, false);
    return q.valid && q.in_trim;
  }
  bool WithinTolerance(const SurfaceFace& f) override {
    return OnEntityFace(f) && Tri13Pt(model, 7, points.at(f.v[0]).node.p, points.at(f.v[1]).node.p,
                                      points.at(f.v[2]).node.p) <= Tolerance();
  }
  void Accept(SurfacePlacement&& pl) override {
    points[pl.point.node.id] = pl.point;
    if (in_trial) trial_journal.push_back(pl.point.node.id);
  }
  unsigned Dimension(Id) const override { return 2; }
  void Remove(Id id) override { points.erase(id); }
  const BoundaryPoint* Find(Id id) const override {
    auto it = points.find(id);
    return it == points.end() ? nullptr : &it->second;
  }
  void ReserveTrial(size_t n) override { trial_journal.reserve(n); }
  void BeginTrial() override {
    trial_journal.clear();
    in_trial = true;
  }
  void EndTrial(bool keep) override {
    if (!keep)
      for (Id id : trial_journal) points.erase(id);
    trial_journal.clear();
    in_trial = false;
  }
  void MarkSkinChanged() override {}

  bool HasCAD() const override { return true; }
  int CADFaceForFacet(Id f) const override { return facets.count(f) ? 7 : -1; }
  double CADFaceNormalSign(int f) const override { return f == 7 ? winding : 0; }
  bool CADProjectOnFace(Point q, int fid, Point& out_p, double& out_u, double& out_v, double& out_dist,
                        Point* out_normal, bool& out_in_trim) const override {
    auto pr = model.ProjectOnSpecificFace(q, fid, false, out_normal != nullptr);
    if (!pr.valid) return false;
    out_p = pr.point;
    out_u = pr.u;
    out_v = pr.v;
    out_dist = pr.distance;
    out_in_trim = pr.in_trim;
    if (out_normal) *out_normal = pr.normal;
    return true;
  }
  bool CADEvaluateFace(int fid, double u, double v, Point& out_p, Point* out_normal, bool& out_in_trim) const override {
    auto pr = model.EvaluateFace(fid, u, v, false, out_normal != nullptr);
    if (!pr.valid) return false;
    out_p = pr.point;
    out_in_trim = pr.in_trim;
    if (out_normal) *out_normal = pr.normal;
    return true;
  }
  bool CADFacePeriodicity(int fid, bool& up, double& uper, bool& vp, double& vper) const override {
    return model.FacePeriodicity(fid, up, uper, vp, vper);
  }
  bool CADVertexUV(Id id, int cad_face, double& out_u, double& out_v) const override {
    auto it = points.find(id);
    if (it == points.end()) return false;
    const auto& b = it->second.binding;
    if (SU2NativeGeometry::IsCADBinding(b) && b.dimension == 2 && int(b.feature) == cad_face && std::isfinite(b.u) &&
        std::isfinite(b.v)) {
      out_u = b.u;
      out_v = b.v;
      return true;
    }
    return false;
  }
};
namespace SU2NativeLocal3D {
struct SurfaceFixtureAccess {
  static size_t Replay(Mesh& mesh, SurfaceGeometry& g, IdSequence& ids, size_t budget, bool selective,
                       RemoteSurface* remote = nullptr) {
    PassStats stats;
    stats.report = true;
    mesh.cad_modified_verts_.clear();
    mesh.cad_patch_memo_.clear();
    mesh.cad_candidates_populated_ = false;
    mesh.cad_defect_candidates_.clear();
    if (selective) mesh.SurfaceDistance(g, ids, budget, stats);
    const auto accepted = mesh.CADPatchWork(g, ids, budget, stats, remote);
    if (selective && accepted && !mesh.cad_modified_verts_.empty())
      mesh.SurfaceDistance(g, ids, budget, stats, &mesh.cad_modified_verts_);
    std::cout << "DISTANCE splits=" << stats.surface.splits_distance << std::endl;
    return accepted;
  }
};
}  // namespace SU2NativeLocal3D

void Require(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

using SlotEdge = SU2NativeLocal3D::Edge;
using Faces = std::set<std::array<Id, 3>>;
using Edges = std::set<SurfaceEdge>;
struct Audit {
  Faces fixed;
  Edges constrained;
};

Audit Measure(int step, const Mesh& m, SnapshotCADGeometry& g, const Edges& focus) {
  std::vector<double> dots;
  m.Check();
  Audit audit;
  std::map<SurfaceEdge, SlotEdge> edges;
  std::map<SurfaceEdge, std::vector<Point>> normals;
  size_t live = 0, n = 0, wrong = 0, bad = 0, sign = 0;
  double maximum = 0, angle = 0, total = 0;
  for (Slot c = 0; c < m.Cells().size(); ++c) {
    const auto& cell = m.Cells()[c];
    if (!cell.live) continue;
    ++live;
    auto vertex = [&](unsigned i) { return m.Points()[cell.vertices[i]].node.p; };
    Require(SU2Native3D::Orientation(vertex(0), vertex(1), vertex(2), vertex(3)) > 0, "nonpositive volume");
    for (unsigned k = 0; k < 4; ++k) {
      if (cell.neighbors[k] != Physical) continue;
      auto f = OrientedFace(cell.vertices, k);
      auto node = [&](int i) { return m.Points()[f[i]].node; };
      const bool active = g.facets.count(m.Bindings(c)[k].facet);
      if (!active) {
        std::array<Id, 3> key{node(0).id, node(1).id, node(2).id};
        std::sort(key.begin(), key.end());
        audit.fixed.insert(key);
      }
      const auto a = node(0).p, b = node(1).p, d = node(2).p;
      Point u{b.x - a.x, b.y - a.y, b.z - a.z}, v{d.x - a.x, d.y - a.y, d.z - a.z};
      Point normal{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
      const double mag = std::hypot(normal.x, normal.y, normal.z);
      Require(mag > 0, "degenerate surface");
      normal = {normal.x / mag, normal.y / mag, normal.z / mag};
      for (int j = 0; j < 3; ++j) {
        int l = (j + 1) % 3;
        SurfaceEdge e{node(j).id, node(l).id};
        if (e[1] < e[0]) std::swap(e[0], e[1]);
        if (g.Feature(e)) audit.constrained.insert(e);
        if (!active) continue;
        normals[e].push_back(normal);
        edges[e] = {f[j], f[l]};
      }
      if (!active) continue;
      ++n;
      const double err = Tri13Pt(g.model, 7, a, b, d);
      maximum = std::max(maximum, err);
      if (err > g.Tolerance()) {
        ++wrong;
        total += 0.5 * mag * (err / g.Tolerance() - 1);
      }
      auto pr = g.model.ProjectOnSpecificFace({(a.x + b.x + d.x) / 3, (a.y + b.y + d.y) / 3, (a.z + b.z + d.z) / 3}, 7);
      Require(pr.valid && pr.in_trim, "outside trim");
      dots.push_back(pr.normal.x * normal.x + pr.normal.y * normal.y + pr.normal.z * normal.z);
    }
  }
  if (!step) {
    size_t pos = 0, neg = 0;
    for (double d : dots) {
      if (pos + neg == 64) break;
      pos += d > .25;
      neg += d < -.25;
    }
    Require(pos + neg > 0, "unknown CAD orientation");
    g.winding = pos >= neg ? 1 : -1;
    std::cout << "NORMAL positive=" << pos << " negative=" << neg << std::endl;
  }
  for (double d : dots) sign += g.winding * d <= .05;
  for (auto& [e, p] : normals) {
    Require(p.size() <= 2, "surface incidence");
    if (p.size() != 2) continue;
    const auto a = p[0], b = p[1];
    const double dot = a.x * b.x + a.y * b.y + a.z * b.z;
    angle = std::max(angle, 180 / std::acos(-1.) * std::acos(std::clamp(dot, -1., 1.)));
    bad += dot < 0;
  }
  std::cout << "STATE step=" << step << " cells=" << live << " tris=" << n << " wrong=" << wrong << " max=" << maximum
            << " excess=" << total << " max_angle=" << angle << " over90=" << bad << " low_signed_dot=" << sign
            << std::endl;
  for (auto e : focus) {
    std::cout << "GUIDE step=" << step << " edge=" << e[0] << "-" << e[1] << " survives=" << edges.count(e);
    if (edges.count(e)) {
      const auto slots = edges.at(e);
      auto a = m.Points()[slots[0]], b = m.Points()[slots[1]];
      auto q = g.model.ProjectOnSpecificFace(
          {(a.node.p.x + b.node.p.x) / 2, (a.node.p.y + b.node.p.y) / 2, (a.node.p.z + b.node.p.z) / 2}, 7, true, true);
      Require(q.valid && q.in_trim, "invalid midpoint");
      std::cout << " metric=" << m.Length(slots) << " border=" << int(a.border || b.border) << " d=" << q.distance
                << " k1=" << q.k1 << " k2=" << q.k2;
    } else
      Require(step != 0, "guide missing");
    std::cout << std::endl;
  }
  return audit;
}

#include "aft_mpi.inc"

int main(int argc, char** argv) {
  SU2_MPI::Init(&argc, &argv);
  Require(argc == 2, "pass the STEP path");
  auto model = CADModel3D::Load(argv[1], "IN");
  Require(model && model->NumFaces() == 33, "CRMHL STEP");
  SnapshotCADGeometry g(*model);
  Owned owned;
  Id last;
  std::ifstream in("aft.dat");
  in.exceptions(std::ios::badbit | std::ios::failbit);
  size_t nv, nc, nf, ng;
  in >> nv >> nc >> nf >> ng >> last;
  std::map<Id, std::pair<Point, Tensor>> vertices;
  for (size_t i = 0; i < nv; ++i) {
    Id id;
    in >> id;
    auto& [p, t] = vertices[id];
    in >> p.x >> p.y >> p.z >> t.xx >> t.xy >> t.xz >> t.yy >> t.yz >> t.zz;
  }
  for (size_t i = 0; i < nc; ++i) {
    Id id;
    unsigned mask;
    in >> id;
    auto& row = owned[id];
    row.cell.id = id;
    for (unsigned j = 0; j < 4; ++j) {
      auto& node = row.cell.v[j];
      in >> node.id;
      const auto& [p, t] = vertices.at(node.id);
      node.p = p;
      row.sensor[j] = t;
    }
    row.sensor_present = true;
    in >> mask;
    for (unsigned k = 0; k < 4; ++k) {
      Id facet;
      in >> facet;
      if (mask & (1u << k)) row.physical[k] = {true, facet};
    }
  }
  Edges focus;
  for (size_t i = 0; i < nf + ng; ++i) {
    SurfaceEdge e;
    in >> e[0] >> e[1];
    (i < nf ? g.blocked : focus).insert(e);
  }
  size_t count;
  in >> count;
  for (size_t i = 0; i < count; ++i) {
    Id f;
    in >> f;
    g.facets.insert(f);
  }
  for (const auto& [id, r] : owned) {
    for (unsigned k = 0; k < 4; ++k) {
      if (!r.physical[k].present || !g.facets.count(r.physical[k].facet)) continue;
      for (unsigned j = 0; j < 4; ++j) {
        const auto& v = r.cell.v[j];
        if (j == k || g.points.count(v.id)) continue;
        auto q = model->ProjectOnSpecificFace(v.p, 7, false, false);
        Require(q.valid && q.in_trim && q.distance <= g.Tolerance(), "unsupported vertex");
        auto& b = g.points[v.id];
        b.node = v;
        b.binding = {7, SU2NativeGeometry::kCADBindingVersion, 2, q.u, q.v};
      }
    }
  }
  CoreOptions o;
  o.surface_splits = true;
  o.distance_error_cut = true;
  o.outward_collapses = true;
  o.min_euclidean_tet_ratio = 1e-4;
  o.surface_hausd_aniso = true;
  World world;
  if (world.size > 1) {
    Compare(world, owned, g, focus, last, o);
    SU2_MPI::Finalize();
    return 0;
  }
  for (bool selective : {false, true}) {
    auto geometry = g;
    std::cout << "SELECTIVE " << selective << std::endl;
    Mesh m(owned, true, o);
    IdSequence ids(0, 1, last + 1);
    std::cout << std::setprecision(11);
    const auto initial = Measure(0, m, geometry, focus);
    for (int step = 1; step <= 2; ++step) {
      auto accepted = SurfaceFixtureAccess::Replay(m, geometry, ids, 4 * owned.size(), selective);
      std::cout << "PATCH step=" << step << " accepted=" << accepted << std::endl;
      auto current = Measure(step, m, geometry, focus);
      Require(current.fixed == initial.fixed && current.constrained == initial.constrained, "boundary changed");
    }
  }
  SU2_MPI::Finalize();
}
