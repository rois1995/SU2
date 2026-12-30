/*!
 * \file CNativeCADReference3D.cpp
 * \brief OpenCASCADE (OCCT) CAD reference geometry backend for native 3D adaptation.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "../../include/adaptation/CNativeCADReference3D.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <chrono>
#include <mutex>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>
#ifdef HAVE_MPI
#include <mpi.h>
#endif

#ifdef HAVE_OCCT
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Curve2d.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepLProp_SLProps.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRepTopAdaptor_FClass2d.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <Bnd_Box2d.hxx>
#include <BndLib_AddSurface.hxx>
#include <Geom2d_BSplineCurve.hxx>
#include <Geom2d_Curve.hxx>
#include <Geom2d_Line.hxx>
#include <Geom2d_TrimmedCurve.hxx>
#include <Geom_BSplineSurface.hxx>
#include <Geom_Plane.hxx>
#include <GeomAPI_ProjectPointOnCurve.hxx>
#include <Geom_BSplineCurve.hxx>
#include <Geom_Curve.hxx>
#include <Geom_Surface.hxx>
#include <Geom_TrimmedCurve.hxx>
#include <IFSelect_ReturnStatus.hxx>
#include <IGESControl_Reader.hxx>
#include <IGESData_IGESModel.hxx>
#include <Interface_Static.hxx>
#include <STEPControl_Reader.hxx>
#include <ShapeAnalysis_Surface.hxx>
#include <Standard_Failure.hxx>
#include <TopAbs_Orientation.hxx>
#include <TopAbs_State.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopTools_ListIteratorOfListOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>
#endif

namespace SU2NativeCAD {

void CADReferenceAttachment::IndexVertex(Id id, const SU2NativeGeometry::SurfaceBinding& b) {
  if (SU2NativeGeometry::IsCADBinding(b)) {
    const CADEntityAssociation a{uint8_t(b.dimension), int(b.feature), b.u, b.v, 0.0, true};
    if (a.Valid()) vertex_associations.emplace(id, a);
  } else if (b.dimension == 0) {
    const auto it = ref_vertex_associations.find(b.feature);
    if (it != ref_vertex_associations.end()) vertex_associations.emplace(id, it->second);
  }
}

bool Available() {
#ifdef HAVE_OCCT
  return true;
#else
  return false;
#endif
}

namespace {

inline Point Add(Point a, Point b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Point Sub(Point a, Point b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Point Scale(Point a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double Dot(Point a, Point b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline double NormSq(Point a) { return Dot(a, a); }
inline double Norm(Point a) { return std::sqrt(NormSq(a)); }
inline Point Cross(Point a, Point b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Point Lerp(Point a, Point b, double t) {
  const double s = 1.0 - t;
  return {s * a.x + t * b.x, s * a.y + t * b.y, s * a.z + t * b.z};
}

std::string ToLower(std::string s) {
  for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string ToUpper(std::string s) {
  for (char& c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

}  // namespace

CADCurveSplit ProjectCurveSplit(const SU2Native3D::BoundaryParameterState& state,
                               const SU2Native3D::BoundaryPoint& a, const SU2Native3D::BoundaryPoint& b,
                               Id facet0, Id facet1, SU2Native3D::Node query) {
  CADCurveSplit split;
  Point origin{}, normal{};
  bool affine = false;
  std::vector<CADCurveChainSegment> chain;
  split.interval = state.ResolveCADCurveInterval(a, b, facet0, facet1, &origin, &normal, &affine, &chain);
  if (!split.interval) return split;
  const auto& interval = *split.interval;
  const auto& model = *state.CADAttachment()->model;
  const auto delta = Sub(b.node.p, a.node.p);
  const double plane_tol = std::max(1e-4, 1e-3 * std::hypot(delta.x, delta.y, delta.z));
  double best = std::numeric_limits<double>::infinity();
  const double lo = std::min(interval.first, interval.last);
  const double hi = std::max(interval.first, interval.last);
  const double margin = std::max(1e-12, 1e-9 * (hi - lo));
  // Recover the common B-Rep vertex before subdividing either side of a trim change.
  if (!affine) {
    for (size_t k = 1; k < chain.size(); ++k) {
      if (!(lo + margin < double(k) && double(k) < hi - margin)) continue;
      const auto& before = chain[k - 1];
      const auto& after = chain[k];
      const auto previous = model.EdgeFaces(before.edge_id), next = model.EdgeFaces(after.edge_id);
      if (previous == next || (previous.first == next.second && previous.second == next.first)) continue;
      const auto left = model.EdgeVertices(before.edge_id), right = model.EdgeVertices(after.edge_id);
      const int corner = before.dir > 0 ? left.second : left.first;
      Point p{};
      if (corner >= 0 && corner == (after.dir > 0 ? right.first : right.second) && model.EvaluateVertex(corner, p)) {
        const SU2NativeGeometry::SurfaceBinding binding{Id(corner), SU2NativeGeometry::kCADBindingVersion, 0, 0., 0.};
        split.point = SU2Native3D::BoundaryPoint{{query.id, p}, binding};
      }
      return split;
    }
  }
  auto project = [&](int edge, double first, double last, size_t k) {
    Point p{};
    double t = 0.0, distance = 0.0;
    if (!model.ProjectOnEdgeInInterval(query.p, edge, first, last, p, t, distance) || !(distance < best)) return;
    if (affine && !(std::abs(Dot(Sub(p, origin), normal)) <= plane_tol)) return;
    const SU2NativeGeometry::SurfaceBinding binding{Id(edge), SU2NativeGeometry::kCADBindingVersion, 1, t, 0.0};
    if (chain.empty()) {
      if (!interval.ContainsInterior(binding)) return;
    } else {
      const auto& seg = chain[k];
      const double fraction = (seg.dir > 0 ? t - seg.t_lo : seg.t_hi - t) / (seg.t_hi - seg.t_lo);
      const double s = double(k) + std::clamp(fraction, 0.0, 1.0);
      if (!(s > lo + margin && s < hi - margin)) return;
    }
    best = distance;
    split.point = SU2Native3D::BoundaryPoint{{query.id, p}, binding};
  };
  if (chain.empty()) {
    project(int(interval.edge), interval.first, interval.last, 0);
  } else {
    // Each unit interval in chain space maps to one oriented native STEP parameter range.
    for (size_t k = 0; k < chain.size(); ++k) {
      const double f0 = std::clamp(lo - double(k), 0.0, 1.0);
      const double f1 = std::clamp(hi - double(k), 0.0, 1.0);
      if (!(f1 > f0 + 1e-12)) continue;
      const auto& seg = chain[k];
      const auto native = [&](double f) {
        const double offset = f * (seg.t_hi - seg.t_lo);
        return seg.dir > 0 ? seg.t_lo + offset : seg.t_hi - offset;
      };
      project(seg.edge_id, native(f0), native(f1), k);
    }
  }
  return split;
}

uint64_t CanonicalCoordBits(double x) {
  if (x == 0.0) x = 0.0;  // normalize -0.0 to +0.0
  uint64_t bits = 0;
  std::memcpy(&bits, &x, sizeof(bits));
  return bits;
}

std::array<uint64_t, 3> CanonicalPointKey(Point p) {
  return {CanonicalCoordBits(p.x), CanonicalCoordBits(p.y), CanonicalCoordBits(p.z)};
}

std::array<uint64_t, 10> CanonicalFacetKey(int marker, Point p0, Point p1, Point p2) {
  std::array<std::array<uint64_t, 3>, 3> pts{CanonicalPointKey(p0), CanonicalPointKey(p1), CanonicalPointKey(p2)};
  std::sort(pts.begin(), pts.end());
  return {uint64_t(uint32_t(marker)),
          pts[0][0], pts[0][1], pts[0][2],
          pts[1][0], pts[1][1], pts[1][2],
          pts[2][0], pts[2][1], pts[2][2]};
}

double PointToTriangleDistSq(Point p, Point a, Point b, Point c) {
  const Point ab = Sub(b, a), ac = Sub(c, a), ap = Sub(p, a);
  const double d1 = Dot(ab, ap), d2 = Dot(ac, ap);
  if (d1 <= 0.0 && d2 <= 0.0) return NormSq(ap);
  const Point bp = Sub(p, b);
  const double d3 = Dot(ab, bp), d4 = Dot(ac, bp);
  if (d3 >= 0.0 && d4 <= d3) return NormSq(bp);
  const double vc = d1 * d4 - d3 * d2;
  if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0) {
    const double v = d1 / (d1 - d3);
    return NormSq(Sub(p, Add(a, Scale(ab, v))));
  }
  const Point cp = Sub(p, c);
  const double d5 = Dot(ab, cp), d6 = Dot(ac, cp);
  if (d6 >= 0.0 && d5 <= d6) return NormSq(cp);
  const double vb = d5 * d2 - d1 * d6;
  if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0) {
    const double w = d2 / (d2 - d6);
    return NormSq(Sub(p, Add(a, Scale(ac, w))));
  }
  const double va = d3 * d6 - d5 * d4;
  if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0) {
    const double w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
    return NormSq(Sub(p, Add(b, Scale(Sub(c, b), w))));
  }
  const double denom = 1.0 / (va + vb + vc);
  const double v = vb * denom, w = vc * denom;
  return NormSq(Sub(p, Add(a, Add(Scale(ab, v), Scale(ac, w)))));
}

CADHausdorffCertificate CADModel3D::CertifyHausdorff(const std::vector<std::array<Point, 3>>& mesh_tris,
                                                     const std::vector<double>& tri_tolerances, double global_tol,
                                                     double ref_deflection,
                                                     const std::set<int>* active_cad_faces,
                                                     const std::map<int, double>* face_tolerances
#ifdef HAVE_MPI
                                                     , MPI_Comm comm
#endif
                                                     ) const {
  return MeasureWall(nullptr, 0, mesh_tris, tri_tolerances, global_tol, ref_deflection, active_cad_faces, face_tolerances
#ifdef HAVE_MPI
                     , comm
#endif
                     );
}

CADWallSamples CADModel3D::SampleWall(const std::vector<std::array<Point, 3>>& triangles,
                                      const std::vector<double>& tolerances, double global_tol,
                                      const std::map<int,double>& faces, size_t max_gaps
#ifdef HAVE_MPI
                                      , MPI_Comm comm
#endif
                                      ) const {
  CADWallSamples samples;
  std::set<int> active;
  for (const auto& face : faces) active.insert(face.first);
  MeasureWall(&samples, max_gaps, triangles, tolerances, global_tol, 0., &active, &faces
#ifdef HAVE_MPI
              , comm
#endif
              );
  return samples;
}

#ifndef HAVE_OCCT

struct CADModel3D::Impl {
  std::string unit;
};

CADModel3D::CADModel3D(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
CADModel3D::~CADModel3D() = default;

std::shared_ptr<const CADModel3D> CADModel3D::Load(const std::string&, const std::string&) {
  throw std::runtime_error(
      "ADAP_CAD_FILE requires SU2 built with OpenCASCADE support (-Denable-occt=true -Docct_root=<prefix>).");
}
size_t CADModel3D::NumVertices() const { return 0; }
size_t CADModel3D::NumFaces() const { return 0; }
size_t CADModel3D::NumEdges() const { return 0; }
size_t CADModel3D::NumSmoothSeams() const { return 0; }
std::vector<CADFreeCurvePair> CADModel3D::FreeCurvePairs() const { return {}; }
size_t CADModel3D::NumPhysicalEdges() const { return 0; }
const std::string& CADModel3D::ResolvedUnit() const { return impl_->unit; }
double CADModel3D::Diagonal() const { return 0.0; }
bool CADModel3D::FacesAdjacent(int f0, int f1) const { return f0 >= 0 && f0 == f1; }
bool CADModel3D::FacesSmoothAdjacent(int f0, int f1) const { return f0 >= 0 && f0 == f1; }
bool CADModel3D::FacesShareVertex(int f0, int f1) const { return f0 >= 0 && f0 == f1; }
std::vector<int> CADModel3D::AdjacentFaces(int) const { return {}; }
bool CADModel3D::FaceInRange(Point, int, double) const { return false; }
std::vector<int> CADModel3D::SmoothAdjacentFaces(int) const { return {}; }
std::vector<int> CADModel3D::SmoothAdjacentFaces(int, Point) const { return {}; }
std::vector<int> CADModel3D::VertexAdjacentFaces(int) const { return {}; }
bool CADModel3D::EdgeIsSmoothSeam(int) const { return false; }
std::pair<int, int> CADModel3D::EdgeFaces(int) const { return {-1, -1}; }
std::pair<int, int> CADModel3D::EdgeVertices(int) const { return {-1, -1}; }
std::pair<double, double> CADModel3D::EdgeParamBounds(int) const { return {0.0, 0.0}; }
std::vector<int> CADModel3D::VertexIncidentEdges(int) const { return {}; }
std::vector<int> CADModel3D::VertexIncidentFaces(int) const { return {}; }
std::vector<int> CADModel3D::FaceIncidentEdges(int) const { return {}; }
bool CADModel3D::EdgePeriodicity(int, bool& periodic, double& period) const {
  periodic = false;
  period = 0.0;
  return false;
}
bool CADModel3D::EvaluateVertex(int, Point&) const { return false; }
bool CADModel3D::EvaluateEdge(int, double, Point&, Point&) const { return false; }
CADProjection CADModel3D::EvaluateFace(int, double, double, bool, bool) const { return {}; }
bool CADModel3D::FacePeriodicity(int, bool& u_per, double& u_p, bool& v_per, double& v_p) const {
  u_per = v_per = false;
  u_p = v_p = 0.0;
  return false;
}
CADProjection CADModel3D::ProjectToFace(Point, int, const Point*, double, bool) const { return {}; }
CADProjection CADModel3D::ProjectOnSpecificFace(Point, int, bool, bool) const { return {}; }
CADProjection CADModel3D::ProjectOnFaceWithGuess(Point, int, double, double, bool) const { return {}; }
CADProjection CADModel3D::ProjectLocal(Point, const CADEntityAssociation&, double, const Point*, bool) const {
  return {};
}
int CADModel3D::ProjectToAnyVertex(Point, double, Point&, double&) const { return -1; }
int CADModel3D::ProjectToAnyEdge(Point, double, Point&, double&) const { return -1; }
int CADModel3D::ProjectToAnyEdgeParam(Point, double, Point&, double&, double&, bool) const { return -1; }
bool CADModel3D::ProjectOnSpecificEdge(Point, int, Point&, double&) const { return false; }
double CADModel3D::TrimDistance(Point, int, double, SU2NativeGeometry::AtlasBudget*) const {
  return std::numeric_limits<double>::infinity();
}
bool CADModel3D::ProjectOnSpecificEdgeParam(Point, int, Point&, double&, double&) const { return false; }
bool CADModel3D::ProjectOnEdgeInInterval(Point, int, double, double, Point&, double&, double&) const { return false; }
CADHausdorffCertificate CADModel3D::MeasureWall(CADWallSamples*, size_t, const std::vector<std::array<Point, 3>>&,
                                                     const std::vector<double>&, double, double,
                                                     const std::set<int>*, const std::map<int, double>*
#ifdef HAVE_MPI
                                                     , MPI_Comm
#endif
                                                     ) const {
  return {};
}
std::pair<uint64_t, uint64_t> CADModel3D::CacheStats() const { return {0, 0}; }
CADProfileStats CADModel3D::ProfileStats() const { return {}; }
std::vector<std::vector<CADCurveChainSegment>> CADModel3D::CurveChains(int, int, bool, Point, Point, double,
                                                                       bool) const {
  return {};
}
CADChainCacheStats CADModel3D::ChainCacheStats() const { return {}; }

std::shared_ptr<const PlanarReference> PromoteCADReference(
    std::shared_ptr<const PlanarReference>, const std::vector<Facet>&, const std::set<int>&,
    const std::string&, const std::string&, double, double&, CADPromotionStats&, size_t, const std::set<int>&) {
  throw std::runtime_error(
      "ADAP_CAD_FILE requires SU2 built with OpenCASCADE support (-Denable-occt=true -Docct_root=<prefix>).");
}

std::shared_ptr<const PlanarReference> AttachCADToExistingReference(
    std::shared_ptr<const PlanarReference>, const std::vector<Facet>&, const std::set<int>&,
    const std::string&, const std::string&, const std::set<int>&) {
  throw std::runtime_error(
      "ADAP_CAD_FILE requires SU2 built with OpenCASCADE support (-Denable-occt=true -Docct_root=<prefix>).");
}

#else  // HAVE_OCCT

namespace {

std::string DetectStepNativeUnit(const std::string& filename) {
  std::ifstream in(filename);
  if (!in) return "MM";
  std::string line;
  bool found_inch = false;
  bool found_mm = false;
  bool found_m = false;
  while (std::getline(in, line)) {
    if (line.find("CONVERSION_BASED_UNIT") != std::string::npos) {
      const std::string up = ToUpper(line);
      if (up.find("'INCH'") != std::string::npos || up.find("INCH") != std::string::npos) found_inch = true;
    } else if (line.find("LENGTH_UNIT") != std::string::npos && line.find("SI_UNIT") != std::string::npos) {
      if (line.find(".MILLI.") != std::string::npos) found_mm = true;
      else if (line.find(".METRE.") != std::string::npos) found_m = true;
    }
  }
  if (found_inch) return "INCH";
  if (found_m && !found_mm) return "M";
  return "MM";
}

struct AABB {
  double xmin = 0, ymin = 0, zmin = 0;
  double xmax = 0, ymax = 0, zmax = 0;
  bool valid = false;

  double MinDistSq(Point p) const {
    if (!valid) return std::numeric_limits<double>::infinity();
    double dx = 0.0, dy = 0.0, dz = 0.0;
    if (p.x < xmin) dx = xmin - p.x;
    else if (p.x > xmax) dx = p.x - xmax;
    if (p.y < ymin) dy = ymin - p.y;
    else if (p.y > ymax) dy = p.y - ymax;
    if (p.z < zmin) dz = zmin - p.z;
    else if (p.z > zmax) dz = p.z - zmax;
    return dx * dx + dy * dy + dz * dz;
  }
};

// Keep the coarse grid's visitation order. Inside a bucket equal minima belong
// to the first input triangle, even when the nearer child is visited second.
struct WallBucket {
  using Triangles = std::vector<std::array<Point, 3>>;
  struct Node {
    AABB box;
    size_t begin = 0, end = 0, left = 0, right = 0;
  };
  std::vector<uint32_t> ids;
  std::vector<Node> tree;

  size_t Build(const std::vector<AABB>& boxes, size_t first, size_t last) {
    Node node;
    auto& box = node.box;
    box = boxes[ids[first]];
    for (size_t i = first + 1; i < last; ++i) {
      const auto& b = boxes[ids[i]];
      box.xmin = std::min(box.xmin, b.xmin);
      box.ymin = std::min(box.ymin, b.ymin);
      box.zmin = std::min(box.zmin, b.zmin);
      box.xmax = std::max(box.xmax, b.xmax);
      box.ymax = std::max(box.ymax, b.ymax);
      box.zmax = std::max(box.zmax, b.zmax);
    }
    if (last - first <= 8) {
      node.begin = first;
      node.end = last;
    } else {
      const double dx = box.xmax - box.xmin, dy = box.ymax - box.ymin, dz = box.zmax - box.zmin;
      const int axis = dx >= dy && dx >= dz ? 0 : (dy >= dz ? 1 : 2);
      const auto center = [&](uint32_t i) {
        const auto& b = boxes[i];
        return axis == 0 ? b.xmin + b.xmax : (axis == 1 ? b.ymin + b.ymax : b.zmin + b.zmax);
      };
      const size_t middle = first + (last - first) / 2;
      std::nth_element(ids.begin() + first, ids.begin() + middle, ids.begin() + last, [&](uint32_t i, uint32_t j) {
        return std::make_pair(center(i), i) < std::make_pair(center(j), j);
      });
      node.left = Build(boxes, first, middle);
      node.right = Build(boxes, middle, last);
    }
    tree.push_back(node);
    return tree.size() - 1;
  }

  void Nearest(Point q, const std::vector<AABB>& boxes, const Triangles& tris, double& best, int& triangle) const {
    const double incoming = best;
    const auto visit = [&](auto&& self, size_t index) -> void {
      const auto& n = tree[index];
      if (n.end) {
        for (size_t j = n.begin; j < n.end; ++j) {
          const auto id = ids[j];
          const double lower = boxes[id].MinDistSq(q);
          if (lower > best || lower >= incoming) continue;
          const auto& t = tris[id];
          const double d = PointToTriangleDistSq(q, t[0], t[1], t[2]);
          if (d < best || (d == best && d < incoming && int(id) < triangle)) {
            best = d;
            triangle = int(id);
          }
        }
        return;
      }
      size_t a = n.left, b = n.right;
      double da = tree[a].box.MinDistSq(q), db = tree[b].box.MinDistSq(q);
      if (db < da) {
        std::swap(a, b);
        std::swap(da, db);
      }
      if (da <= best && da < incoming) self(self, a);
      if (db <= best && db < incoming) self(self, b);
    };
    if (tree.back().box.MinDistSq(q) < incoming) visit(visit, tree.size() - 1);
  }
};

struct VertexRecord {
  TopoDS_Vertex vertex;
  Point p{};
  std::vector<int> incident_edges;
  std::vector<int> incident_faces;
};

struct UVGridSample {
  Point p{};
  double u = 0.0;
  double v = 0.0;
  uint8_t in_trim = 0;
};

struct FaceRecord {
  TopoDS_Face face;
  Handle(Geom_Surface) surface;
  Handle(ShapeAnalysis_Surface) analyzer;
  std::unique_ptr<BRepTopAdaptor_FClass2d> fclass;
  std::unique_ptr<BRepAdaptor_Surface> adaptor;
  AABB box;
  double umin = 0, umax = 0, vmin = 0, vmax = 0;
  bool reversed = false;
  bool u_periodic = false;
  bool v_periodic = false;
  double u_period = 0.0;
  double v_period = 0.0;
  std::vector<UVGridSample> uv_grid;
};

/*! Collect sharp subintervals in B-Rep parameter order. Construction only, never a distance certificate. */
template <class NormalDot>
std::vector<std::pair<double,double>> CreaseSpans(const std::vector<double>& knots, double resolution, NormalDot dot) {
  constexpr double cos15 = 0.9659258262890683;
  std::vector<std::pair<double,double>> result;
  auto append = [&](double lo, double hi) {
    if (!result.empty() && result.back().second == lo) result.back().second = hi;
    else result.emplace_back(lo,hi);
  };
  auto margin = [&](double t) {
    const auto value=dot(t);
    return std::isfinite(value) ? std::abs(value)-cos15 : -1.;
  };
  // Resolve a threshold crossing to the curve's own resolution. Stop away from it if
  // the measured variation is smaller than the separation from the threshold.
  size_t subdivisions = 0;
  auto visit = [&](auto& recurse, double a, double b, double x, double z, unsigned depth) -> void {
    const double m = a + .5*(b-a);
    const double y = margin(m);
    const double lo = std::min({x,y,z}), hi = std::max({x,y,z});
    if (lo == hi || hi-lo < std::max(lo,-hi) || !(a < m && m < b) || b-a <= resolution || depth == 32) {
      if (lo < 0.) append(a,b);
      return;
    }
    // A noisy or nearly critical normal field must not cause unbounded work.
    if (++subdivisions > 64*knots.size()) {
      append(a,b);
      return;
    }
    recurse(recurse,a,m,x,y,depth+1);
    recurse(recurse,m,b,y,z,depth+1);
  };
  double left = margin(knots.front());
  for (size_t i=1; i<knots.size(); ++i) {
    const double right = margin(knots[i]);
    visit(visit,knots[i-1],knots[i],left,right,0);
    left=right;
  }
  return result;
}

struct EdgeRecord {
  std::vector<std::pair<double,double>> creases;
  bool Sharp(double t) const {
    // Open boundary curves have no second normal.
    if (face0 < 0 || face1 < 0) return true;
    const auto it = std::lower_bound(creases.begin(), creases.end(), t,
                                     [](const auto& range, double p) { return range.second < p; });
    return it != creases.end() && it->first <= t;
  }

  TopoDS_Edge edge;
  Handle(Geom_Curve) curve;
  AABB box;
  double first = 0, last = 0;
  Point p_first{}, p_last{};
  int vertex0 = -1, vertex1 = -1;
  int face0 = -1, face1 = -1;
  bool smooth_seam = false;
};

AABB FromBndBox(const Bnd_Box& b) {
  AABB out;
  if (b.IsVoid()) return out;
  b.Get(out.xmin, out.ymin, out.zmin, out.xmax, out.ymax, out.zmax);
  out.valid = true;
  return out;
}

}  // namespace

struct CADModel3D::Impl {
  static constexpr size_t kProjCacheSize = 65536;
  struct ProjCacheEntry {
    uint64_t hash = 0;
    std::array<uint64_t, 3> pkey{};
    int hint_dim = -1;
    int hint_id = -1;
    uint64_t hint_u_bits = 0;
    uint64_t hint_v_bits = 0;
    double max_dist = 0.0;
    uint8_t flags = 0;
    CADProjection result{};
    bool occupied = false;
  };
  TopoDS_Shape shape;
  double iges_resolution = 0.0;
  std::string resolved_unit;
  std::vector<VertexRecord> vertices;
  std::vector<FaceRecord> faces;
  std::vector<EdgeRecord> edges;
  struct FaceLink {
    int face;
    bool smooth = true;
    bool regular_part = false;
    std::vector<int> shared;
  };
  std::vector<std::vector<FaceLink>> face_adj;
  std::vector<std::vector<int>> face_vertex_adj;
  // Only the seed-independent OCCT fallback is reusable across local and global queries.
  struct FaceUV {
    std::array<uint64_t, 3> point{};
    int face = -1;
    gp_Pnt2d uv;
  };
  mutable std::vector<FaceUV> fallback;

  gp_Pnt2d GlobalUV(int face, Point point) const {
    if (fallback.empty()) fallback.resize(kProjCacheSize);
    const auto key = CanonicalPointKey(point);
    uint64_t hash = uint64_t(face);
    for (auto v : key) hash = (hash ^ v) * 1099511628211ULL;
    hash ^= hash >> 32;
    hash ^= hash >> 16;
    auto& saved = fallback[hash & (kProjCacheSize - 1)];
    if (saved.face == face && saved.point == key) return saved.uv;
    const auto uv = faces[face].analyzer->ValueOfUV(gp_Pnt(point.x, point.y, point.z), 1e-6);
    if (std::isfinite(uv.X()) && std::isfinite(uv.Y())) saved = {key, face, uv};
    return uv;
  }
  mutable std::vector<ProjCacheEntry> proj_cache;
  mutable uint64_t cache_hits = 0;
  mutable uint64_t cache_misses = 0;
  mutable CADProfileStats prof;
  bool prof_timing = false;
  bool chain_cache_off = false;
  struct ChainCacheKey {
    bool has_affine = false;
    int cf0 = -1;
    int cf1 = -1;
    int64_t qnx = 0, qny = 0, qnz = 0, qd = 0;
    uint64_t tol_bits = 0;
    bool operator<(const ChainCacheKey& o) const {
      return std::tie(has_affine, cf0, cf1, qnx, qny, qnz, qd, tol_bits) <
             std::tie(o.has_affine, o.cf0, o.cf1, o.qnx, o.qny, o.qnz, o.qd, o.tol_bits);
    }
  };
  struct ChainCacheEntry {
    std::vector<std::vector<CADCurveChainSegment>> chains;
    uint64_t eval_edge_cost = 0;
  };
  mutable std::mutex chain_cache_mutex;
  mutable std::map<ChainCacheKey, ChainCacheEntry> chain_cache;
  mutable CADChainCacheStats chain_stats;
  size_t smooth_seams = 0;
  size_t physical_edges = 0;
  double diagonal = 0.0;
};

CADModel3D::CADModel3D(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
CADModel3D::~CADModel3D() = default;

std::shared_ptr<const CADModel3D> CADModel3D::Load(const std::string& filename, const std::string& unit) {
  if (filename.empty() || filename == "NONE")
    throw std::invalid_argument("Empty ADAP_CAD_FILE path.");

  auto impl = std::make_unique<Impl>();
  const char* prof_env = std::getenv("SU2_NATIVE_CAD_PROFILE");
  impl->prof_timing = (prof_env && prof_env[0] == '1');
  const char* chain_off_env = std::getenv("SU2_NATIVE_CAD_CHAIN_CACHE_OFF");
  impl->chain_cache_off = (chain_off_env && chain_off_env[0] == '1');
  const std::string lower = ToLower(filename);
  std::string req_unit = ToUpper(unit.empty() ? std::string("AUTO") : unit);

  const bool is_step = (lower.size() >= 4 && lower.substr(lower.size() - 4) == ".stp") ||
                       (lower.size() >= 5 && lower.substr(lower.size() - 5) == ".step");
  const bool is_iges = (lower.size() >= 4 && lower.substr(lower.size() - 4) == ".igs") ||
                       (lower.size() >= 5 && lower.substr(lower.size() - 5) == ".iges");
  const bool is_brep = (lower.size() >= 5 && lower.substr(lower.size() - 5) == ".brep") ||
                       (lower.size() >= 4 && lower.substr(lower.size() - 4) == ".brp");

  if (req_unit == "AUTO") {
    req_unit = is_step ? DetectStepNativeUnit(filename) : "MM";
  }
  if (req_unit == "INCH" || req_unit == "INCHES") req_unit = "IN";
  if (req_unit == "METER" || req_unit == "METRE") req_unit = "M";
  impl->resolved_unit = req_unit;
  double length_unit_mm = 1.0;
  if (req_unit == "IN") length_unit_mm = 25.4;
  else if (req_unit == "FT" || req_unit == "FOOT") length_unit_mm = 304.8;
  else if (req_unit == "CM") length_unit_mm = 10.0;
  else if (req_unit == "M") length_unit_mm = 1000.0;

  if (is_step) {
    STEPControl_Reader reader;
    Interface_Static::SetCVal("xstep.cascade.unit", "MM");
    reader.SetSystemLengthUnit(1.0);
    const IFSelect_ReturnStatus status = reader.ReadFile(filename.c_str());
    if (status != IFSelect_RetDone)
      throw std::runtime_error("OpenCASCADE STEPControl_Reader failed to read: " + filename);
    reader.TransferRoots();
    impl->shape = reader.OneShape();
  } else if (is_iges) {
    IGESControl_Reader reader;
    Interface_Static::SetCVal("xstep.cascade.unit", "MM");
    const IFSelect_ReturnStatus status = reader.ReadFile(filename.c_str());
    if (status != IFSelect_RetDone)
      throw std::runtime_error("OpenCASCADE IGESControl_Reader failed to read: " + filename);
    if (const auto model = reader.IGESModel()) {
      const auto& global = model->GlobalSection();
      impl->iges_resolution = global.Resolution() * global.UnitValue() / length_unit_mm;
    }
    reader.TransferRoots();
    impl->shape = reader.OneShape();
  } else if (is_brep) {
    BRep_Builder builder;
    if (!BRepTools::Read(impl->shape, filename.c_str(), builder))
      throw std::runtime_error("OpenCASCADE BRepTools::Read failed to read: " + filename);
  } else {
    throw std::invalid_argument("Unsupported ADAP_CAD_FILE extension (expected .stp/.step/.igs/.iges/.brep): " +
                                filename);
  }

  if (impl->shape.IsNull())
    throw std::runtime_error("OpenCASCADE loaded an empty CAD shape from: " + filename);

  // Convert deterministically from OCCT internal MM to the requested/native length unit.
  if (std::abs(length_unit_mm - 1.0) > 1e-12) {
    gp_Trsf trsf;
    trsf.SetScale(gp_Pnt(0.0, 0.0, 0.0), 1.0 / length_unit_mm);
    impl->shape = BRepBuilderAPI_Transform(impl->shape, trsf, Standard_True).Shape();
  }

  TopTools_IndexedMapOfShape face_map;
  TopExp::MapShapes(impl->shape, TopAbs_FACE, face_map);
  impl->faces.reserve(size_t(face_map.Extent()));
  std::vector<int> occt_face_to_rec(size_t(face_map.Extent()) + 1, -1);
  for (int i = 1; i <= face_map.Extent(); ++i) {
    const TopoDS_Face face = TopoDS::Face(face_map(i));
    Handle(Geom_Surface) surf = BRep_Tool::Surface(face);
    if (surf.IsNull()) continue;
    FaceRecord rec;
    rec.face = face;
    rec.surface = surf;
    rec.analyzer = new ShapeAnalysis_Surface(surf);
    rec.fclass = std::make_unique<BRepTopAdaptor_FClass2d>(face, 1e-7);
    rec.adaptor = std::make_unique<BRepAdaptor_Surface>(face, Standard_False);
    BRepTools::UVBounds(face, rec.umin, rec.umax, rec.vmin, rec.vmax);
    Bnd_Box b;
    BRepBndLib::AddOptimal(face, b, Standard_False, Standard_False);
    rec.box = FromBndBox(b);
    rec.reversed = (face.Orientation() == TopAbs_REVERSED);
    rec.u_periodic = surf->IsUPeriodic();
    rec.v_periodic = surf->IsVPeriodic();
    if (rec.u_periodic) rec.u_period = surf->UPeriod();
    if (rec.v_periodic) rec.v_period = surf->VPeriod();
    if (rec.box.valid) {
      // CAD-4C: Precompute a compact 20x20 UV seed grid per face (built once at Load, ~0.1s total)
      // to seed direct damped Gauss-Newton without calling slow ShapeAnalysis_Surface::ValueOfUV.
      constexpr int kSeedN = 20;
      rec.uv_grid.reserve(size_t(kSeedN * kSeedN));
      const double du = (rec.umax - rec.umin) / double(kSeedN);
      const double dv = (rec.vmax - rec.vmin) / double(kSeedN);
      for (int iu = 0; iu < kSeedN; ++iu) {
        const double u = rec.umin + (double(iu) + 0.5) * du;
        for (int iv = 0; iv < kSeedN; ++iv) {
          const double v = rec.vmin + (double(iv) + 0.5) * dv;
          try {
            const gp_Pnt sp = surf->Value(u, v);
            const uint8_t in_t = (rec.fclass->Perform(gp_Pnt2d(u, v)) != TopAbs_OUT) ? 1 : 0;
            rec.uv_grid.push_back({{sp.X(), sp.Y(), sp.Z()}, u, v, in_t});
          } catch (const Standard_Failure&) {
          }
        }
      }
      occt_face_to_rec[size_t(i)] = int(impl->faces.size());
      impl->faces.push_back(std::move(rec));
    }
  }

  TopTools_IndexedMapOfShape vertex_map;
  TopExp::MapShapes(impl->shape, TopAbs_VERTEX, vertex_map);
  impl->vertices.reserve(size_t(vertex_map.Extent()));
  std::vector<int> occt_vertex_to_rec(size_t(vertex_map.Extent()) + 1, -1);
  for (int i = 1; i <= vertex_map.Extent(); ++i) {
    const TopoDS_Vertex vtx = TopoDS::Vertex(vertex_map(i));
    const gp_Pnt pt = BRep_Tool::Pnt(vtx);
    VertexRecord vrec;
    vrec.vertex = vtx;
    vrec.p = {pt.X(), pt.Y(), pt.Z()};
    occt_vertex_to_rec[size_t(i)] = int(impl->vertices.size());
    impl->vertices.push_back(std::move(vrec));
  }

  TopTools_IndexedDataMapOfShapeListOfShape edge_to_faces;
  TopExp::MapShapesAndAncestors(impl->shape, TopAbs_EDGE, TopAbs_FACE, edge_to_faces);
  impl->face_adj.resize(impl->faces.size());
  impl->face_vertex_adj.resize(impl->faces.size());

  TopTools_IndexedDataMapOfShapeListOfShape vertex_to_faces;
  TopExp::MapShapesAndAncestors(impl->shape, TopAbs_VERTEX, TopAbs_FACE, vertex_to_faces);
  for (int i = 1; i <= vertex_map.Extent(); ++i) {
    const int vid = occt_vertex_to_rec[size_t(i)];
    if (vid < 0 || !vertex_to_faces.Contains(vertex_map(i))) continue;
    const auto& flist = vertex_to_faces.FindFromKey(vertex_map(i));
    auto& inc = impl->vertices[size_t(vid)].incident_faces;
    for (TopTools_ListIteratorOfListOfShape it(flist); it.More(); it.Next()) {
      const int oidx = face_map.FindIndex(it.Value());
      if (oidx >= 1 && oidx <= face_map.Extent()) {
        const int ridx = occt_face_to_rec[size_t(oidx)];
        if (ridx >= 0 && std::find(inc.begin(), inc.end(), ridx) == inc.end()) inc.push_back(ridx);
      }
    }
    std::sort(inc.begin(), inc.end());
    for (size_t a = 0; a < inc.size(); ++a) {
      for (size_t b = a + 1; b < inc.size(); ++b) {
        const int fa = inc[a], fb = inc[b];
        auto& va = impl->face_vertex_adj[size_t(fa)];
        if (std::find(va.begin(), va.end(), fb) == va.end()) va.push_back(fb);
        auto& vb = impl->face_vertex_adj[size_t(fb)];
        if (std::find(vb.begin(), vb.end(), fa) == vb.end()) vb.push_back(fa);
      }
    }
  }
  for (auto& v : impl->face_vertex_adj) std::sort(v.begin(), v.end());

  auto eval_face_normal = [&](int fid, Point q, Point& out_n) -> bool {
    if (fid < 0 || size_t(fid) >= impl->faces.size()) return false;
    const auto& frec = impl->faces[size_t(fid)];
    try {
      const gp_Pnt2d uv = frec.analyzer->ValueOfUV(gp_Pnt(q.x, q.y, q.z), 1e-6);
      const double u = std::clamp(uv.X(), frec.umin, frec.umax);
      const double v = std::clamp(uv.Y(), frec.vmin, frec.vmax);
      BRepAdaptor_Surface adaptor(frec.face, Standard_False);
      BRepLProp_SLProps props(adaptor, u, v, 1, 1e-7);
      if (!props.IsNormalDefined()) return false;
      gp_Dir n = props.Normal();
      if (frec.reversed) n.Reverse();
      out_n = {n.X(), n.Y(), n.Z()};
      return NormSq(out_n) > 0.25;
    } catch (const Standard_Failure&) {
      return false;
    }
  };

  TopTools_IndexedMapOfShape edge_map;
  TopExp::MapShapes(impl->shape, TopAbs_EDGE, edge_map);
  impl->edges.reserve(size_t(edge_map.Extent()));
  for (int i = 1; i <= edge_map.Extent(); ++i) {
    const TopoDS_Edge edge = TopoDS::Edge(edge_map(i));
    if (BRep_Tool::Degenerated(edge)) continue;
    double first = 0.0, last = 0.0;
    Handle(Geom_Curve) curve = BRep_Tool::Curve(edge, first, last);
    if (curve.IsNull() || !(last > first)) continue;
    EdgeRecord rec;
    rec.edge = edge;
    rec.curve = curve;
    rec.first = first;
    rec.last = last;
    const gp_Pnt p0 = curve->Value(first);
    const gp_Pnt p1 = curve->Value(last);
    rec.p_first = {p0.X(), p0.Y(), p0.Z()};
    rec.p_last = {p1.X(), p1.Y(), p1.Z()};
    TopoDS_Vertex tv0, tv1;
    TopExp::Vertices(edge, tv0, tv1);
    if (!tv0.IsNull()) {
      const int vi = vertex_map.FindIndex(tv0);
      if (vi >= 1 && vi <= vertex_map.Extent()) rec.vertex0 = occt_vertex_to_rec[size_t(vi)];
    }
    if (!tv1.IsNull()) {
      const int vi = vertex_map.FindIndex(tv1);
      if (vi >= 1 && vi <= vertex_map.Extent()) rec.vertex1 = occt_vertex_to_rec[size_t(vi)];
    }
    Bnd_Box b;
    BRepBndLib::AddOptimal(edge, b, Standard_False, Standard_False);
    rec.box = FromBndBox(b);
    if (rec.box.valid) {
      if (edge_to_faces.Contains(edge)) {
        const auto& flist = edge_to_faces.FindFromKey(edge);
        std::vector<int> inc;
        for (TopTools_ListIteratorOfListOfShape it(flist); it.More(); it.Next()) {
          const int oidx = face_map.FindIndex(it.Value());
          if (oidx >= 1 && oidx <= face_map.Extent()) {
            const int ridx = occt_face_to_rec[size_t(oidx)];
            if (ridx >= 0 && std::find(inc.begin(), inc.end(), ridx) == inc.end()) inc.push_back(ridx);
          }
        }
        if (!inc.empty()) rec.face0 = inc[0];
        if (inc.size() >= 2) rec.face1 = inc[1];
        if (rec.face0 >= 0 && rec.face1 >= 0 && rec.face0 != rec.face1) {
          // Parameter knots from the spatial curve and both trims, including trimmed splines.
          std::vector<double> knots{first,last};
          for (double fraction : {.25,.5,.75}) knots.push_back(first+fraction*(last-first));
          const auto extend = [&](const auto& spline) {
            if (spline.IsNull()) return;
            for (int j=1; j<=spline->NbKnots(); ++j) {
              const auto t=spline->Knot(j);
              if (first < t && t < last) knots.push_back(t);
            }
          };
          auto c=curve;
          if (auto trim=Handle(Geom_TrimmedCurve)::DownCast(c)) c=trim->BasisCurve();
          extend(Handle(Geom_BSplineCurve)::DownCast(c));
          double lower[2],upper[2];
          Handle(Geom2d_Curve) uv[2];
          const int owners[]={rec.face0,rec.face1};
          for (int k=0; k<2; ++k) {
            uv[k]=BRep_Tool::CurveOnSurface(edge,impl->faces[owners[k]].face,lower[k],upper[k]);
            auto pc=uv[k];
            if (auto trim=Handle(Geom2d_TrimmedCurve)::DownCast(pc)) pc=trim->BasisCurve();
            extend(Handle(Geom2d_BSplineCurve)::DownCast(pc));
          }
          std::sort(knots.begin(),knots.end());
          knots.erase(std::unique(knots.begin(),knots.end()),knots.end());
          const bool same=BRep_Tool::SameParameter(edge);
          const auto value=[&](double t) {
            const auto q=curve->Value(t);
            Point n[2];
            for (int k=0; k<2; ++k) {
              const auto& face=impl->faces[owners[k]];
              if (same && !uv[k].IsNull() && t>=lower[k] && t<=upper[k]) {
                try {
                  const auto pos=uv[k]->Value(t);
                  BRepLProp_SLProps props(*face.adaptor,pos.X(),pos.Y(),1,1e-7);
                  if (props.IsNormalDefined()) {
                    auto normal=props.Normal();
                    if (face.reversed) normal.Reverse();
                    n[k]={normal.X(),normal.Y(),normal.Z()};
                    continue;
                  }
                } catch (const Standard_Failure&) {}
              }
              if (!eval_face_normal(owners[k],{q.X(),q.Y(),q.Z()},n[k])) return std::numeric_limits<double>::quiet_NaN();
            }
            return Dot(n[0],n[1]);
          };
          const double resolution=BRepAdaptor_Curve(edge).Resolution(BRep_Tool::Tolerance(edge));

          rec.creases = CreaseSpans(knots, resolution, value);
          rec.smooth_seam = rec.creases.empty();
          const auto connect = [&](int a, int b) {
            auto& links = impl->face_adj[a];
            auto link = std::find_if(links.begin(), links.end(), [b](const auto& item) { return item.face == b; });
            if (link == links.end()) {
              links.push_back({b, true, false, {}});
              link = links.end() - 1;
            }
            link->shared.push_back(int(impl->edges.size()));
            link->smooth &= rec.smooth_seam;
            link->regular_part |= rec.creases.size() != 1 || rec.creases.front().first > first ||
                                  rec.creases.front().second < last;
          };
          connect(rec.face0, rec.face1);
          connect(rec.face1, rec.face0);
        }
      }
      if (rec.smooth_seam) ++impl->smooth_seams;
      else ++impl->physical_edges;
      const int eid = int(impl->edges.size());
      if (rec.vertex0 >= 0) impl->vertices[size_t(rec.vertex0)].incident_edges.push_back(eid);
      if (rec.vertex1 >= 0 && rec.vertex1 != rec.vertex0)
        impl->vertices[size_t(rec.vertex1)].incident_edges.push_back(eid);
      impl->edges.push_back(std::move(rec));
    }
  }
  for (auto& vrec : impl->vertices) std::sort(vrec.incident_edges.begin(), vrec.incident_edges.end());

  if (impl->faces.empty())
    throw std::runtime_error("OpenCASCADE CAD model contains zero faces: " + filename);

  Bnd_Box full_box;
  BRepBndLib::AddOptimal(impl->shape, full_box, Standard_False, Standard_False);
  if (!full_box.IsVoid()) {
    const AABB fb = FromBndBox(full_box);
    const double dx = fb.xmax - fb.xmin, dy = fb.ymax - fb.ymin, dz = fb.zmax - fb.zmin;
    impl->diagonal = std::sqrt(dx * dx + dy * dy + dz * dz);
  }

  return std::shared_ptr<const CADModel3D>(new CADModel3D(std::move(impl)));
}

#include "CNativeCADFreeCurves3D.inc"

size_t CADModel3D::NumVertices() const { return impl_->vertices.size(); }
size_t CADModel3D::NumFaces() const { return impl_->faces.size(); }
size_t CADModel3D::NumEdges() const { return impl_->edges.size(); }
size_t CADModel3D::NumSmoothSeams() const { return impl_->smooth_seams; }
size_t CADModel3D::NumPhysicalEdges() const { return impl_->physical_edges; }
const std::string& CADModel3D::ResolvedUnit() const { return impl_->resolved_unit; }
double CADModel3D::Diagonal() const { return impl_->diagonal; }

bool CADModel3D::FacesAdjacent(int f0, int f1) const {
  if (f0 < 0 || f1 < 0 || size_t(f0) >= impl_->face_adj.size() || size_t(f1) >= impl_->face_adj.size()) return false;
  if (f0 == f1) return true;
  for (const auto& kv : impl_->face_adj[size_t(f0)])
    if (kv.face == f1) return true;
  return false;
}

bool CADModel3D::FacesSmoothAdjacent(int f0, int f1) const {
  if (f0 < 0 || f1 < 0 || size_t(f0) >= impl_->face_adj.size() || size_t(f1) >= impl_->face_adj.size()) return false;
  if (f0 == f1) return true;
  for (const auto& kv : impl_->face_adj[size_t(f0)])
    if (kv.face == f1) return kv.smooth;
  return false;
}

bool CADModel3D::FacesShareVertex(int f0, int f1) const {
  if (f0 < 0 || f1 < 0 || size_t(f0) >= impl_->face_vertex_adj.size() || size_t(f1) >= impl_->face_vertex_adj.size())
    return false;
  if (f0 == f1) return true;
  const auto& v = impl_->face_vertex_adj[size_t(f0)];
  return std::binary_search(v.begin(), v.end(), f1);
}

std::vector<int> CADModel3D::AdjacentFaces(int face_id) const {
  std::vector<int> out;
  if (face_id < 0 || size_t(face_id) >= impl_->face_adj.size()) return out;
  out.reserve(impl_->face_adj[size_t(face_id)].size());
  for (const auto& kv : impl_->face_adj[size_t(face_id)]) out.push_back(kv.face);
  std::sort(out.begin(), out.end());
  return out;
}

bool CADModel3D::FaceInRange(Point query, int face_id, double distance) const {
  if (face_id < 0 || size_t(face_id) >= impl_->faces.size()) return false;
  const auto& box = impl_->faces[size_t(face_id)].box;
  // Same allowance as the smooth-neighbor walk in ProjectLocal.
  const double radius = distance + 1e-12;
  return !box.valid || !(box.MinDistSq(query) > radius * radius * 1.0001 + 1e-18);
}

std::vector<int> CADModel3D::SmoothAdjacentFaces(int face_id) const {
  std::vector<int> out;
  if (face_id < 0 || size_t(face_id) >= impl_->face_adj.size()) return out;
  for (const auto& kv : impl_->face_adj[size_t(face_id)])
    if (kv.smooth) out.push_back(kv.face);
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<int> CADModel3D::SmoothAdjacentFaces(int face_id, Point query) const {
  auto neighbors = SmoothAdjacentFaces(face_id);
  if (face_id < 0 || size_t(face_id) >= impl_->face_adj.size()) return neighbors;
  for (const auto& link : impl_->face_adj[face_id]) {
    if (link.smooth || !link.regular_part) continue;
    double best = std::numeric_limits<double>::infinity();
    bool pass = false;
    for (int id : link.shared) {
      Point p{};
      double t, distance;
      if (!ProjectOnSpecificEdgeParam(query, id, p, t, distance)) {
        pass = false;
        break;
      }
      const bool sharp = impl_->edges[id].Sharp(t);
      if (distance < best) {
        best = distance;
        pass = !sharp;
      } else if (distance == best && sharp) {
        pass = false;
      }
    }
    if (pass) neighbors.push_back(link.face);
  }
  std::sort(neighbors.begin(), neighbors.end());
  return neighbors;
}

std::vector<int> CADModel3D::VertexAdjacentFaces(int face_id) const {
  if (face_id < 0 || size_t(face_id) >= impl_->face_vertex_adj.size()) return {};
  return impl_->face_vertex_adj[size_t(face_id)];
}

bool CADModel3D::EdgeIsSmoothSeam(int edge_id) const {
  if (edge_id < 0 || size_t(edge_id) >= impl_->edges.size()) return false;
  return impl_->edges[size_t(edge_id)].smooth_seam;
}

std::pair<int, int> CADModel3D::EdgeFaces(int edge_id) const {
  if (edge_id < 0 || size_t(edge_id) >= impl_->edges.size()) return {-1, -1};
  const auto& e = impl_->edges[size_t(edge_id)];
  return {e.face0, e.face1};
}

std::pair<int, int> CADModel3D::EdgeVertices(int edge_id) const {
  if (edge_id < 0 || size_t(edge_id) >= impl_->edges.size()) return {-1, -1};
  const auto& e = impl_->edges[size_t(edge_id)];
  return {e.vertex0, e.vertex1};
}

std::pair<double, double> CADModel3D::EdgeParamBounds(int edge_id) const {
  if (edge_id < 0 || size_t(edge_id) >= impl_->edges.size()) return {0.0, 0.0};
  const auto& e = impl_->edges[size_t(edge_id)];
  return {e.first, e.last};
}

std::vector<int> CADModel3D::VertexIncidentEdges(int vertex_id) const {
  if (vertex_id < 0 || size_t(vertex_id) >= impl_->vertices.size()) return {};
  return impl_->vertices[size_t(vertex_id)].incident_edges;
}

std::vector<int> CADModel3D::VertexIncidentFaces(int vertex_id) const {
  if (vertex_id < 0 || size_t(vertex_id) >= impl_->vertices.size()) return {};
  return impl_->vertices[size_t(vertex_id)].incident_faces;
}

std::vector<int> CADModel3D::FaceIncidentEdges(int face_id) const {
  std::vector<int> out;
  if (face_id < 0 || size_t(face_id) >= impl_->faces.size()) return out;
  for (size_t eid = 0; eid < impl_->edges.size(); ++eid) {
    const auto& e = impl_->edges[eid];
    if (e.face0 == face_id || e.face1 == face_id) out.push_back(int(eid));
  }
  return out;
}

bool CADModel3D::EdgePeriodicity(int edge_id, bool& periodic, double& period) const {
  periodic = false;
  period = 0.0;
  if (edge_id < 0 || size_t(edge_id) >= impl_->edges.size()) return false;
  const auto& rec = impl_->edges[size_t(edge_id)];
  if (rec.curve.IsNull()) return false;
  try {
    if (rec.curve->IsPeriodic()) {
      const double p = rec.curve->Period();
      if (p > 0.0 && std::isfinite(p)) {
        periodic = true;
        period = p;
      }
    }
    return true;
  } catch (const Standard_Failure&) {
    return false;
  }
}

bool CADModel3D::EvaluateVertex(int vertex_id, Point& point) const {
  if (vertex_id < 0 || size_t(vertex_id) >= impl_->vertices.size()) return false;
  point = impl_->vertices[size_t(vertex_id)].p;
  return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

bool CADModel3D::EvaluateEdge(int edge_id, double t, Point& point, Point& tangent) const {
  if (edge_id < 0 || size_t(edge_id) >= impl_->edges.size()) return false;
  const auto& rec = impl_->edges[size_t(edge_id)];
  try {
    const double tc = std::clamp(t, rec.first, rec.last);
    gp_Pnt p;
    gp_Vec d1;
    rec.curve->D1(tc, p, d1);
    point = {p.X(), p.Y(), p.Z()};
    const double len = d1.Magnitude();
    if (len > 1e-30 && std::isfinite(len)) {
      tangent = {d1.X() / len, d1.Y() / len, d1.Z() / len};
    } else {
      tangent = {0.0, 0.0, 0.0};
    }
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
  } catch (const Standard_Failure&) {
    return false;
  }
}

bool CADModel3D::FacePeriodicity(int face_id, bool& u_periodic, double& u_period, bool& v_periodic,
                                 double& v_period) const {
  u_periodic = v_periodic = false;
  u_period = v_period = 0.0;
  if (face_id < 0 || size_t(face_id) >= impl_->faces.size()) return false;
  const auto& rec = impl_->faces[size_t(face_id)];
  if (!rec.adaptor) return false;
  try {
    u_periodic = rec.adaptor->IsUPeriodic();
    if (u_periodic) u_period = rec.adaptor->UPeriod();
    v_periodic = rec.adaptor->IsVPeriodic();
    if (v_periodic) v_period = rec.adaptor->VPeriod();
    return true;
  } catch (...) {
    u_periodic = v_periodic = false;
    u_period = v_period = 0.0;
    return false;
  }
}

CADProjection CADModel3D::EvaluateFace(int face_id, double u, double v, bool with_curvature,
                                       bool need_normal) const {
  ++impl_->prof.eval_face_calls;
  CADProjection out;
  if (face_id < 0 || size_t(face_id) >= impl_->faces.size()) return out;
  const auto& rec = impl_->faces[size_t(face_id)];
  try {
    const double uc = std::clamp(u, rec.umin, rec.umax);
    const double vc = std::clamp(v, rec.vmin, rec.vmax);
    const gp_Pnt sp = rec.surface->Value(uc, vc);
    out.point = {sp.X(), sp.Y(), sp.Z()};
    out.u = uc;
    out.v = vc;
    out.distance = 0.0;
    out.face_id = face_id;
    out.in_trim = (rec.fclass->Perform(gp_Pnt2d(uc, vc)) != TopAbs_OUT);
    out.valid = std::isfinite(out.point.x) && std::isfinite(out.point.y) && std::isfinite(out.point.z);
    if (out.valid && (need_normal || with_curvature)) {
      BRepLProp_SLProps props(*rec.adaptor, uc, vc, with_curvature ? 2 : 1, 1e-7);
      if (props.IsNormalDefined()) {
        gp_Dir n = props.Normal();
        if (rec.reversed) n.Reverse();
        out.normal = {n.X(), n.Y(), n.Z()};
        if (with_curvature && props.IsCurvatureDefined()) {
          // Exact signed principal curvatures computed directly from first and second fundamental forms
          // with respect to the oriented normal out.normal (+ convex into fluid, - concave into fluid),
          // independent of OCCT internal sign conventions and face reversal.
          const gp_Vec d1u = props.D1U();
          const gp_Vec d1v = props.D1V();
          const gp_Vec d2u = props.D2U();
          const gp_Vec d2v = props.D2V();
          const gp_Vec duv = props.DUV();
          const gp_Vec nv(n.X(), n.Y(), n.Z());
          const double E = d1u.Dot(d1u);
          const double F = d1u.Dot(d1v);
          const double G = d1v.Dot(d1v);
          const double detI = E * G - F * F;
          if (detI > 1e-24 && std::isfinite(detI)) {
            const double L = -nv.Dot(d2u);
            const double M = -nv.Dot(duv);
            const double N = -nv.Dot(d2v);
            const double H = (E * N - 2.0 * F * M + G * L) / (2.0 * detI);
            const double K = (L * N - M * M) / detI;
            const double disc = std::sqrt(std::max(0.0, H * H - K));
            out.k1 = H + disc;
            out.k2 = H - disc;
            gp_Dir d1, d2;
            props.CurvatureDirections(d1, d2);
            out.d1 = {d1.X(), d1.Y(), d1.Z()};
            out.d2 = {d2.X(), d2.Y(), d2.Z()};
            out.has_curvature = std::isfinite(out.k1) && std::isfinite(out.k2);
          }
        }
      }
    }
  } catch (const Standard_Failure&) {
    out.valid = false;
  }
  return out;
}

namespace {

inline double WrapOrClampUV(double val, double lo, double hi, bool periodic, double period) {
  if (periodic && period > 1e-12) {
    while (val < lo - 1e-12) val += period;
    while (val > hi + 1e-12) val -= period;
  }
  return std::clamp(val, lo, hi);
}

inline bool FindNearestUVSeed(const FaceRecord& rec, Point query, double& u_out, double& v_out) {
  if (rec.uv_grid.empty()) {
    u_out = 0.5 * (rec.umin + rec.umax);
    v_out = 0.5 * (rec.vmin + rec.vmax);
    return false;
  }
  double best_in_d2 = std::numeric_limits<double>::infinity();
  size_t best_in = rec.uv_grid.size();
  double best_any_d2 = std::numeric_limits<double>::infinity();
  size_t best_any = 0;
  for (size_t i = 0; i < rec.uv_grid.size(); ++i) {
    const auto& s = rec.uv_grid[i];
    const double dx = s.p.x - query.x;
    const double dy = s.p.y - query.y;
    const double dz = s.p.z - query.z;
    const double d2 = dx * dx + dy * dy + dz * dz;
    if (d2 < best_any_d2) {
      best_any_d2 = d2;
      best_any = i;
    }
    if (s.in_trim && d2 < best_in_d2) {
      best_in_d2 = d2;
      best_in = i;
    }
  }
  const size_t pick = (best_in < rec.uv_grid.size()) ? best_in : best_any;
  u_out = rec.uv_grid[pick].u;
  v_out = rec.uv_grid[pick].v;
  return true;
}

inline bool NewtonProjectOnFace(const FaceRecord& rec, Point query, double u0, double v0,
                                double& u_out, double& v_out, Point& p_out, double& dist_out,
                                bool& converged_interior) {
  converged_interior = false;
  double u = WrapOrClampUV(u0, rec.umin, rec.umax, rec.u_periodic, rec.u_period);
  double v = WrapOrClampUV(v0, rec.vmin, rec.vmax, rec.v_periodic, rec.v_period);
  try {
    gp_Pnt P;
    gp_Vec D1U, D1V;
    rec.surface->D1(u, v, P, D1U, D1V);
    double rx = P.X() - query.x;
    double ry = P.Y() - query.y;
    double rz = P.Z() - query.z;
    double d2 = rx * rx + ry * ry + rz * rz;
    double lam_mult = 1e-12;

    for (int iter = 0; iter < 14; ++iter) {
      const double g00 = D1U.X() * D1U.X() + D1U.Y() * D1U.Y() + D1U.Z() * D1U.Z();
      const double g01 = D1U.X() * D1V.X() + D1U.Y() * D1V.Y() + D1U.Z() * D1V.Z();
      const double g11 = D1V.X() * D1V.X() + D1V.Y() * D1V.Y() + D1V.Z() * D1V.Z();
      const double b0 = -(D1U.X() * rx + D1U.Y() * ry + D1U.Z() * rz);
      const double b1 = -(D1V.X() * rx + D1V.Y() * ry + D1V.Z() * rz);
      const double diag_scale = g00 + g11;
      if (!(diag_scale > 1e-30) || !std::isfinite(diag_scale)) break;

      // CAD-4C: Projected-gradient (KKT) optimality check so UV-boundary constrained minima
      // are recognized as converged instead of triggering slow OCCT ValueOfUV fallbacks.
      double pb0 = b0;
      double pb1 = b1;
      if (!rec.u_periodic) {
        if (u <= rec.umin + 1e-12 && pb0 < 0.0) pb0 = 0.0;
        if (u >= rec.umax - 1e-12 && pb0 > 0.0) pb0 = 0.0;
      }
      if (!rec.v_periodic) {
        if (v <= rec.vmin + 1e-12 && pb1 < 0.0) pb1 = 0.0;
        if (v >= rec.vmax - 1e-12 && pb1 > 0.0) pb1 = 0.0;
      }
      const double t_err = std::sqrt((g00 > 1e-30 ? (pb0 * pb0) / g00 : 0.0) +
                                     (g11 > 1e-30 ? (pb1 * pb1) / g11 : 0.0));
      if (t_err <= 1e-6) {
        converged_interior = true;
        break;
      }

      bool accepted = false;
      double step3d_sq = 0.0;
      for (int damp_try = 0; damp_try < 3 && !accepted; ++damp_try) {
        const double lam = lam_mult * diag_scale + 1e-24;
        const double a00 = g00 + lam;
        const double a11 = g11 + lam;
        const double det = a00 * a11 - g01 * g01;
        if (!(det > 1e-30) || !std::isfinite(det)) {
          lam_mult *= 100.0;
          continue;
        }
        const double du = (a11 * b0 - g01 * b1) / det;
        const double dv = (a00 * b1 - g01 * b0) / det;
        if (!std::isfinite(du) || !std::isfinite(dv)) {
          lam_mult *= 100.0;
          continue;
        }
        double alpha = 1.0;
        for (int ls = 0; ls < 5; ++ls) {
          const double un = WrapOrClampUV(u + alpha * du, rec.umin, rec.umax, rec.u_periodic, rec.u_period);
          const double vn = WrapOrClampUV(v + alpha * dv, rec.vmin, rec.vmax, rec.v_periodic, rec.v_period);
          const gp_Pnt Pn = rec.surface->Value(un, vn);
          const double nrx = Pn.X() - query.x;
          const double nry = Pn.Y() - query.y;
          const double nrz = Pn.Z() - query.z;
          const double d2n = nrx * nrx + nry * nry + nrz * nrz;
          if (std::isfinite(d2n) && d2n <= d2) {
            const double sx = Pn.X() - P.X();
            const double sy = Pn.Y() - P.Y();
            const double sz = Pn.Z() - P.Z();
            step3d_sq = sx * sx + sy * sy + sz * sz;
            u = un;
            v = vn;
            P = Pn;
            rx = nrx;
            ry = nry;
            rz = nrz;
            d2 = d2n;
            accepted = true;
            lam_mult = std::max(1e-12, lam_mult * 0.25);
            break;
          }
          alpha *= 0.5;
        }
        if (!accepted) lam_mult *= 100.0;
      }
      if (!accepted || step3d_sq <= 1e-18) break;
      rec.surface->D1(u, v, P, D1U, D1V);
      rx = P.X() - query.x;
      ry = P.Y() - query.y;
      rz = P.Z() - query.z;
      d2 = rx * rx + ry * ry + rz * rz;
    }

    u_out = u;
    v_out = v;
    p_out = {P.X(), P.Y(), P.Z()};
    dist_out = std::sqrt(std::max(0.0, d2));
    return std::isfinite(dist_out);
  } catch (const Standard_Failure&) {
    return false;
  }
}

}  // namespace

CADProjection CADModel3D::ProjectOnSpecificFace(Point query, int face_id, bool with_curvature,
                                                bool need_normal) const {
  CADProjection out;
  if (face_id < 0 || size_t(face_id) >= impl_->faces.size()) return out;
  const auto& rec = impl_->faces[size_t(face_id)];
  try {
    // CAD-4C: Fast global UV-grid seed + monotone damped Gauss-Newton (~6 us vs ~88 ms for OCCT ValueOfUV).
    double u_seed = 0.5 * (rec.umin + rec.umax);
    double v_seed = 0.5 * (rec.vmin + rec.vmax);
    FindNearestUVSeed(rec, query, u_seed, v_seed);
    double u = u_seed, v = v_seed, dist = std::numeric_limits<double>::infinity();
    Point pt{};
    bool conv_int = false;
    bool ok = NewtonProjectOnFace(rec, query, u_seed, v_seed, u, v, pt, dist, conv_int);
    bool in_trim = ok && (rec.fclass->Perform(gp_Pnt2d(u, v)) != TopAbs_OUT);

    // Rare fallback to OCCT ValueOfUV only if Newton genuinely failed to reach a KKT minimum.
    // Note: OCCT ValueOfUV ignores trim wires, so calling it for out-of-trim converged points is wasteful.
    if (!ok || (!conv_int && dist > 1e-4)) {
      const gp_Pnt2d uv = impl_->GlobalUV(face_id, query);
      const double u2 = std::clamp(uv.X(), rec.umin, rec.umax);
      const double v2 = std::clamp(uv.Y(), rec.vmin, rec.vmax);
      const gp_Pnt sp2 = rec.surface->Value(u2, v2);
      const Point pt2{sp2.X(), sp2.Y(), sp2.Z()};
      const double d2 = Norm(Sub(query, pt2));
      const bool in2 = std::isfinite(d2) && (rec.fclass->Perform(gp_Pnt2d(u2, v2)) != TopAbs_OUT);
      const bool take2 = !ok || (in2 && (!in_trim || d2 < dist - 1e-12)) || (!in_trim && !in2 && d2 < dist - 1e-12);
      if (take2 && std::isfinite(d2)) {
        u = u2;
        v = v2;
        pt = pt2;
        dist = d2;
        in_trim = in2;
        ok = true;
      }
    }
    if (!ok) return out;
    out.point = pt;
    out.u = u;
    out.v = v;
    out.distance = dist;
    out.face_id = face_id;
    out.in_trim = in_trim;
    out.valid = std::isfinite(out.distance);

    if (need_normal || with_curvature) {
      BRepLProp_SLProps props(*rec.adaptor, u, v, with_curvature ? 2 : 1, 1e-7);
      if (props.IsNormalDefined()) {
        gp_Dir n = props.Normal();
        if (rec.reversed) n.Reverse();
        out.normal = {n.X(), n.Y(), n.Z()};
        if (with_curvature && props.IsCurvatureDefined()) {
          // Exact signed principal curvatures computed directly from first and second fundamental forms
          // with respect to the oriented normal out.normal (+ convex into fluid, - concave into fluid),
          // independent of OCCT internal sign conventions and face reversal.
          const gp_Vec d1u = props.D1U();
          const gp_Vec d1v = props.D1V();
          const gp_Vec d2u = props.D2U();
          const gp_Vec d2v = props.D2V();
          const gp_Vec duv = props.DUV();
          const gp_Vec nv(n.X(), n.Y(), n.Z());
          const double E = d1u.Dot(d1u);
          const double F = d1u.Dot(d1v);
          const double G = d1v.Dot(d1v);
          const double detI = E * G - F * F;
          if (detI > 1e-24 && std::isfinite(detI)) {
            const double L = -nv.Dot(d2u);
            const double M = -nv.Dot(duv);
            const double N = -nv.Dot(d2v);
            const double H = (E * N - 2.0 * F * M + G * L) / (2.0 * detI);
            const double K = (L * N - M * M) / detI;
            const double disc = std::sqrt(std::max(0.0, H * H - K));
            out.k1 = H + disc;
            out.k2 = H - disc;
            gp_Dir d1, d2;
            props.CurvatureDirections(d1, d2);
            out.d1 = {d1.X(), d1.Y(), d1.Z()};
            out.d2 = {d2.X(), d2.Y(), d2.Z()};
            out.has_curvature = std::isfinite(out.k1) && std::isfinite(out.k2);
          }
        }
      }
    }
  } catch (const Standard_Failure&) {
    out.valid = false;
  }
  return out;
}

CADProjection CADModel3D::ProjectOnFaceWithGuess(Point query, int face_id, double u_guess, double v_guess,
                                                 bool need_normal) const {
  CADProjection out;
  if (face_id < 0 || size_t(face_id) >= impl_->faces.size()) return out;
  const auto& rec = impl_->faces[size_t(face_id)];
  try {
    // CAD-4C: Direct monotone damped Gauss-Newton from (u_guess, v_guess) (~5 us vs ~5.2 ms for OCCT NextValueOfUV).
    double u = u_guess, v = v_guess, dist = std::numeric_limits<double>::infinity();
    Point pt{};
    bool conv_int = false;
    bool ok = NewtonProjectOnFace(rec, query, u_guess, v_guess, u, v, pt, dist, conv_int);
    bool in_trim = ok && (rec.fclass->Perform(gp_Pnt2d(u, v)) != TopAbs_OUT);

    // If local Newton did not reach a KKT minimum, retry from the precomputed UV seed grid (~6 us).
    if (!ok || (!conv_int && dist > 1e-4)) {
      double u_seed = 0.5 * (rec.umin + rec.umax);
      double v_seed = 0.5 * (rec.vmin + rec.vmax);
      if (FindNearestUVSeed(rec, query, u_seed, v_seed)) {
        double u2 = u_seed, v2 = v_seed, d2 = std::numeric_limits<double>::infinity();
        Point pt2{};
        bool conv2 = false;
        if (NewtonProjectOnFace(rec, query, u_seed, v_seed, u2, v2, pt2, d2, conv2)) {
          const bool in2 = (rec.fclass->Perform(gp_Pnt2d(u2, v2)) != TopAbs_OUT);
          const bool take2 = !ok || (in2 && (!in_trim || d2 < dist - 1e-12)) || (!in_trim && !in2 && d2 < dist - 1e-12);
          if (take2) {
            u = u2;
            v = v2;
            pt = pt2;
            dist = d2;
            in_trim = in2;
            ok = true;
          }
        }
      }
    }
    if (!ok) return out;
    out.point = pt;
    out.u = u;
    out.v = v;
    out.distance = dist;
    out.face_id = face_id;
    out.in_trim = in_trim;
    out.valid = std::isfinite(out.distance);
    if (need_normal) {
      BRepLProp_SLProps props(*rec.adaptor, u, v, 1, 1e-7);
      if (props.IsNormalDefined()) {
        gp_Dir n = props.Normal();
        if (rec.reversed) n.Reverse();
        out.normal = {n.X(), n.Y(), n.Z()};
      }
    }
  } catch (const Standard_Failure&) {
    out.valid = false;
  }
  return out;
}

CADProjection CADModel3D::ProjectToFace(Point query, int hint_face, const Point* ref_normal,
                                        double max_dist, bool require_in_trim) const {
  return ProjectToSelectedFace(query, hint_face, ref_normal, max_dist, require_in_trim, {});
}

CADProjection CADModel3D::ProjectToSelectedFace(Point query, int hint_face, const Point* ref_normal,
                                                double max_dist, bool require_in_trim,
                                                const std::vector<uint8_t>& selected) const {
  ++impl_->prof.proj_to_face_calls;
  const bool do_t = impl_->prof_timing;
  const auto t0_p2f = do_t ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
  struct P2FTimer {
    bool on;
    std::chrono::steady_clock::time_point t0;
    double& acc;
    ~P2FTimer() {
      if (on) acc += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    }
  } p2f_timer{do_t, t0_p2f, impl_->prof.t_proj_to_face};
  CADProjection best;
  best.distance = max_dist;
  const bool need_n = (ref_normal != nullptr);

  auto accept_better = [&](const CADProjection& cand) -> bool {
    if (!cand.valid) return false;
    if (require_in_trim && !cand.in_trim) return false;
    const bool strictly_closer = (cand.distance < best.distance - 1e-12);
    const bool tied_smaller_id =
        (std::abs(cand.distance - best.distance) <= 1e-12 && (!best.valid || cand.face_id < best.face_id));
    if (!strictly_closer && !tied_smaller_id) return false;
    if (ref_normal && NormSq(cand.normal) > 0.25 && NormSq(*ref_normal) > 0.25) {
      const double align = std::abs(Dot(cand.normal, *ref_normal));
      // Reject opposite/orthogonal side on thin walls unless it is strictly much closer.
      if (align < 0.25 && best.valid && cand.distance > 0.25 * best.distance) return false;
    }
    return true;
  };

  if (hint_face >= 0 && size_t(hint_face) < impl_->faces.size() &&
      (selected.empty() || selected[size_t(hint_face)]) &&
      (!require_in_trim || FaceInRange(query, hint_face, max_dist))) {
    // CAD-7E: Use hint_face strictly as an initial upper-bound candidate to tighten AABB branch-and-bound
    // pruning — never early-return before checking other faces whose AABB could be closer.
    const auto cand = ProjectOnSpecificFace(query, hint_face, false, need_n);
    if (accept_better(cand)) best = cand;
  }

  // Sort candidate faces by (AABB lower-bound distance, face_id) for deterministic branch-and-bound pruning.
  std::vector<std::pair<double, int>> order;
  order.reserve(impl_->faces.size());
  const double max_d2 = best.valid
                            ? ((best.distance + 1e-12) * (best.distance + 1e-12) * 1.0001 + 1e-18)
                            : (max_dist < 1e15 ? max_dist * max_dist : std::numeric_limits<double>::infinity());
  for (size_t i = 0; i < impl_->faces.size(); ++i) {
    if (int(i) == hint_face || (!selected.empty() && !selected[i])) continue;
    const double d2 = impl_->faces[i].box.MinDistSq(query);
    if (d2 <= max_d2) order.emplace_back(d2, int(i));
  }
  std::sort(order.begin(), order.end());

  for (const auto& [d2, fid] : order) {
    if (best.valid && d2 > (best.distance + 1e-12) * (best.distance + 1e-12) * 1.0001 + 1e-18) break;
    const auto cand = ProjectOnSpecificFace(query, fid, false, need_n);
    if (accept_better(cand)) best = cand;
  }
  return best;
}

bool CADModel3D::ProjectOnSpecificEdgeParam(Point query, int edge_id, Point& projected, double& t,
                                            double& dist) const {
  if (edge_id < 0 || size_t(edge_id) >= impl_->edges.size()) return false;
  const auto& rec = impl_->edges[size_t(edge_id)];
  Point best_p = rec.p_first;
  double best_t = rec.first;
  double best_d = Norm(Sub(query, rec.p_first));
  const double d_last = Norm(Sub(query, rec.p_last));
  if (d_last < best_d) {
    best_d = d_last;
    best_p = rec.p_last;
    best_t = rec.last;
  }
  try {
    GeomAPI_ProjectPointOnCurve proj(gp_Pnt(query.x, query.y, query.z), rec.curve, rec.first, rec.last);
    if (proj.NbPoints() > 0) {
      const gp_Pnt p = proj.NearestPoint();
      const Point cand{p.X(), p.Y(), p.Z()};
      const double cd = Norm(Sub(query, cand));
      if (cd < best_d) {
        best_d = cd;
        best_p = cand;
        best_t = std::clamp(proj.LowerDistanceParameter(), rec.first, rec.last);
      }
    }
  } catch (const Standard_Failure&) {
    // Endpoint fallback already populated.
  }
  projected = best_p;
  t = best_t;
  dist = best_d;
  return std::isfinite(dist);
}

bool CADModel3D::ProjectOnSpecificEdge(Point query, int edge_id, Point& projected, double& dist) const {
  double t = 0.0;
  return ProjectOnSpecificEdgeParam(query, edge_id, projected, t, dist);
}

double CADModel3D::TrimDistance(Point query, int face_id, double limit, SU2NativeGeometry::AtlasBudget* budget) const {
  double best = std::numeric_limits<double>::infinity();
  if (face_id < 0 || size_t(face_id) >= impl_->faces.size() || !std::isfinite(limit) || limit < 0 ||
      !std::isfinite(query.x) || !std::isfinite(query.y) || !std::isfinite(query.z)) return best;
  for (size_t i = 0; i < impl_->edges.size(); ++i) {
    const auto& edge = impl_->edges[i];
    if (edge.face0 != face_id && edge.face1 != face_id) continue;
    if (edge.box.MinDistSq(query) > limit * limit) continue;
    if (budget && !budget->ChargeWork()) throw std::length_error("CAD trim query work exhausted.");
    Point projected{};
    double distance;
    if (ProjectOnSpecificEdge(query, int(i), projected, distance) && distance <= limit) {
      best = distance;
      limit = distance;
    }
  }
  return best;
}

bool CADModel3D::ProjectOnEdgeInInterval(Point query, int edge_id, double t0, double t1, Point& projected, double& t,
                                         double& dist) const {
  if (edge_id < 0 || size_t(edge_id) >= impl_->edges.size()) return false;
  if (!std::isfinite(t0) || !std::isfinite(t1)) return false;
  const double lo = std::min(t0, t1);
  const double hi = std::max(t0, t1);
  const double span = hi - lo;
  if (!(span > 1e-12)) return false;
  const auto& rec = impl_->edges[size_t(edge_id)];
  if (rec.curve.IsNull()) return false;
  const double eps = 1e-4 * span;
  const double a_in = lo + eps;
  const double b_in = hi - eps;
  if (!(a_in < b_in)) return false;

  // 1. Constrained OCCT projection on [a_in, b_in] (respects non-uniform NURBS parameterizations).
  double best_t = 0.0;
  Point best_p{};
  double best_d = std::numeric_limits<double>::infinity();
  try {
    GeomAPI_ProjectPointOnCurve proj(gp_Pnt(query.x, query.y, query.z), rec.curve, a_in, b_in);
    if (proj.NbPoints() > 0) {
      const double ct = proj.LowerDistanceParameter();
      if (ct > lo && ct < hi) {
        const gp_Pnt p = proj.NearestPoint();
        const Point cand{p.X(), p.Y(), p.Z()};
        const double cd = Norm(Sub(query, cand));
        if (std::isfinite(cd) && cd < best_d) {
          best_d = cd;
          best_t = ct;
          best_p = cand;
        }
      }
    }
  } catch (const Standard_Failure&) {
    // Fall through to deterministic bracketed search strictly inside (lo, hi).
  }

  // 2. Deterministic golden-section refinement strictly inside [a_in, b_in] when OCCT did not return an interior hit.
  if (!std::isfinite(best_d)) {
    auto eval_d = [&](double tv, Point& pv) -> double {
      Point tan{};
      if (!EvaluateEdge(edge_id, tv, pv, tan)) return std::numeric_limits<double>::infinity();
      return Norm(Sub(query, pv));
    };
    // Coarse 8-sample bracket to avoid local minima on curved/non-uniform spans.
    double best_s = 0.5 * (a_in + b_in);
    Point sp{};
    double best_sd = eval_d(best_s, sp);
    for (int k = 1; k < 8; ++k) {
      const double tv = a_in + (b_in - a_in) * (double(k) / 8.0);
      Point cp{};
      const double cd = eval_d(tv, cp);
      if (cd < best_sd) {
        best_sd = cd;
        best_s = tv;
        sp = cp;
      }
    }
    const double h = (b_in - a_in) / 8.0;
    double gl = std::max(a_in, best_s - h);
    double gr = std::min(b_in, best_s + h);
    constexpr double kInvPhi = 0.6180339887498949;
    double c1 = gr - kInvPhi * (gr - gl);
    double c2 = gl + kInvPhi * (gr - gl);
    Point p1{}, p2{};
    double d1 = eval_d(c1, p1), d2 = eval_d(c2, p2);
    for (int it = 0; it < 28; ++it) {
      if (d1 < d2) {
        gr = c2;
        c2 = c1;
        d2 = d1;
        p2 = p1;
        c1 = gr - kInvPhi * (gr - gl);
        d1 = eval_d(c1, p1);
      } else {
        gl = c1;
        c1 = c2;
        d1 = d2;
        p1 = p2;
        c2 = gl + kInvPhi * (gr - gl);
        d2 = eval_d(c2, p2);
      }
    }
    if (d1 <= d2 && std::isfinite(d1)) {
      best_t = c1;
      best_p = p1;
      best_d = d1;
    } else if (std::isfinite(d2)) {
      best_t = c2;
      best_p = p2;
      best_d = d2;
    }
  }
  if (!std::isfinite(best_d) || !(best_t > lo && best_t < hi)) return false;
  Point tan{};
  if (!EvaluateEdge(edge_id, best_t, best_p, tan)) return false;
  projected = best_p;
  t = best_t;
  dist = Norm(Sub(query, best_p));
  return std::isfinite(dist);
}

int CADModel3D::ProjectToAnyEdgeParam(Point query, double max_dist, Point& projected, double& t, double& dist,
                                      bool physical_only) const {
  return ProjectToSelectedEdge(query, max_dist, projected, t, dist, physical_only, {});
}

int CADModel3D::ProjectToSelectedEdge(Point query, double max_dist, Point& projected, double& t, double& dist,
                                      bool physical_only, const std::vector<int>& support) const {
  int best_id = -1;
  double best_d = max_dist;
  double best_t = 0.0;
  Point best_p{};

  std::vector<std::pair<double, int>> order;
  const double max_d2 = max_dist * max_dist;
  for (size_t i = 0; i < impl_->edges.size(); ++i) {
    if ((!support.empty() && support[i] < 0) || (physical_only && impl_->edges[i].smooth_seam)) continue;
    const double d2 = impl_->edges[i].box.MinDistSq(query);
    if (d2 <= max_d2) order.emplace_back(d2, int(i));
  }
  std::sort(order.begin(), order.end());

  for (const auto& [d2, eid] : order) {
    if (best_id >= 0 && d2 > best_d * best_d * 1.0001 + 1e-18) break;
    Point cand_p{};
    double cand_t = 0.0, cand_d = 0.0;
    if (ProjectOnSpecificEdgeParam(query, eid, cand_p, cand_t, cand_d) &&
        (!physical_only || impl_->edges[eid].Sharp(cand_t)) &&
        (cand_d < best_d - 1e-12 || (std::abs(cand_d - best_d) <= 1e-12 && (best_id < 0 || eid < best_id)))) {
      best_d = cand_d;
      best_p = cand_p;
      best_t = cand_t;
      best_id = eid;
    }
  }
  if (best_id >= 0) {
    projected = best_p;
    t = best_t;
    dist = best_d;
  }
  return best_id;
}

int CADModel3D::ProjectToAnyEdge(Point query, double max_dist, Point& projected, double& dist) const {
  double t = 0.0;
  return ProjectToAnyEdgeParam(query, max_dist, projected, t, dist, false);
}

int CADModel3D::ProjectToAnyVertex(Point query, double max_dist, Point& projected, double& dist) const {
  int best_id = -1;
  double best_d = max_dist;
  Point best_p{};
  for (size_t i = 0; i < impl_->vertices.size(); ++i) {
    const double d = Norm(Sub(query, impl_->vertices[i].p));
    if (d <= max_dist &&
        (d < best_d - 1e-12 || (std::abs(d - best_d) <= 1e-12 && (best_id < 0 || int(i) < best_id)))) {
      best_d = d;
      best_p = impl_->vertices[i].p;
      best_id = int(i);
    }
  }
  if (best_id >= 0) {
    projected = best_p;
    dist = best_d;
  }
  return best_id;
}

CADProjection CADModel3D::ProjectLocal(Point query, const CADEntityAssociation& hint, double max_dist,
                                       const Point* ref_normal, bool allow_smooth_seam_cross) const {
  ++impl_->prof.proj_local_calls;
  const bool need_n = (ref_normal != nullptr);
  if (need_n) ++impl_->prof.ref_normal_bypass;
  const bool do_t = impl_->prof_timing;
  auto now_tp = [&]() { return do_t ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{}; };
  auto add_dt = [&](double& acc, std::chrono::steady_clock::time_point t0) {
    if (do_t) acc += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  };
  // L1 direct-mapped cache for ref_normal == nullptr queries (Samples / EntityFaceError / repeated edge midpoints).
  // The radius can change the winning face even when both projections succeed.
  const bool use_cache = !need_n;
  std::array<uint64_t, 3> pkey{};
  uint64_t chash = 14695981039346656037ULL;
  size_t cslot = 0;
  const uint8_t cflags = uint8_t(allow_smooth_seam_cross ? 1 : 0);
  auto double_bits = [](double x) -> uint64_t {
    if (x == 0.0) x = 0.0;  // normalize -0.0
    uint64_t b = 0;
    std::memcpy(&b, &x, sizeof(b));
    return b;
  };
  const uint64_t hu_bits = double_bits(hint.u);
  const uint64_t hv_bits = double_bits(hint.v);
  if (use_cache) {
    if (impl_->proj_cache.empty()) impl_->proj_cache.resize(Impl::kProjCacheSize);
    pkey = CanonicalPointKey(query);
    auto mix = [&](uint64_t v) {
      chash ^= v;
      chash *= 1099511628211ULL;
    };
    mix(pkey[0]);
    mix(pkey[1]);
    mix(pkey[2]);
    mix(uint64_t(hint.dim));
    mix(uint64_t(uint32_t(hint.entity_id)));
    mix(hu_bits);
    mix(hv_bits);
    mix(double_bits(max_dist));
    mix(uint64_t(cflags));
    cslot = size_t(chash & (Impl::kProjCacheSize - 1));
    const auto& ent = impl_->proj_cache[cslot];
    if (ent.occupied && ent.hash == chash && ent.pkey == pkey && ent.hint_dim == int(hint.dim) &&
        ent.hint_id == hint.entity_id && ent.hint_u_bits == hu_bits && ent.hint_v_bits == hv_bits &&
        ent.max_dist == max_dist && ent.flags == cflags) {
      ++impl_->cache_hits;
      return ent.result;
    }
    ++impl_->cache_misses;
  }

  auto store_cache = [&](const CADProjection& res) -> CADProjection {
    if (use_cache && !impl_->proj_cache.empty()) {
      auto& ent = impl_->proj_cache[cslot];
      ent.hash = chash;
      ent.pkey = pkey;
      ent.hint_dim = int(hint.dim);
      ent.hint_id = hint.entity_id;
      ent.hint_u_bits = hu_bits;
      ent.hint_v_bits = hv_bits;
      ent.max_dist = max_dist;
      ent.flags = cflags;
      ent.result = res;
      ent.occupied = true;
    }
    return res;
  };

  CADProjection best;
  best.distance = max_dist;

  auto accept_better = [&](const CADProjection& cand) -> bool {
    if (!cand.valid || !cand.in_trim) return false;
    if (cand.distance > max_dist) return false;
    const bool strictly_closer = (cand.distance < best.distance - 1e-12);
    const bool tied_smaller_id =
        (std::abs(cand.distance - best.distance) <= 1e-12 && (!best.valid || cand.face_id < best.face_id));
    if (!strictly_closer && !tied_smaller_id) return false;
    if (ref_normal && NormSq(cand.normal) > 0.25 && NormSq(*ref_normal) > 0.25) {
      const double align = std::abs(Dot(cand.normal, *ref_normal));
      if (align < 0.25 && best.valid && cand.distance > 0.25 * best.distance) return false;
    }
    return true;
  };

  if (hint.dim == 2 && hint.entity_id >= 0 && size_t(hint.entity_id) < impl_->faces.size()) {
    const int fid = hint.entity_id;
    // L0: Local Newton/NextValueOfUV projection on the hint face from persistent (u, v) + FClass2d trim check.
    const auto t_l0 = now_tp();
    const auto l0 = ProjectOnFaceWithGuess(query, fid, hint.u, hint.v, /*need_normal=*/need_n);
    add_dt(impl_->prof.t_l0, t_l0);
    if (accept_better(l0)) {
      best = l0;
      const bool aligned = !ref_normal || (NormSq(l0.normal) > 0.25 && std::abs(Dot(l0.normal, *ref_normal)) >= 0.5);
      // Fast-accept L0 whenever NextValueOfUV converged inside the trimmed domain and is aligned:
      // only run global ValueOfUV (L0b) or seam-crossing L1/L2 when out-of-trim, invalid, or misaligned.
      if (aligned) {
        ++impl_->prof.l0_accept;
        return store_cache(best);
      }
    }
    // L0b: Global UV on the same face in case NextValueOfUV stalled near a periodic/seam boundary.
    ++impl_->prof.l0b_global_calls;
    const auto t_l0b = now_tp();
    const auto l0g = ProjectOnSpecificFace(query, fid, false, /*need_normal=*/need_n);
    add_dt(impl_->prof.t_l0b, t_l0b);
    if (accept_better(l0g)) best = l0g;

    if (allow_smooth_seam_cross) {
      // L1: Smooth-adjacent faces (1-hop across G1 seams) and vertex-adjacent faces (corners like Yehudi break).
      const auto t_l1 = now_tp();
      const auto direct = SmoothAdjacentFaces(fid, query);
      auto ring1 = direct;
      for (int vf : VertexAdjacentFaces(fid)) {
        if (vf == fid || std::binary_search(direct.begin(),direct.end(),vf) || FacesAdjacent(fid,vf)) continue;
        for (int sf : direct) {
          const auto second = SmoothAdjacentFaces(sf, query);
          if (std::binary_search(second.begin(),second.end(),vf)) {
            ring1.push_back(vf);
            break;
          }
        }
      }
      std::sort(ring1.begin(), ring1.end());
      for (int nb : ring1) {
        if (impl_->faces[size_t(nb)].box.MinDistSq(query) >
            (best.valid ? (best.distance + 1e-12) * (best.distance + 1e-12) * 1.0001 + 1e-18 : max_dist * max_dist))
          continue;
        ++impl_->prof.l1_ring_calls;
        const auto cand = ProjectOnSpecificFace(query, nb, false, need_n);
        if (accept_better(cand)) best = cand;
      }
      add_dt(impl_->prof.t_l1, t_l1);
      // L2: Topologically constrained 2-hop smooth fallback (never crosses physical crease edges).
      if (!best.valid) {
        const auto t_l2 = now_tp();
        std::set<int> visited(ring1.begin(), ring1.end());
        visited.insert(fid);
        std::vector<int> ring2;
        for (int nb : ring1) {
          for (int nb2 : SmoothAdjacentFaces(nb, query)) {
            if (!FacesAdjacent(fid, nb2) && visited.insert(nb2).second) ring2.push_back(nb2);
          }
        }
        std::sort(ring2.begin(), ring2.end());
        for (int nb2 : ring2) {
          if (impl_->faces[size_t(nb2)].box.MinDistSq(query) > max_dist * max_dist) continue;
          ++impl_->prof.l2_ring_calls;
          const auto cand = ProjectOnSpecificFace(query, nb2, false, need_n);
          if (accept_better(cand)) best = cand;
        }
        add_dt(impl_->prof.t_l2, t_l2);
      }
    }
    return store_cache(best);
  }

  if (hint.dim == 1 && hint.entity_id >= 0 && size_t(hint.entity_id) < impl_->edges.size()) {
    ++impl_->prof.dim1_calls;
    const auto t_d1 = now_tp();
    // Evaluate on incident CAD faces of this edge, preferring smooth-adjacent if allowed, with AABB pruning.
    const auto [f0, f1] = EdgeFaces(hint.entity_id);
    std::vector<int> cands;
    if (f0 >= 0) cands.push_back(f0);
    if (f1 >= 0 && f1 != f0) cands.push_back(f1);
    if (allow_smooth_seam_cross) {
      std::vector<int> extra;
      for (int cf : cands)
        for (int nb : SmoothAdjacentFaces(cf, query)) extra.push_back(nb);
      cands.insert(cands.end(), extra.begin(), extra.end());
    }
    std::sort(cands.begin(), cands.end());
    cands.erase(std::unique(cands.begin(), cands.end()), cands.end());
    for (int cf : cands) {
      if (impl_->faces[size_t(cf)].box.MinDistSq(query) >
          (best.valid ? (best.distance + 1e-12) * (best.distance + 1e-12) * 1.0001 + 1e-18 : max_dist * max_dist))
        continue;
      const auto cand = ProjectOnSpecificFace(query, cf, false, need_n);
      if (accept_better(cand)) best = cand;
    }
    add_dt(impl_->prof.t_dim10, t_d1);
    return store_cache(best);
  }

  if (hint.dim == 0 && hint.entity_id >= 0 && size_t(hint.entity_id) < impl_->vertices.size()) {
    ++impl_->prof.dim0_calls;
    const auto t_d0 = now_tp();
    for (int cf : VertexIncidentFaces(hint.entity_id)) {
      if (impl_->faces[size_t(cf)].box.MinDistSq(query) >
          (best.valid ? (best.distance + 1e-12) * (best.distance + 1e-12) * 1.0001 + 1e-18 : max_dist * max_dist))
        continue;
      const auto cand = ProjectOnSpecificFace(query, cf, false, need_n);
      if (accept_better(cand)) best = cand;
    }
    add_dt(impl_->prof.t_dim10, t_d0);
    return store_cache(best);
  }

  return store_cache(best);
}

namespace {
// Immutable vertex IDs, incident faces and local edge scales belong to the original reference.
// A restart may rebind the live numbering, but it must make the same STEP support decisions.
void AssociateReference(const PlanarReference& reference, const std::vector<Facet>& facets,
                        CADReferenceAttachment& attachment, CADPromotionStats& stats, int mpi_rank, int mpi_size) {
  const auto& cad = attachment.model;
  const auto& excluded_markers = attachment.excluded_markers;
  // 2. Associate each non-affine, non-excluded wall facet deterministically to its closest trimmed-IN CAD TopoDS_Face.
  const size_t nf = facets.size();
  const double cad_diag = cad->Diagonal();
  const double max_cad_search = (cad_diag > 0.0) ? (0.05 * cad_diag) : 1e30;
  std::vector<int> loc_cad_face(nf, -1);
  double loc_max_dist = 0.0;
  uint64_t loc_trim_reassigned = 0, loc_trim_out_accepted = 0;
  for (size_t i = size_t(mpi_rank); i < nf; i += size_t(mpi_size)) {
    const auto& f = facets[i];
    if (reference.Affine().count(f.id) || excluded_markers.count(f.marker)) continue;
    const Point n_raw = Cross(Sub(f.v[1].p, f.v[0].p), Sub(f.v[2].p, f.v[0].p));
    const double n_len = Norm(n_raw);
    const Point n_unit = (n_len > 1e-30) ? Scale(n_raw, 1.0 / n_len) : Point{0, 0, 0};
    const Point c = Scale(Add(Add(f.v[0].p, f.v[1].p), f.v[2].p), 1.0 / 3.0);
    const double edge_scale = std::max({Norm(Sub(f.v[1].p, f.v[0].p)), Norm(Sub(f.v[2].p, f.v[1].p)),
                                        Norm(Sub(f.v[0].p, f.v[2].p)), 1e-12});
    const double search_rad = std::min(0.25 * edge_scale, max_cad_search);
    // Deterministic trimmed-IN projection (hint_face = -1 eliminates any rank-order dependence).
    const auto proj = cad->ProjectToFace(c, -1, (n_len > 1e-30) ? &n_unit : nullptr, search_rad,
                                         /*require_in_trim=*/true);
    if (proj.valid && proj.face_id >= 0) {
      loc_cad_face[i] = proj.face_id;
      loc_max_dist = std::max(loc_max_dist, proj.distance);
      if (!proj.in_trim) ++loc_trim_out_accepted;
      const auto proj_raw = cad->ProjectToFace(c, -1, (n_len > 1e-30) ? &n_unit : nullptr, search_rad,
                                               /*require_in_trim=*/false);
      if (proj_raw.valid && proj_raw.face_id != proj.face_id && !proj_raw.in_trim) ++loc_trim_reassigned;
    }
  }
  std::vector<int> glob_cad_face(nf, -1);
  uint64_t glob_trim_reassigned = 0, glob_trim_out_accepted = 0;
#ifdef HAVE_MPI
  if (mpi_size > 1) {
    MPI_Allreduce(loc_cad_face.data(), glob_cad_face.data(), int(nf), MPI_INT, MPI_MAX, MPI_COMM_WORLD);
    MPI_Allreduce(&loc_max_dist, &stats.max_vertex_dist, 1, MPI_DOUBLE, MPI_MAX, MPI_COMM_WORLD);
    MPI_Allreduce(&loc_trim_reassigned, &glob_trim_reassigned, 1, MPI_UINT64_T, MPI_SUM, MPI_COMM_WORLD);
    MPI_Allreduce(&loc_trim_out_accepted, &glob_trim_out_accepted, 1, MPI_UINT64_T, MPI_SUM, MPI_COMM_WORLD);
  } else
#endif
  {
    glob_cad_face.swap(loc_cad_face);
    stats.max_vertex_dist = loc_max_dist;
    glob_trim_reassigned = loc_trim_reassigned;
    glob_trim_out_accepted = loc_trim_out_accepted;
  }
  stats.facets_reassigned_by_trim = size_t(glob_trim_reassigned);
  stats.facets_out_of_trim_accepted = size_t(glob_trim_out_accepted);

  const auto candidates = cad->FreeCurvePairs();
  // 2a. CAD-3A topological coherence check & deterministic cleanup across same-marker shared mesh edges.
  {
    std::map<std::pair<Id, Id>, std::vector<size_t>> m_edge_facets;
    for (size_t i = 0; i < nf; ++i) {
      if (glob_cad_face[i] < 0) continue;
      for (unsigned k = 0; k < 3; ++k) {
        const Id u = facets[i].v[k].id, v = facets[i].v[(k + 1) % 3].id;
        m_edge_facets[{std::min(u, v), std::max(u, v)}].push_back(i);
      }
    }
    std::vector<std::vector<size_t>> same_mk_nbrs(nf);
    std::vector<size_t> incompat_facets;
    for (const auto& [ek, inc] : m_edge_facets) {
      if (inc.size() != 2) continue;
      const size_t a = inc[0], b = inc[1];
      if (facets[a].marker != facets[b].marker) continue;
      same_mk_nbrs[a].push_back(b);
      same_mk_nbrs[b].push_back(a);
      if (!cad->FacesAdjacent(glob_cad_face[a], glob_cad_face[b])) {
        incompat_facets.push_back(a);
        incompat_facets.push_back(b);
      }
    }
    std::sort(incompat_facets.begin(), incompat_facets.end());
    incompat_facets.erase(std::unique(incompat_facets.begin(), incompat_facets.end()), incompat_facets.end());
    if (!incompat_facets.empty()) {
      std::vector<int> next_cf = glob_cad_face;
      for (size_t i : incompat_facets) {
        const auto& f = facets[i];
        int cur_incompat = 0;
        std::set<int> cand_faces;
        for (size_t nb : same_mk_nbrs[i]) {
          const int ncf = glob_cad_face[nb];
          if (ncf < 0) continue;
          if (!cad->FacesAdjacent(glob_cad_face[i], ncf)) ++cur_incompat;
          cand_faces.insert(ncf);
          for (int adj : cad->AdjacentFaces(ncf)) cand_faces.insert(adj);
        }
        if (cur_incompat == 0) continue;
        const Point c = Scale(Add(Add(f.v[0].p, f.v[1].p), f.v[2].p), 1.0 / 3.0);
        const double edge_scale = std::max({Norm(Sub(f.v[1].p, f.v[0].p)), Norm(Sub(f.v[2].p, f.v[1].p)),
                                            Norm(Sub(f.v[0].p, f.v[2].p)), 1e-12});
        const double search_rad = std::min(0.25 * edge_scale, max_cad_search);
        int best_cf = glob_cad_face[i];
        int best_incompat = cur_incompat;
        double best_dist = std::numeric_limits<double>::infinity();
        for (int cf : cand_faces) {
          int inc_cnt = 0;
          for (size_t nb : same_mk_nbrs[i])
            if (glob_cad_face[nb] >= 0 && !cad->FacesAdjacent(cf, glob_cad_face[nb])) ++inc_cnt;
          if (inc_cnt >= best_incompat) continue;
          const auto pr = cad->ProjectOnSpecificFace(c, cf, false, false);
          if (!pr.valid || !pr.in_trim || pr.distance > search_rad) continue;
          if (inc_cnt < best_incompat || (inc_cnt == best_incompat && pr.distance < best_dist - 1e-12) ||
              (inc_cnt == best_incompat && std::abs(pr.distance - best_dist) <= 1e-12 && cf < best_cf)) {
            best_cf = cf;
            best_incompat = inc_cnt;
            best_dist = pr.distance;
          }
        }
        if (best_cf != glob_cad_face[i]) {
          next_cf[i] = best_cf;
          ++stats.facets_reassigned_by_topo;
        }
      }
      glob_cad_face.swap(next_cf);
    }
    for (const auto& [ek, inc] : m_edge_facets) {
      if (inc.size() != 2) continue;
      const size_t a = inc[0], b = inc[1];
      if (facets[a].marker != facets[b].marker) continue;
      const int ca = glob_cad_face[a], cb = glob_cad_face[b];
      if (ca < 0 || cb < 0) continue;
      if (ca == cb) ++stats.adj_same_face;
      else if (cad->FacesSmoothAdjacent(ca, cb)) ++stats.adj_smooth_seam;
      else if (cad->FacesAdjacent(ca, cb)) ++stats.adj_physical_edge;
      else if (cad->FacesShareVertex(ca, cb)) ++stats.adj_vertex_corner;
      else {
        ++stats.adj_incompatible;
        // A geometric pair alone is insufficient. Require a common edge in the original wall.
        for (const auto& pair : candidates) {
          if (pair.a != std::min(ca, cb) || pair.b != std::max(ca, cb)) continue;
          auto link = pair;
          link.facet_a = facets[ca == pair.a ? a : b].id;
          link.facet_b = facets[ca == pair.a ? b : a].id;
          const auto known = std::find_if(attachment.patch_pairs.begin(), attachment.patch_pairs.end(),
              [&](const CADFreeCurvePair& p) { return p.a == link.a && p.b == link.b; });
          if (known == attachment.patch_pairs.end()) attachment.patch_pairs.push_back(link);
        }
      }
    }
  }

  auto& facet_cad_face = attachment.facet_to_cad_face;
  std::vector<std::pair<std::array<uint64_t, 10>, int>> canonical_facets;
  canonical_facets.reserve(nf);
  for (size_t i = 0; i < nf; ++i) {
    facet_cad_face[facets[i].id] = glob_cad_face[i];
    if (glob_cad_face[i] >= 0) ++stats.facets_matched;
    canonical_facets.emplace_back(
        CanonicalFacetKey(facets[i].marker, facets[i].v[0].p, facets[i].v[1].p, facets[i].v[2].p), glob_cad_face[i]);
  }
  std::sort(canonical_facets.begin(), canonical_facets.end());
  auto fnv_u64 = [](uint64_t& h, uint64_t v) {
    for (unsigned b = 0; b < 8; ++b) {
      h ^= (v >> (8 * b)) & 0xFFULL;
      h *= 1099511628211ULL;
    }
  };
  uint64_t digest = 14695981039346656037ULL;
  for (const auto& [ckey, cf] : canonical_facets) {
    for (uint64_t w : ckey) fnv_u64(digest, w);
    fnv_u64(digest, uint64_t(uint32_t(cf)));
  }
  stats.association_digest = digest;

  // 2b. CAD-3B persistent per-vertex CAD association (dim 0 vertex / dim 1 physical edge / dim 2 trimmed-IN face),
  //     MPI-sharded in partition-independent canonical coordinate order.
  struct VtxInput {
    Id id = 0;
    Point p{};
    std::array<uint64_t, 3> ckey{};
    std::set<int> inc_cad_faces;
    double min_edge = std::numeric_limits<double>::infinity();
    bool on_affine = false;
  };
  std::map<Id, VtxInput> vtx_inputs;
  for (size_t i = 0; i < nf; ++i) {
    const auto& f = facets[i];
    const bool is_aff = reference.Affine().count(f.id) != 0;
    const int cf = glob_cad_face[i];
    if (cf < 0 && !is_aff) continue;
    const double e01 = Norm(Sub(f.v[1].p, f.v[0].p));
    const double e12 = Norm(Sub(f.v[2].p, f.v[1].p));
    const double e20 = Norm(Sub(f.v[0].p, f.v[2].p));
    const double local_e = std::max(std::min({e01, e12, e20}), 1e-12);
    for (unsigned k = 0; k < 3; ++k) {
      if (cf >= 0 && !is_aff) {
        auto& vi = vtx_inputs[f.v[k].id];
        if (vi.inc_cad_faces.empty()) {
          vi.id = f.v[k].id;
          vi.p = f.v[k].p;
          vi.ckey = CanonicalPointKey(f.v[k].p);
        }
        vi.inc_cad_faces.insert(cf);
        vi.min_edge = std::min(vi.min_edge, local_e);
      }
    }
  }
  for (size_t i = 0; i < nf; ++i) {
    if (!reference.Affine().count(facets[i].id)) continue;
    for (unsigned k = 0; k < 3; ++k) {
      auto it = vtx_inputs.find(facets[i].v[k].id);
      if (it != vtx_inputs.end()) it->second.on_affine = true;
    }
  }
  std::vector<const VtxInput*> vtx_order;
  vtx_order.reserve(vtx_inputs.size());
  for (const auto& kv : vtx_inputs) vtx_order.push_back(&kv.second);
  std::sort(vtx_order.begin(), vtx_order.end(),
            [](const VtxInput* a, const VtxInput* b) { return a->ckey < b->ckey; });

  const size_t nv = vtx_order.size();
  std::vector<int> loc_v_dim(nv, 0), loc_v_eid(nv, 0), loc_v_trim(nv, 0);
  std::vector<double> loc_v_uvd(nv * 3, 0.0);
  for (size_t i = size_t(mpi_rank); i < nv; i += size_t(mpi_size)) {
    const auto& vi = *vtx_order[i];
    const double edge_scale = std::isfinite(vi.min_edge) ? vi.min_edge : 1.0;
    const double vtx_tol = std::min(1e-3 * edge_scale, 1e-3);
    const double curve_tol = std::min(1e-3 * edge_scale, 1e-3);
    CADEntityAssociation assoc;

    // (1) Check CAD TopoDS_Vertex match.
    Point vp{};
    double vd = 0.0;
    const int cvid = cad->ProjectToAnyVertex(vi.p, vtx_tol, vp, vd);
    if (cvid >= 0) {
      assoc.dim = 0;
      assoc.entity_id = cvid;
      assoc.u = 0.0;
      assoc.v = 0.0;
      assoc.distance = vd;
      assoc.in_trim = true;
    }

    // (2) Check physical CAD TopoDS_Edge match (vertices on sharp creases or boundary edges).
    if (!assoc.Valid()) {
      bool has_non_smooth_pair = vi.on_affine;
      if (!has_non_smooth_pair && vi.inc_cad_faces.size() >= 2) {
        for (int fa : vi.inc_cad_faces) {
          for (int fb : vi.inc_cad_faces) {
            if (fa < fb && !cad->FacesSmoothAdjacent(fa, fb)) {
              has_non_smooth_pair = true;
              break;
            }
          }
          if (has_non_smooth_pair) break;
        }
      }
      const double etol = has_non_smooth_pair ? std::min(0.05 * edge_scale, 0.05) : curve_tol;
      Point ep{};
      double et = 0.0, ed = 0.0;
      const int ceid = cad->ProjectToAnyEdgeParam(vi.p, etol, ep, et, ed, /*physical_only=*/true);
      if (ceid >= 0) {
        assoc.dim = 1;
        assoc.entity_id = ceid;
        assoc.u = et;
        assoc.v = 0.0;
        assoc.distance = ed;
        assoc.in_trim = true;
      }
    }

    // (3) Trimmed-IN CAD TopoDS_Face association over incident + smooth-adjacent + vertex-adjacent faces,
    //     bounded by local search radius so a far vertex-adjacent face can never win over a near edge/face.
    if (!assoc.Valid()) {
      const double max_vtx_dist = std::min(std::max(0.25 * edge_scale, 0.05), max_cad_search);
      std::set<int> cand_faces = vi.inc_cad_faces;
      for (int cf : vi.inc_cad_faces) {
        for (int nb : cad->SmoothAdjacentFaces(cf)) cand_faces.insert(nb);
        for (int nb : cad->VertexAdjacentFaces(cf)) cand_faces.insert(nb);
      }
      CADProjection best;
      best.distance = max_vtx_dist;
      for (int cf : cand_faces) {
        const auto pr = cad->ProjectOnSpecificFace(vi.p, cf, false, false);
        if (!pr.valid || !pr.in_trim || pr.distance > max_vtx_dist) continue;
        if (pr.distance < best.distance - 1e-12 ||
            (std::abs(pr.distance - best.distance) <= 1e-12 && (!best.valid || cf < best.face_id))) {
          best = pr;
        }
      }
      if (!best.valid) {
        best = cad->ProjectToFace(vi.p, -1, nullptr, max_vtx_dist, /*require_in_trim=*/true);
      }
      if (best.valid && best.face_id >= 0) {
        assoc.dim = 2;
        assoc.entity_id = best.face_id;
        assoc.u = best.u;
        assoc.v = best.v;
        assoc.distance = best.distance;
        assoc.in_trim = best.in_trim;
      } else {
        // Vertex lies just outside FClass2d 1e-7 trim tolerance along a B-Rep boundary/seam curve:
        // project onto the closest B-Rep edge (physical or smooth seam) before widening face search.
        Point ep{};
        double et = 0.0, ed = 0.0;
        const int ceid = cad->ProjectToAnyEdgeParam(vi.p, max_cad_search, ep, et, ed, /*physical_only=*/false);
        const auto gface = cad->ProjectToFace(vi.p, -1, nullptr, max_cad_search, /*require_in_trim=*/true);
        if (ceid >= 0 && (!gface.valid || ed <= gface.distance)) {
          assoc.dim = 1;
          assoc.entity_id = ceid;
          assoc.u = et;
          assoc.v = 0.0;
          assoc.distance = ed;
          assoc.in_trim = true;
        } else if (gface.valid && gface.face_id >= 0) {
          assoc.dim = 2;
          assoc.entity_id = gface.face_id;
          assoc.u = gface.u;
          assoc.v = gface.v;
          assoc.distance = gface.distance;
          assoc.in_trim = gface.in_trim;
        }
      }
    }

    if (assoc.Valid()) {
      loc_v_dim[i] = int(assoc.dim) + 1;  // +1 so 0 means unassociated in MPI_SUM
      loc_v_eid[i] = assoc.entity_id;
      loc_v_trim[i] = assoc.in_trim ? 1 : 0;
      loc_v_uvd[3 * i + 0] = assoc.u;
      loc_v_uvd[3 * i + 1] = assoc.v;
      loc_v_uvd[3 * i + 2] = assoc.distance;
    }
  }
  std::vector<int> glob_v_dim(nv, 0), glob_v_eid(nv, 0), glob_v_trim(nv, 0);
  std::vector<double> glob_v_uvd(nv * 3, 0.0);
#ifdef HAVE_MPI
  if (mpi_size > 1 && nv > 0) {
    MPI_Allreduce(loc_v_dim.data(), glob_v_dim.data(), int(nv), MPI_INT, MPI_SUM, MPI_COMM_WORLD);
    MPI_Allreduce(loc_v_eid.data(), glob_v_eid.data(), int(nv), MPI_INT, MPI_SUM, MPI_COMM_WORLD);
    MPI_Allreduce(loc_v_trim.data(), glob_v_trim.data(), int(nv), MPI_INT, MPI_SUM, MPI_COMM_WORLD);
    MPI_Allreduce(loc_v_uvd.data(), glob_v_uvd.data(), int(nv * 3), MPI_DOUBLE, MPI_SUM, MPI_COMM_WORLD);
  } else
#endif
  {
    glob_v_dim.swap(loc_v_dim);
    glob_v_eid.swap(loc_v_eid);
    glob_v_trim.swap(loc_v_trim);
    glob_v_uvd.swap(loc_v_uvd);
  }

  auto& vertex_associations = attachment.ref_vertex_associations;
  std::vector<double> vtx_cad_dists;
  vtx_cad_dists.reserve(nv);
  uint64_t vdigest = 14695981039346656037ULL;
  for (size_t i = 0; i < nv; ++i) {
    if (glob_v_dim[i] <= 0) continue;
    CADEntityAssociation assoc;
    assoc.dim = uint8_t(glob_v_dim[i] - 1);
    assoc.entity_id = glob_v_eid[i];
    assoc.u = glob_v_uvd[3 * i + 0];
    assoc.v = glob_v_uvd[3 * i + 1];
    assoc.distance = glob_v_uvd[3 * i + 2];
    assoc.in_trim = (glob_v_trim[i] != 0);
    vertex_associations.emplace(vtx_order[i]->id, assoc);
    ++stats.vtx_cad_associated;
    if (assoc.dim == 0) ++stats.vtx_dim0;
    else if (assoc.dim == 1) ++stats.vtx_dim1;
    else if (assoc.dim == 2) ++stats.vtx_dim2;
    if (!assoc.in_trim) ++stats.vtx_out_of_trim;
    vtx_cad_dists.push_back(assoc.distance);
    for (uint64_t w : vtx_order[i]->ckey) fnv_u64(vdigest, w);
    fnv_u64(vdigest, uint64_t(assoc.dim));
    fnv_u64(vdigest, uint64_t(uint32_t(assoc.entity_id)));
    fnv_u64(vdigest, uint64_t(std::llround(assoc.u * 1e9)));
    fnv_u64(vdigest, uint64_t(std::llround(assoc.v * 1e9)));
  }
  stats.vertex_association_digest = vdigest;
  if (!vtx_cad_dists.empty()) {
    std::sort(vtx_cad_dists.begin(), vtx_cad_dists.end());
    stats.vtx_cad_dist_p99 = vtx_cad_dists[std::min(vtx_cad_dists.size() - 1, size_t(0.99 * vtx_cad_dists.size()))];
    stats.vtx_cad_dist_max = vtx_cad_dists.back();
  }
}
}  // namespace

std::shared_ptr<const PlanarReference> PromoteCADReference(
    std::shared_ptr<const PlanarReference> reference, const std::vector<Facet>& facets,
    const std::set<int>& planar_markers, const std::string& cad_file, const std::string& cad_unit,
    double relative_error, double& declared_error, CADPromotionStats& stats, size_t ceiling,
    const std::set<int>& excluded_markers) {
  if (!reference || facets.empty())
    throw std::invalid_argument("Native3D CAD promotion needs a reference and its facets.");
  if (!(relative_error > 0.0) || !std::isfinite(relative_error))
    throw std::invalid_argument("Native3D CAD promotion error must be finite and positive.");

  stats = CADPromotionStats{};
  const auto cad = CADModel3D::Load(cad_file, cad_unit);
  stats.cad_vertices = cad->NumVertices();
  stats.cad_faces = cad->NumFaces();
  stats.cad_edges = cad->NumEdges();
  stats.cad_smooth_seams = cad->NumSmoothSeams();
  stats.cad_physical_edges = cad->NumPhysicalEdges();
  stats.resolved_unit = cad->ResolvedUnit();

  long double scale = 0.0L;
  for (const auto& f : facets)
    for (const auto& x : f.v)
      scale = std::max({scale, std::abs((long double)x.p.x), std::abs((long double)x.p.y), std::abs((long double)x.p.z)});
  declared_error = double(relative_error * std::max(1.0L, scale));

  // 1. Fit planar markers (e.g. symmetry planes) first so they stay exact affine planes.
  size_t fitted_planes = 0;
  auto fitted_ref = SU2Native3D::FitPlanarMarkers(reference, facets, planar_markers, relative_error, fitted_planes, ceiling);

  int mpi_rank = 0, mpi_size = 1;
#ifdef HAVE_MPI
  int mpi_init = 0;
  MPI_Initialized(&mpi_init);
  if (mpi_init) {
    MPI_Comm_rank(MPI_COMM_WORLD, &mpi_rank);
    MPI_Comm_size(MPI_COMM_WORLD, &mpi_size);
  }
#endif

  auto attachment = std::make_shared<CADReferenceAttachment>();
  attachment->model = cad;
  attachment->planar_markers = planar_markers;
  attachment->excluded_markers = excluded_markers;
  AssociateReference(*fitted_ref, facets, *attachment, stats, mpi_rank, mpi_size);
  attachment->vertex_associations = attachment->ref_vertex_associations;
  const auto& facet_cad_face = attachment->facet_to_cad_face;
  const auto& vertex_associations = attachment->ref_vertex_associations;
  const size_t nf = facets.size();

  // 2c. Evaluate exact OCCT unit surface normals per (vertex_id, cad_face) pair (MPI-sharded).
  //     Requires pr.in_trim on the target CAD face; when a coarse triangle straddles a G1-smooth seam,
  //     evaluates the trimmed-IN normal on the vertex's own persistent CAD face instead of clamping out-of-trim.
  using VtxFaceKey = std::pair<Id, int>;
  struct VtxFaceRec {
    Point p{};
    Point n{};
    bool valid = false;
  };
  std::map<VtxFaceKey, VtxFaceRec> vtx_face_map;
  for (size_t i = 0; i < nf; ++i) {
    const auto& f = facets[i];
    const int cf = facet_cad_face.at(f.id);
    if (cf < 0 || fitted_ref->Affine().count(f.id)) continue;
    for (unsigned k = 0; k < 3; ++k) {
      auto& rec = vtx_face_map[{f.v[k].id, cf}];
      rec.p = f.v[k].p;
    }
  }
  std::vector<std::pair<VtxFaceKey, VtxFaceRec*>> vf_list;
  vf_list.reserve(vtx_face_map.size());
  for (auto& kv : vtx_face_map) vf_list.push_back({kv.first, &kv.second});
  const size_t nvf = vf_list.size();
  stats.vtx_face_pairs = nvf;
  std::vector<double> loc_vf_n(nvf * 3, 0.0);
  std::vector<double> loc_vf_d(nvf, 0.0);
  std::vector<int> loc_vf_ok(nvf, 0);
  for (size_t i = size_t(mpi_rank); i < nvf; i += size_t(mpi_size)) {
    const Id vid = vf_list[i].first.first;
    const int cf = vf_list[i].first.second;
    CADProjection pr = cad->ProjectOnSpecificFace(vf_list[i].second->p, cf, false, /*need_normal=*/true);
    if (!pr.valid || !pr.in_trim) {
      const auto vit = vertex_associations.find(vid);
      if (vit != vertex_associations.end() && vit->second.dim == 2 && vit->second.in_trim &&
          (cad->FacesSmoothAdjacent(vit->second.entity_id, cf) || cad->FacesShareVertex(vit->second.entity_id, cf))) {
        const auto vpr = cad->EvaluateFace(vit->second.entity_id, vit->second.u, vit->second.v, false, true);
        if (vpr.valid && vpr.in_trim) {
          pr = vpr;
          pr.distance = vit->second.distance;
        }
      }
    }
    const double nl = Norm(pr.normal);
    if (pr.valid && pr.in_trim) {
      loc_vf_d[i] = pr.distance;
      if (nl > 0.5) {
        loc_vf_n[3 * i + 0] = pr.normal.x / nl;
        loc_vf_n[3 * i + 1] = pr.normal.y / nl;
        loc_vf_n[3 * i + 2] = pr.normal.z / nl;
        loc_vf_ok[i] = 1;
      }
    }
  }
  std::vector<double> glob_vf_n(nvf * 3, 0.0);
  std::vector<double> glob_vf_d(nvf, 0.0);
  std::vector<int> glob_vf_ok(nvf, 0);
#ifdef HAVE_MPI
  if (mpi_size > 1) {
    MPI_Allreduce(loc_vf_n.data(), glob_vf_n.data(), int(nvf * 3), MPI_DOUBLE, MPI_SUM, MPI_COMM_WORLD);
    MPI_Allreduce(loc_vf_d.data(), glob_vf_d.data(), int(nvf), MPI_DOUBLE, MPI_SUM, MPI_COMM_WORLD);
    MPI_Allreduce(loc_vf_ok.data(), glob_vf_ok.data(), int(nvf), MPI_INT, MPI_SUM, MPI_COMM_WORLD);
  } else
#endif
  {
    glob_vf_n.swap(loc_vf_n);
    glob_vf_d.swap(loc_vf_d);
    glob_vf_ok.swap(loc_vf_ok);
  }
  if (!glob_vf_d.empty()) {
    std::vector<double> sorted_d = glob_vf_d;
    std::sort(sorted_d.begin(), sorted_d.end());
    stats.p99_vertex_dist = sorted_d[std::min(sorted_d.size() - 1, size_t(0.99 * sorted_d.size()))];
    stats.max_vertex_pair_dist = sorted_d.back();
  }
  for (size_t i = 0; i < nvf; ++i) {
    vf_list[i].second->n = {glob_vf_n[3 * i + 0], glob_vf_n[3 * i + 1], glob_vf_n[3 * i + 2]};
    vf_list[i].second->valid = (glob_vf_ok[i] != 0);
  }

  // 3. Build canonical edge -> incident facets map and compute G1 OCCT-normal PN cubic Bezier edge controls.
  using CanonEdge = std::pair<Id, Id>;
  struct EdgeInfo {
    Id id0 = 0, id1 = 0;
    Point p0{}, p1{};
    std::vector<Id> inc_facets;
    std::array<Point, 2> ctrl{};  // b1 (near p0), b2 (near p1)
    bool curved = false;
  };
  std::map<CanonEdge, EdgeInfo> edge_map;
  for (const auto& f : facets) {
    for (unsigned k = 0; k < 3; ++k) {
      const auto& a = f.v[k];
      const auto& b = f.v[(k + 1) % 3];
      const bool flip = a.id > b.id;
      const CanonEdge key = flip ? CanonEdge{b.id, a.id} : CanonEdge{a.id, b.id};
      auto& info = edge_map[key];
      if (info.inc_facets.empty()) {
        info.id0 = key.first;
        info.id1 = key.second;
        info.p0 = flip ? b.p : a.p;
        info.p1 = flip ? a.p : b.p;
        info.ctrl[0] = Lerp(info.p0, info.p1, 1.0 / 3.0);
        info.ctrl[1] = Lerp(info.p0, info.p1, 2.0 / 3.0);
      }
      info.inc_facets.push_back(f.id);
    }
  }

  std::vector<EdgeInfo*> edge_list;
  edge_list.reserve(edge_map.size());
  for (auto& kv : edge_map) edge_list.push_back(&kv.second);
  const size_t ne = edge_list.size();
  std::vector<double> loc_edge_buf(ne * 6, 0.0);
  std::vector<int> loc_edge_flags(ne, 0);  // bit 0: curved, bit 1: on_cad_curve, bit 2: cross_face_g1

  auto lookup_smooth_normal = [&](Id vid, const std::vector<Id>& inc_f, Point& out_n) -> bool {
    Point sum{0.0, 0.0, 0.0};
    Point ref_n{0.0, 0.0, 0.0};
    bool has_ref = false;
    for (Id fid : inc_f) {
      const int cf = facet_cad_face.at(fid);
      if (cf < 0) continue;
      auto it = vtx_face_map.find({vid, cf});
      if (it == vtx_face_map.end() || !it->second.valid) continue;
      Point n = it->second.n;
      if (!has_ref) {
        ref_n = n;
        has_ref = true;
      } else {
        const double d = Dot(n, ref_n);
        if (std::abs(d) < 0.8660254) return false;  // >30 deg crease between CAD faces -> not smooth across seam
        if (d < 0.0) n = Scale(n, -1.0);
      }
      sum = Add(sum, n);
    }
    const double sl = Norm(sum);
    if (!has_ref || sl < 1e-12) return false;
    out_n = Scale(sum, 1.0 / sl);
    return true;
  };

  for (size_t ei = size_t(mpi_rank); ei < ne; ei += size_t(mpi_size)) {
    const auto& info = *edge_list[ei];
    Point b1 = info.ctrl[0], b2 = info.ctrl[1];
    int flags = 0;

    bool any_affine = false;
    int cad_f0 = -1;
    bool same_cad_face = true;
    for (Id fid : info.inc_facets) {
      if (fitted_ref->Affine().count(fid)) any_affine = true;
      const int cf = facet_cad_face.at(fid);
      if (cf < 0) same_cad_face = false;
      else if (cad_f0 < 0) cad_f0 = cf;
      else if (cf != cad_f0) same_cad_face = false;
    }

    if (!any_affine && cad_f0 >= 0) {
      const double L = Norm(Sub(info.p1, info.p0));
      if (L > 1e-15) {
        const Point q1 = Lerp(info.p0, info.p1, 1.0 / 3.0);
        const Point q2 = Lerp(info.p0, info.p1, 2.0 / 3.0);
        const Point d01 = Sub(info.p1, info.p0);
        bool got_ctrl = false;

        const double edge_tol = std::max(1e-3 * L, 1e-6);
        if (!same_cad_face || info.inc_facets.size() != 2) {
          Point ep0{}, ep1{}, s1{}, s2{};
          double d0 = 0.0, d1 = 0.0;
          const int eid = cad->ProjectToAnyEdge(info.p0, edge_tol, ep0, d0);
          if (eid >= 0 && cad->ProjectOnSpecificEdge(info.p1, eid, ep1, d1) && d1 <= edge_tol) {
            double ds1 = 0.0, ds2 = 0.0;
            if (cad->ProjectOnSpecificEdge(q1, eid, s1, ds1) && cad->ProjectOnSpecificEdge(q2, eid, s2, ds2) &&
                ds1 <= 0.25 * L && ds2 <= 0.25 * L) {
              b1 = {
                  (-5.0 * info.p0.x + 18.0 * s1.x - 9.0 * s2.x + 2.0 * info.p1.x) / 6.0,
                  (-5.0 * info.p0.y + 18.0 * s1.y - 9.0 * s2.y + 2.0 * info.p1.y) / 6.0,
                  (-5.0 * info.p0.z + 18.0 * s1.z - 9.0 * s2.z + 2.0 * info.p1.z) / 6.0,
              };
              b2 = {
                  (2.0 * info.p0.x - 9.0 * s1.x + 18.0 * s2.x - 5.0 * info.p1.x) / 6.0,
                  (2.0 * info.p0.y - 9.0 * s1.y + 18.0 * s2.y - 5.0 * info.p1.y) / 6.0,
                  (2.0 * info.p0.z - 9.0 * s1.z + 18.0 * s2.z - 5.0 * info.p1.z) / 6.0,
              };
              got_ctrl = true;
              flags |= 2;
            }
          }
          // Smooth cross-CAD-face seam (not on a sharp CAD curve): use exact G1 OCCT vertex normals!
          if (!got_ctrl) {
            Point n0{}, n1{};
            if (lookup_smooth_normal(info.id0, info.inc_facets, n0) &&
                lookup_smooth_normal(info.id1, info.inc_facets, n1)) {
              b1 = Sub(q1, Scale(n0, Dot(d01, n0) / 3.0));
              b2 = Add(q2, Scale(n1, Dot(d01, n1) / 3.0));
              got_ctrl = true;
              flags |= 4;
            }
          }
        } else {
          // Interior edge of a single CAD face: exact G1 PN-triangle tangent controls from OCCT vertex normals.
          const auto it0 = vtx_face_map.find({info.id0, cad_f0});
          const auto it1 = vtx_face_map.find({info.id1, cad_f0});
          if (it0 != vtx_face_map.end() && it0->second.valid && it1 != vtx_face_map.end() && it1->second.valid) {
            const Point& n0 = it0->second.n;
            const Point& n1 = it1->second.n;
            b1 = Sub(q1, Scale(n0, Dot(d01, n0) / 3.0));
            b2 = Add(q2, Scale(n1, Dot(d01, n1) / 3.0));
            got_ctrl = true;
          }
        }

        if (got_ctrl) {
          const double bulge = std::max(Norm(Sub(b1, q1)), Norm(Sub(b2, q2)));
          if (bulge > 0.30 * L) {
            const double damp = (0.30 * L) / bulge;
            b1 = Add(q1, Scale(Sub(b1, q1), damp));
            b2 = Add(q2, Scale(Sub(b2, q2), damp));
          }
          if (bulge > 1e-12 * L) flags |= 1;
        }
      }
    }
    loc_edge_buf[6 * ei + 0] = b1.x;
    loc_edge_buf[6 * ei + 1] = b1.y;
    loc_edge_buf[6 * ei + 2] = b1.z;
    loc_edge_buf[6 * ei + 3] = b2.x;
    loc_edge_buf[6 * ei + 4] = b2.y;
    loc_edge_buf[6 * ei + 5] = b2.z;
    loc_edge_flags[ei] = flags;
  }

  std::vector<double> glob_edge_buf(ne * 6, 0.0);
  std::vector<int> glob_edge_flags(ne, 0);
#ifdef HAVE_MPI
  if (mpi_size > 1) {
    MPI_Allreduce(loc_edge_buf.data(), glob_edge_buf.data(), int(ne * 6), MPI_DOUBLE, MPI_SUM, MPI_COMM_WORLD);
    MPI_Allreduce(loc_edge_flags.data(), glob_edge_flags.data(), int(ne), MPI_INT, MPI_SUM, MPI_COMM_WORLD);
  } else
#endif
  {
    glob_edge_buf.swap(loc_edge_buf);
    glob_edge_flags.swap(loc_edge_flags);
  }
  for (size_t ei = 0; ei < ne; ++ei) {
    edge_list[ei]->ctrl[0] = {glob_edge_buf[6 * ei + 0], glob_edge_buf[6 * ei + 1], glob_edge_buf[6 * ei + 2]};
    edge_list[ei]->ctrl[1] = {glob_edge_buf[6 * ei + 3], glob_edge_buf[6 * ei + 4], glob_edge_buf[6 * ei + 5]};
    edge_list[ei]->curved = (glob_edge_flags[ei] & 1) != 0;
    if ((glob_edge_flags[ei] & 2) != 0) ++stats.edges_on_cad_curve;
  }

  // 4. Assemble 10-point G1 PN-triangle CubicNet per facet (Vlachos center E + 0.5*(E - V) preserves G1 slopes
  //    across coarse edges without 4.5*pr_pt centroid overshoot).
  auto build_facet_net = [&](size_t fi, bool /*use_cad_center*/) -> SU2NativeGeometry::MappedFacetReference::CubicNet {
    const auto& f = facets[fi];
    SU2NativeGeometry::MappedFacetReference::CubicNet net{};
    net[0] = f.v[0].p;
    net[1] = f.v[1].p;
    net[2] = f.v[2].p;
    const unsigned slots[3][2] = {{3, 4}, {5, 6}, {7, 8}};
    for (unsigned k = 0; k < 3; ++k) {
      const auto& a = f.v[k];
      const auto& b = f.v[(k + 1) % 3];
      const bool flip = a.id > b.id;
      const CanonEdge key = flip ? CanonEdge{b.id, a.id} : CanonEdge{a.id, b.id};
      const auto& info = edge_map.at(key);
      net[slots[k][0]] = flip ? info.ctrl[1] : info.ctrl[0];
      net[slots[k][1]] = flip ? info.ctrl[0] : info.ctrl[1];
    }
    const Point e_avg = Scale(Add(Add(Add(net[3], net[4]), Add(net[5], net[6])), Add(net[7], net[8])), 1.0 / 6.0);
    const Point v_avg = Scale(Add(Add(net[0], net[1]), net[2]), 1.0 / 3.0);
    net[9] = Add(e_avg, Scale(Sub(e_avg, v_avg), 0.5));
    return net;
  };

  SU2NativeGeometry::MappedFacetReference::CurvedNets curves;
  std::map<Id, double> errors;

  // Per-facet certification: keep CAD centers per-facet and gradually damp failing edges instead of wiping all
  // CAD centers globally or creating sharp curved-vs-straight cliffs on coarse curved regions.
  std::vector<uint8_t> use_cad_ctr(nf, 1);
  size_t n_pn_fallback = 0, n_edge_damped = 0, n_edge_straightened = 0;
  for (int pass = 0; pass < 6; ++pass) {
    curves.clear();
    std::set<CanonEdge> to_adjust;
    for (size_t fi = 0; fi < nf; ++fi) {
      const auto& f = facets[fi];
      auto net = build_facet_net(fi, use_cad_ctr[fi] != 0);
      if (use_cad_ctr[fi] && !SU2NativeGeometry::MappedFacetReference::ValidCubicNet(net)) {
        use_cad_ctr[fi] = 0;
        ++n_pn_fallback;
        net = build_facet_net(fi, false);  // try PN-triangle center first
      }
      if (!SU2NativeGeometry::MappedFacetReference::ValidCubicNet(net)) {
        for (unsigned k = 0; k < 3; ++k) {
          const Id a = f.v[k].id, b = f.v[(k + 1) % 3].id;
          to_adjust.insert(a < b ? CanonEdge{a, b} : CanonEdge{b, a});
        }
      }
      curves.emplace(f.id, net);
    }
    if (to_adjust.empty()) break;
    const bool hard_straighten = (pass >= 4);
    for (const auto& key : to_adjust) {
      auto& info = edge_map.at(key);
      const Point q1 = Lerp(info.p0, info.p1, 1.0 / 3.0);
      const Point q2 = Lerp(info.p0, info.p1, 2.0 / 3.0);
      if (hard_straighten) {
        info.ctrl[0] = q1;
        info.ctrl[1] = q2;
        info.curved = false;
        ++n_edge_straightened;
      } else {
        info.ctrl[0] = Lerp(q1, info.ctrl[0], 0.5);
        info.ctrl[1] = Lerp(q2, info.ctrl[1], 0.5);
        ++n_edge_damped;
      }
    }
  }

  // If the midpoint of the cubic is closer to its chord than to its trimmed CAD foot,
  // use the measured sag on both sides of the interior edge, still subject to the PN bounds.
  const auto normal = [](Point a, Point b, Point c) { return Cross(Sub(b, a), Sub(c, a)); };
  const auto follows = [](Point n, Point m) { return Dot(n, m) > 0.05 * Norm(n) * Norm(m); };
  const auto attached_to = [&](Id id, int edge) {
    const auto it = vertex_associations.find(id);
    if (it == vertex_associations.end() || !it->second.Valid()) return false;
    const auto& a = it->second;
    if (a.dim == 1) return a.entity_id == edge;
    if (a.dim != 0) return false;
    const auto ends = cad->EdgeVertices(edge);
    return ends.first == a.entity_id || ends.second == a.entity_id;
  };
  const auto interior = [&](const EdgeInfo& e) {
    if (e.inc_facets.size() != 2) return -1;
    const auto a = e.inc_facets[0], b = e.inc_facets[1];
    const int cf = facet_cad_face.at(a);
    if (cf < 0 || cf != facet_cad_face.at(b) || fitted_ref->Affine().count(a) || fitted_ref->Affine().count(b) ||
        fitted_ref->Get(a).marker != fitted_ref->Get(b).marker) return -1;
    for (int id : cad->FaceIncidentEdges(cf))
      if (attached_to(e.id0, id) && attached_to(e.id1, id)) return -1;
    return cf;
  };
  const auto on_sheet = [&](const EdgeInfo& edge, int cf, Id fid, Point foot) {
    const auto& f = fitted_ref->Get(fid);
    unsigned k = 0;
    while (k < 3 && (f.v[k].id == edge.id0 || f.v[k].id == edge.id1)) ++k;
    if (k == 3) return false;
    const Point a = f.v[(k+1)%3].p, b = f.v[(k+2)%3].p, c = f.v[k].p;
    const auto project = [&](Point l, Point r) {
      return cad->ProjectOnSpecificFace(Scale(Add(Add(l,r),c),1./3.),cf,false,true);
    };
    const auto origin = normal(a,b,c);
    if (!follows(origin,normal(a,foot,c)) || !follows(origin,normal(foot,b,c))) return false;
    const auto parent = project(a,b), l = project(a,foot), r = project(foot,b);
    for (const auto* p : {&parent,&l,&r})
      if (!p->valid || !p->in_trim || !(Norm(p->normal)>.5)) return false;
    const double sign = Dot(normal(a,b,c),parent.normal);
    if (sign==0.) return false;
    const auto signed_normal = [&](Point n) { return sign<0. ? Scale(n,-1.) : n; };
    return follows(normal(a,foot,c),signed_normal(l.normal)) &&
           follows(normal(foot,b,c),signed_normal(r.normal));
  };
  std::fill(loc_edge_buf.begin(),loc_edge_buf.end(),0.);
  std::fill(loc_edge_flags.begin(),loc_edge_flags.end(),0);
  for (size_t ei = size_t(mpi_rank); ei < ne; ei += size_t(mpi_size)) {
    const auto& e = *edge_list[ei];
    const int cf = interior(e);
    if (cf < 0) continue;
    const auto center = Lerp(e.p0,e.p1,.5);
    const auto pr = cad->ProjectOnSpecificFace(center,cf,false,false);
    const auto L = Norm(Sub(e.p1,e.p0));
    if (!pr.valid || !pr.in_trim || !(pr.distance>declared_error && pr.distance<=.5*L)) continue;
    const auto offset = Scale(Sub(pr.point,center),std::min(4./3.,.30*L/pr.distance));
    const auto previous = Scale(Add(Add(e.p0,e.p1),Scale(Add(e.ctrl[0],e.ctrl[1]),3.)),.125);
    const double before = Norm(Sub(pr.point,previous)), after = Norm(Sub(pr.point,Add(center,Scale(offset,.75))));
    if (!(before>Norm(Sub(previous,center)) && after<before)) continue;
    const bool ok = on_sheet(e,cf,e.inc_facets[0],pr.point) && on_sheet(e,cf,e.inc_facets[1],pr.point);
    if (!ok) continue;
    loc_edge_buf[6*ei] = offset.x;
    loc_edge_buf[6*ei+1] = offset.y;
    loc_edge_buf[6*ei+2] = offset.z;
    loc_edge_flags[ei] = 1;
  }
#ifdef HAVE_MPI
  if (mpi_size > 1) {
    MPI_Allreduce(MPI_IN_PLACE,loc_edge_buf.data(),int(ne*6),MPI_DOUBLE,MPI_SUM,MPI_COMM_WORLD);
    MPI_Allreduce(MPI_IN_PLACE,loc_edge_flags.data(),int(ne),MPI_INT,MPI_SUM,MPI_COMM_WORLD);
  }
#endif
  std::map<Id,size_t> index;
  for (size_t fi = 0; fi < nf; ++fi) index.emplace(facets[fi].id,fi);
  for (size_t ei = 0; ei < ne; ++ei) {
    if (!loc_edge_flags[ei]) continue;
    auto& e = *edge_list[ei];
    const auto old = e.ctrl;
    const Point offset{loc_edge_buf[6*ei],loc_edge_buf[6*ei+1],loc_edge_buf[6*ei+2]};
    e.ctrl = {Add(Lerp(e.p0,e.p1,1./3.),offset),Add(Lerp(e.p0,e.p1,2./3.),offset)};
    const Id a = e.inc_facets[0], b = e.inc_facets[1];
    const auto left = build_facet_net(index.at(a),false), right = build_facet_net(index.at(b),false);
    if (SU2NativeGeometry::MappedFacetReference::ValidCubicNet(left) &&
        SU2NativeGeometry::MappedFacetReference::ValidCubicNet(right)) {
      curves.at(a)=left;
      curves.at(b)=right;
      e.curved=true;
    } else {
      e.ctrl = old;
    }
  }

  if (mpi_rank == 0 && std::getenv("SU2_NATIVE_CAD2_DIAG")) {
    size_t n_cross = 0, n_curved_e = 0, n_straight_e = 0;
    for (size_t ei = 0; ei < ne; ++ei) {
      if (glob_edge_flags[ei] & 4) ++n_cross;
      if (edge_list[ei]->curved) ++n_curved_e;
      else ++n_straight_e;
    }
    std::cout << "CAD2_PROMOTE_DIAG edges_total=" << ne << " curved_edges=" << n_curved_e
              << " straight_edges=" << n_straight_e << " cross_face_proj=" << n_cross
              << " pn_center_fb=" << n_pn_fallback << " edge_damped=" << n_edge_damped
              << " edge_straightened=" << n_edge_straightened << std::endl;
  }

  for (const auto& f : facets) {
    const auto& net = curves.at(f.id);
    const bool ok = SU2NativeGeometry::MappedFacetReference::ValidCubicNet(net);
    if (!ok) {
      throw std::runtime_error("CAD promotion could not certify positive cubic Jacobian on facet " +
                               std::to_string(f.id));
    }
    const Point v_avg = Scale(Add(Add(net[0], net[1]), net[2]), 1.0 / 3.0);
    const double edge_scale = std::max({Norm(Sub(f.v[1].p, f.v[0].p)), Norm(Sub(f.v[2].p, f.v[1].p)),
                                        Norm(Sub(f.v[0].p, f.v[2].p)), 1e-12});
    const double bulge = Norm(Sub(net[9], v_avg));
    if (bulge > 1e-10 * edge_scale) ++stats.facets_curved;
    else ++stats.facets_flat_fallback;
    errors.emplace(f.id, declared_error);
    stats.max_patch_error = std::max(stats.max_patch_error, declared_error);
  }

  auto authority = std::make_shared<SU2NativeGeometry::MappedFacetReference>(
      fitted_ref, errors, 7, ceiling, /*reference_components=*/false, curves);
  SU2Native3D::BoundaryPoints points;
  std::vector<SU2Native3D::SurfaceFace> skin;
  skin.reserve(facets.size());
  for (const auto& f : facets) {
    skin.push_back({{f.v[0].id, f.v[1].id, f.v[2].id}, f.id});
    for (const auto& x : f.v) points.emplace(x.id, SU2Native3D::BoundaryPoint{x, authority->Vertex(x.id)});
  }
  auto param_state = std::make_shared<SU2Native3D::BoundaryParameterState>(authority, points, skin, 1, ceiling);
  param_state = param_state->WithCADAttachment(std::move(attachment));
  return PlanarReference::WithParameters(fitted_ref, std::move(param_state));
}

std::pair<uint64_t, uint64_t> CADModel3D::CacheStats() const { return {impl_->cache_hits, impl_->cache_misses}; }

CADProfileStats CADModel3D::ProfileStats() const {
  CADProfileStats s = impl_->prof;
  s.cache_hits = impl_->cache_hits;
  s.cache_misses = impl_->cache_misses;
  return s;
}

CADChainCacheStats CADModel3D::ChainCacheStats() const {
  std::lock_guard<std::mutex> lock(impl_->chain_cache_mutex);
  return impl_->chain_stats;
}

std::vector<std::vector<CADCurveChainSegment>> CADModel3D::CurveChains(int cf0, int cf1, bool has_affine,
                                                                       Point plane_p, Point plane_n, double plane_tol,
                                                                       bool bypass_cache) const {
  using Clock = std::chrono::steady_clock;
  const auto t_q0 = Clock::now();
  const bool use_cache = !bypass_cache && !impl_->chain_cache_off;

  Impl::ChainCacheKey key{};
  key.has_affine = has_affine;
  if (has_affine) {
    key.cf0 = (cf0 >= 0) ? cf0 : cf1;
    key.cf1 = -1;
    double nx = plane_n.x, ny = plane_n.y, nz = plane_n.z;
    const double nl = std::hypot(nx, ny, nz);
    if (nl > 1e-30) { nx /= nl; ny /= nl; nz /= nl; }
    // Canonical sign for plane normal so opposite-oriented facets on the same plane share one key.
    if (nx < -1e-12 || (std::abs(nx) <= 1e-12 && (ny < -1e-12 || (std::abs(ny) <= 1e-12 && nz < -1e-12)))) {
      nx = -nx; ny = -ny; nz = -nz;
    }
    const double d = -(nx * plane_p.x + ny * plane_p.y + nz * plane_p.z);
    key.qnx = std::llround(nx * 1e9);
    key.qny = std::llround(ny * 1e9);
    key.qnz = std::llround(nz * 1e9);
    key.qd = std::llround(d * 1e9);
    key.tol_bits = CanonicalCoordBits(plane_tol);
  } else {
    key.cf0 = std::min(cf0, cf1);
    key.cf1 = std::max(cf0, cf1);
  }

  if (use_cache) {
    std::lock_guard<std::mutex> lock(impl_->chain_cache_mutex);
    impl_->chain_stats.calls++;
    const auto it = impl_->chain_cache.find(key);
    if (it != impl_->chain_cache.end()) {
      impl_->chain_stats.hits++;
      impl_->chain_stats.eval_edges_saved += it->second.eval_edge_cost;
      impl_->chain_stats.query_seconds += std::chrono::duration<double>(Clock::now() - t_q0).count();
      return it->second.chains;
    }
  }

  const auto t_b0 = Clock::now();
  uint64_t eval_cost = 0;
  std::vector<int> shared_edges;
  std::set<std::array<int, 3>> junctions;
  auto plane_dist = [&](const Point& p) {
    return (p.x - plane_p.x) * plane_n.x + (p.y - plane_p.y) * plane_n.y + (p.z - plane_p.z) * plane_n.z;
  };
  if (has_affine) {
    const int cf = (cf0 >= 0) ? cf0 : cf1;
    for (int eid : FaceIncidentEdges(cf)) {
      const auto [tlo, thi] = EdgeParamBounds(eid);
      if (!(thi > tlo + 1e-12)) continue;
      Point p0{}, p1{}, pm{}, tan{};
      eval_cost += 3;
      if (!EvaluateEdge(eid, tlo, p0, tan) || !EvaluateEdge(eid, thi, p1, tan) ||
          !EvaluateEdge(eid, 0.5 * (tlo + thi), pm, tan))
        continue;
      if (std::abs(plane_dist(p0)) <= plane_tol && std::abs(plane_dist(p1)) <= plane_tol &&
          std::abs(plane_dist(pm)) <= plane_tol) {
        shared_edges.push_back(eid);
      }
    }
  } else if (cf0 >= 0 && cf1 >= 0 && cf0 != cf1) {
    const auto e0s = FaceIncidentEdges(cf0);
    const auto e1s = FaceIncidentEdges(cf1);
    for (int eid : e0s) {
      if (std::find(e1s.begin(), e1s.end(), eid) != e1s.end()) shared_edges.push_back(eid);
    }

    // Follow a physical crease across a smooth trim on one side. The three
    // incident curves must form a single unambiguous three-face junction.
    std::set<int> seen(shared_edges.begin(), shared_edges.end());
    for (size_t j = 0; j < shared_edges.size(); ++j) {
      const auto& edge = impl_->edges[shared_edges[j]];
      if (edge.smooth_seam) continue;
      for (int v : {edge.vertex0, edge.vertex1}) {
        if (v < 0 || !edge.Sharp(v == edge.vertex0 ? edge.first : edge.last)) continue;
        const auto& incident = impl_->vertices[v].incident_edges;
        if (incident.size() != 3) continue;
        int other = -1, seam = -1;
        for (int id : incident) {
          if (id == shared_edges[j]) continue;
          if (EdgeIsSmoothSeam(id)) seam = id;
          else other = id;
        }
        if (other < 0 || seam < 0) continue;
        const auto& next = impl_->edges[other];
        if (!next.Sharp(v == next.vertex0 ? next.first : next.last)) continue;
        const auto [f, g] = EdgeFaces(seam);
        if (!FacesSmoothAdjacent(f, g)) continue;
        const auto opposite = [&](const EdgeRecord& e) {
          if (e.face0 == f || e.face0 == g) return e.face1;
          if (e.face1 == f || e.face1 == g) return e.face0;
          return -1;
        };
        const int common = opposite(edge);
        if (common < 0 || common == f || common == g || common != opposite(next)) continue;
        if ((edge.face0 == f || edge.face1 == f) == (next.face0 == f || next.face1 == f)) continue;
        const int id = shared_edges[j];
        junctions.insert({v, std::min(id, other), std::max(id, other)});
        if (seen.insert(other).second) shared_edges.push_back(other);
      }
    }
  }
  std::sort(shared_edges.begin(), shared_edges.end());
  shared_edges.erase(std::unique(shared_edges.begin(), shared_edges.end()), shared_edges.end());

  std::vector<std::vector<CADCurveChainSegment>> result;
  if (shared_edges.size() >= 2) {
    std::map<int, std::vector<int>> v_to_edges;
    std::map<int, std::pair<int, int>> e_verts;
    for (int eid : shared_edges) {
      const auto [va, vb] = EdgeVertices(eid);
      e_verts[eid] = {va, vb};
      if (va >= 0) v_to_edges[va].push_back(eid);
      if (vb >= 0 && vb != va) v_to_edges[vb].push_back(eid);
    }
    std::set<int> visited;
    for (int seed : shared_edges) {
      if (visited.count(seed)) continue;
      std::vector<int> comp;
      std::vector<int> q{seed};
      visited.insert(seed);
      while (!q.empty()) {
        int cur = q.back();
        q.pop_back();
        comp.push_back(cur);
        const auto [va, vb] = e_verts[cur];
        for (int v : {va, vb}) {
          if (v < 0) continue;
          for (int nb : v_to_edges[v]) {
            if (visited.count(nb)) continue;
            if (!has_affine) {
              // Sharing an endpoint alone does not authorise a change of support.
              const auto [a, b] = EdgeFaces(cur);
              const auto [c, d] = EdgeFaces(nb);
              if (std::minmax(a, b) != std::minmax(c, d) &&
                  !junctions.count({v, std::min(cur, nb), std::max(cur, nb)})) continue;
            }
            visited.insert(nb);
            q.push_back(nb);
          }
        }
      }
      if (comp.size() < 2) continue;
      std::map<int, std::vector<int>> comp_v2e;
      bool simple = true;
      for (int eid : comp) {
        const auto [va, vb] = e_verts[eid];
        if (va < 0 || vb < 0 || va == vb) { simple = false; break; }
        comp_v2e[va].push_back(eid);
        comp_v2e[vb].push_back(eid);
      }
      std::vector<std::pair<int, int>> end_e_v;
      for (const auto& kv : comp_v2e) {
        if (kv.second.size() > 2) { simple = false; break; }
        if (kv.second.size() == 1) end_e_v.push_back({kv.second[0], kv.first});
      }
      if (!simple || end_e_v.size() != 2) continue;
      std::sort(end_e_v.begin(), end_e_v.end());  // canonical start: smaller end-edge ID
      std::vector<CADCurveChainSegment> chain;
      chain.reserve(comp.size());
      int cur_v = end_e_v[0].second;
      int cur_e = end_e_v[0].first;
      while (true) {
        const auto [tlo, thi] = EdgeParamBounds(cur_e);
        if (!(thi > tlo + 1e-12)) { chain.clear(); break; }
        Point p_lo{}, p_hi{}, tan{};
        eval_cost += 2;
        if (!EvaluateEdge(cur_e, tlo, p_lo, tan) || !EvaluateEdge(cur_e, thi, p_hi, tan)) {
          chain.clear();
          break;
        }
        const auto [va, vb] = e_verts[cur_e];
        const int next_v = (va == cur_v) ? vb : va;
        int dir = 1;
        if (!chain.empty()) {
          const auto& prev = chain.back();
          Point prev_end{}, t_dum{};
          eval_cost += 1;
          EvaluateEdge(prev.edge_id, prev.dir > 0 ? prev.t_hi : prev.t_lo, prev_end, t_dum);
          const double d_lo = std::hypot(p_lo.x - prev_end.x, p_lo.y - prev_end.y, p_lo.z - prev_end.z);
          const double d_hi = std::hypot(p_hi.x - prev_end.x, p_hi.y - prev_end.y, p_hi.z - prev_end.z);
          dir = (d_lo <= d_hi) ? 1 : -1;
        } else {
          const auto& next_edges = comp_v2e[next_v];
          const int next_e = (next_edges[0] == cur_e) ? next_edges[1] : next_edges[0];
          const auto [ntlo, nthi] = EdgeParamBounds(next_e);
          Point np0{}, np1{}, t_dum{};
          eval_cost += 2;
          if (EvaluateEdge(next_e, ntlo, np0, t_dum) && EvaluateEdge(next_e, nthi, np1, t_dum)) {
            const double d_hi = std::min(std::hypot(p_hi.x - np0.x, p_hi.y - np0.y, p_hi.z - np0.z),
                                         std::hypot(p_hi.x - np1.x, p_hi.y - np1.y, p_hi.z - np1.z));
            const double d_lo = std::min(std::hypot(p_lo.x - np0.x, p_lo.y - np0.y, p_lo.z - np0.z),
                                         std::hypot(p_lo.x - np1.x, p_lo.y - np1.y, p_lo.z - np1.z));
            dir = (d_hi <= d_lo) ? 1 : -1;
          }
        }
        chain.push_back({cur_e, dir, tlo, thi});
        const auto& inc_next = comp_v2e[next_v];
        if (inc_next.size() < 2) break;
        const int next_e = (inc_next[0] == cur_e) ? inc_next[1] : inc_next[0];
        cur_v = next_v;
        cur_e = next_e;
      }
      if (chain.size() == comp.size()) result.push_back(std::move(chain));
    }
  }

  const auto t_now = Clock::now();
  const double dt_build = std::chrono::duration<double>(t_now - t_b0).count();
  const double dt_query = std::chrono::duration<double>(t_now - t_q0).count();
  {
    std::lock_guard<std::mutex> lock(impl_->chain_cache_mutex);
    if (!use_cache) impl_->chain_stats.calls++;
    impl_->chain_stats.misses++;
    impl_->chain_stats.chains_built += result.size();
    impl_->chain_stats.build_seconds += dt_build;
    impl_->chain_stats.query_seconds += dt_query;
    if (use_cache) {
      auto [it, inserted] = impl_->chain_cache.emplace(key, Impl::ChainCacheEntry{result, eval_cost});
      if (inserted) {
        size_t entry_bytes = sizeof(Impl::ChainCacheKey) + sizeof(Impl::ChainCacheEntry) + 4 * sizeof(void*);
        for (const auto& c : it->second.chains)
          entry_bytes += sizeof(std::vector<CADCurveChainSegment>) + c.capacity() * sizeof(CADCurveChainSegment);
        impl_->chain_stats.resident_bytes += entry_bytes;
      }
    }
  }
  return result;
}

namespace {
// Convexity of the underlying plane alone says nothing about holes or concave trims.
bool ConvexPlanarTrim(const FaceRecord& face) {
  if (face.adaptor->GetType() != GeomAbs_Plane) return false;
  TopExp_Explorer wire(face.face, TopAbs_WIRE);
  if (!wire.More()) return false;
  wire.Next();
  if (wire.More()) return false;
  std::vector<std::array<gp_Pnt2d, 2>> sides;
  for (TopExp_Explorer it(face.face, TopAbs_EDGE); it.More(); it.Next()) {
    BRepAdaptor_Curve2d curve(TopoDS::Edge(it.Current()), face.face);
    if (curve.GetType() != GeomAbs_Line) return false;
    sides.push_back({curve.Value(curve.FirstParameter()), curve.Value(curve.LastParameter())});
  }
  for (const auto& [a, b] : sides) {
    bool left = false, right = false;
    for (const auto& side : sides) {
      for (const auto& p : side) {
        const double det = (b.X() - a.X()) * (p.Y() - a.Y()) - (b.Y() - a.Y()) * (p.X() - a.X());
        left |= det > 0;
        right |= det < 0;
      }
    }
    if (left == right) return false;
  }
  return sides.size() >= 3;
}

// A ball containing the whole parametric patch can be compared with one known mesh point.
// OCCT's Add uses exact elementary bounds or poles here. Its sampled fallback cannot prove coverage.
bool CellInBall(const FaceRecord& face, double u, double v, double du, double dv, Point center, double radius) {
  if (radius < 0) return false;
  switch (face.adaptor->GetType()) {
    case GeomAbs_Cylinder:
    case GeomAbs_Cone:
    case GeomAbs_Sphere:
    case GeomAbs_Torus:
    case GeomAbs_BezierSurface:
    case GeomAbs_BSplineSurface: break;
    default: return false;
  }
  Bnd_Box bounds;
  BndLib_AddSurface::Add(*face.adaptor, u, u + du, v, v + dv, 0., bounds);
  if (bounds.IsVoid() || bounds.IsOpen()) return false;
  const auto box = FromBndBox(bounds);
  if (!box.valid) return false;
  auto extent = [](double x, double lo, double hi) { return std::max(std::abs(x - lo), std::abs(x - hi)); };
  return std::hypot(extent(center.x, box.xmin, box.xmax), extent(center.y, box.ymin, box.ymax),
                    extent(center.z, box.zmin, box.zmax)) <= radius;
}
}  // namespace

#if defined(__SIZEOF_INT128__) && !defined(__FAST_MATH__)
#include "CNativeCADCoverage3D.inc"
#endif

CADHausdorffCertificate CADModel3D::MeasureWall(CADWallSamples* samples, size_t max_gaps,
                                                     const std::vector<std::array<Point, 3>>& mesh_tris,
                                                     const std::vector<double>& tri_tolerances, double global_tol,
                                                     double ref_deflection,
                                                     const std::set<int>* active_cad_faces,
                                                     const std::map<int, double>* face_tolerances
#ifdef HAVE_MPI
                                                     , MPI_Comm comm
#endif
                                                     ) const {
  CADHausdorffCertificate cert;
  if (mesh_tris.empty() || impl_->faces.empty()) {
    cert.verdict = CADHausdorffCertificate::Verdict::Incomplete;
    cert.within_tolerance = false;
    return cert;
  }
  const bool restricted = active_cad_faces && !active_cad_faces->empty();
  std::vector<uint8_t> selected(impl_->faces.size(), !restricted);
  if (restricted) {
    for (const int f : *active_cad_faces) {
      if (f < 0 || size_t(f) >= selected.size()) return cert;
      selected[size_t(f)] = 1;
    }
  }
  auto active = [&](int f) { return f >= 0 && size_t(f) < selected.size() && selected[size_t(f)]; };
  std::vector<int> edge_support;
  edge_support.reserve(impl_->edges.size());
  for (const auto& edge : impl_->edges) {
    edge_support.push_back(active(edge.face0) ? edge.face0 : (active(edge.face1) ? edge.face1 : -1));
  }
  std::vector<uint8_t> convex(selected.size());
  for (size_t i = 0; i < selected.size(); ++i) {
    if (!selected[i]) continue;
    try {
      convex[i] = ConvexPlanarTrim(impl_->faces[i]);
    } catch (const Standard_Failure&) {
      convex[i] = 0;
    }
  }
  int mpi_rank = 0, mpi_size = 1;
#ifdef HAVE_MPI
  int mpi_init = 0;
  MPI_Initialized(&mpi_init);
  if (mpi_init && comm != MPI_COMM_NULL) {
    MPI_Comm_rank(comm, &mpi_rank);
    MPI_Comm_size(comm, &mpi_size);
  }
#endif
  double max_tol = std::max(global_tol, 1e-4);
  for (double t : tri_tolerances) max_tol = std::max(max_tol, t);
  const double max_search = std::max(100.0 * max_tol, 25.0);

  // 1. M -> S witnesses: centroid + 6 vertices/midpoints + 3 interior sub-centroids (10 points),
  // plus 3 adaptive refinement points when tri_max > 0.5 * tol_i.
  // Strictly enforces trimmed domains (no require_in_trim=false fallback; edge fallback only on actual B-Rep edges).
  constexpr std::array<std::array<double, 3>, 9> kW9{{{1.0, 0.0, 0.0},
                                                       {0.0, 1.0, 0.0},
                                                       {0.0, 0.0, 1.0},
                                                       {0.5, 0.5, 0.0},
                                                       {0.0, 0.5, 0.5},
                                                       {0.5, 0.0, 0.5},
                                                       {2.0 / 3.0, 1.0 / 6.0, 1.0 / 6.0},
                                                       {1.0 / 6.0, 2.0 / 3.0, 1.0 / 6.0},
                                                       {1.0 / 6.0, 1.0 / 6.0, 2.0 / 3.0}}};
  constexpr std::array<std::array<double, 3>, 3> kW3Extra{{{0.25, 0.375, 0.375},
                                                           {0.375, 0.25, 0.375},
                                                           {0.375, 0.375, 0.25}}};
  const size_t nt = mesh_tris.size();
  cert.mesh_triangles_checked = nt;
  std::vector<double> loc_m2s(nt, 0.0);
  std::vector<int> loc_m2s_face(nt, -1);
  std::vector<uint8_t> loc_m2s_ptype(nt, 0), loc_winner(nt, 0);
  uint64_t loc_m_exceed = 0;
  uint64_t loc_unproven_m = 0;
  uint64_t loc_failed_proj = 0;
  int last_face_hint = -1;
  auto query_point_dist = [&](Point q, const CADEntityAssociation& hint, double /*tol_hint*/,
                              uint8_t& proj_type) -> CADProjection {
    CADProjection best;
    best.distance = max_search;
    proj_type = 2;  // failed unless resolved
    // CAD-7E: ProjectLocal acts strictly as an upper-bound seed to tighten search_cap for global AABB pruning;
    // never early-return before verifying all B-Rep faces and trim edges potentially closer than best.distance.
    if (hint.dim == 2 && hint.entity_id >= 0) {
      const auto pr = ProjectLocal(q, hint, max_search, nullptr, /*allow_smooth_seam_cross=*/true);
      if (pr.valid && pr.in_trim && active(pr.face_id) && pr.distance <= max_search) {
        best = pr;
        proj_type = 0;
      }
    }
    const double search_cap = best.valid ? std::min(max_search, best.distance + 1e-12) : max_search;
    const auto gpr = ProjectToSelectedFace(q, last_face_hint, nullptr, search_cap, true, selected);
    if (gpr.valid && gpr.in_trim &&
        (!best.valid || gpr.distance < best.distance - 1e-12 ||
         (std::abs(gpr.distance - best.distance) <= 1e-12 && gpr.face_id < best.face_id))) {
      best = gpr;
      proj_type = 0;
    }
    // Exact B-Rep trim-edge projection fallback (never accepts untrimmed surface extensions).
    Point ep{};
    double ed = best.valid ? best.distance : max_search;
    double t = 0.0;
    const int eid = ProjectToSelectedEdge(q, ed, ep, t, ed, false, edge_support);
    if (eid >= 0 && (!best.valid || ed < best.distance - 1e-12)) {
      best.valid = true;
      best.in_trim = true;
      best.point = ep;
      best.distance = ed;
      best.face_id = edge_support[size_t(eid)];
      proj_type = 1;
    }
    return best;
  };
  auto weighted_point = [](const std::array<Point, 3>& T, const std::array<double, 3>& w) {
    return Add(Add(Scale(T[0], w[0]), Scale(T[1], w[1])), Scale(T[2], w[2]));
  };
  for (size_t i = size_t(mpi_rank); i < nt; i += size_t(mpi_size)) {
    const auto& T = mesh_tris[i];
    const double tol_i = (i < tri_tolerances.size() && tri_tolerances[i] > 0.0) ? tri_tolerances[i] : global_tol;
    const Point centroid{(T[0].x + T[1].x + T[2].x) / 3.0,
                         (T[0].y + T[1].y + T[2].y) / 3.0,
                         (T[0].z + T[1].z + T[2].z) / 3.0};
    double tri_max = 0.0;
    bool tri_has_valid = false;
    int tri_face = -1;
    uint8_t tri_ptype = 0;
    CADEntityAssociation tri_hint{};
    uint8_t ptype = 2;
    const auto pc = query_point_dist(centroid, tri_hint, tol_i, ptype);
    if (pc.valid) {
      tri_has_valid = true;
      if (pc.face_id >= 0) {
        last_face_hint = pc.face_id;
        tri_face = pc.face_id;
        tri_hint = {2, pc.face_id, pc.u, pc.v};
      }
      tri_max = std::max(tri_max, pc.distance);
      tri_ptype = ptype;
    } else {
      // P0.4: Failed projection records Incomplete (failed_projections), never fabricates a VIOLATED max_search distance.
      ++loc_failed_proj;
      tri_ptype = 2;
    }
    uint8_t sample = 0;
    auto eval_weight = [&](const std::array<double, 3>& w) {
      ++sample;
      const Point q = weighted_point(T, w);
      uint8_t pt = 2;
      const auto pr = query_point_dist(q, tri_hint, tol_i, pt);
      if (pr.valid) {
        tri_has_valid = true;
        if (pr.distance > tri_max || tri_ptype == 2) {
          loc_winner[i] = sample;
          tri_max = pr.distance;
          tri_ptype = pt;
          if (pr.face_id >= 0) tri_face = pr.face_id;
        }
      } else {
        ++loc_failed_proj;
        if (!tri_has_valid) tri_ptype = 2;
      }
      return pr.valid ? pr.face_id : -1;
    };
    // The first three weights are the vertices. Their projections bound the entire triangle
    // only on a common convex support. Otherwise use distance to the centroid witness.
    const int support = eval_weight(kW9[0]);
    bool convex_support = active(support) && convex[size_t(support)];
    for (size_t j = 1; j < kW9.size(); ++j) {
      const int f = eval_weight(kW9[j]);
      if (j < 3 && f != support) convex_support = false;
    }
    if (tri_max > 0.5 * tol_i) {
      for (const auto& w : kW3Extra) eval_weight(w);
    }
    loc_m2s[i] = tri_max;
    loc_m2s_face[i] = tri_face;
    loc_m2s_ptype[i] = tri_ptype;
    if (tri_has_valid && tri_max > tol_i) {
      ++loc_m_exceed;
    } else if (!convex_support) {
      auto in_ball = [&](Point a) { return Norm(Sub(a, pc.point)) <= tol_i; };
      if (pc.valid && std::all_of(T.begin(), T.end(), in_ball)) continue;
      // On a shared edge the closest-face tie can select the neighboring plane.
      auto on_plane = [&](Point a) {
        const auto q = ProjectOnSpecificFace(a, pc.face_id, false, false);
        return q.valid && q.in_trim && q.distance <= tol_i;
      };
      if (!pc.valid || !active(pc.face_id) || !convex[size_t(pc.face_id)] ||
          !std::all_of(T.begin(), T.end(), on_plane))
        ++loc_unproven_m;
    }
  }
  std::vector<double> glob_m2s(nt, 0.0);
  std::vector<int> glob_m2s_face(nt, -1);
  std::vector<uint8_t> glob_m2s_ptype(nt, 0), glob_winner(nt, 0);
  uint64_t glob_m_exceed = 0;
  uint64_t glob_unproven_m = loc_unproven_m;
  uint64_t glob_failed_proj = 0;
#ifdef HAVE_MPI
  if (mpi_size > 1) {
    MPI_Allreduce(loc_m2s.data(), glob_m2s.data(), int(nt), MPI_DOUBLE, MPI_SUM, comm);
    MPI_Allreduce(loc_m2s_face.data(), glob_m2s_face.data(), int(nt), MPI_INT, MPI_MAX, comm);
    MPI_Allreduce(loc_m2s_ptype.data(), glob_m2s_ptype.data(), int(nt), MPI_UINT8_T, MPI_MAX, comm);
    MPI_Allreduce(loc_winner.data(), glob_winner.data(), int(nt), MPI_UINT8_T, MPI_MAX, comm);
    MPI_Allreduce(&loc_m_exceed, &glob_m_exceed, 1, MPI_UINT64_T, MPI_SUM, comm);
    MPI_Allreduce(&loc_unproven_m, &glob_unproven_m, 1, MPI_UINT64_T, MPI_SUM, comm);
    MPI_Allreduce(&loc_failed_proj, &glob_failed_proj, 1, MPI_UINT64_T, MPI_SUM, comm);
  } else
#endif
  {
    glob_m2s.swap(loc_m2s);
    glob_m2s_face.swap(loc_m2s_face);
    glob_m2s_ptype.swap(loc_m2s_ptype);
    glob_winner.swap(loc_winner);
    glob_m_exceed = loc_m_exceed;
    glob_failed_proj = loc_failed_proj;
  }
  cert.mesh_exceeding_tol = size_t(glob_m_exceed);
  cert.unproven_mesh_triangles = size_t(glob_unproven_m);
  cert.failed_projections = size_t(glob_failed_proj);
  if (samples) {
    samples->forward = std::move(glob_m2s);
    if (max_gaps) {
#if defined(__SIZEOF_INT128__) && !defined(__FAST_MATH__)
      for (size_t i=0; i<selected.size(); ++i)
        if (int(i%mpi_size)!=mpi_rank) selected[i]=0;
      try {
        coverage::Prove(impl_->faces, selected, mesh_tris, tri_tolerances, global_tol, face_tolerances,
                        samples, max_gaps);
      } catch (const coverage::Incomplete&) {
        samples->truncated = true;
      } catch (const Standard_Failure&) {
        samples->truncated = true;
      }
#else
      samples->truncated = true;
#endif
    }
    return cert;
  } else if (!glob_m2s.empty()) {
    std::vector<size_t> order(nt);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return glob_m2s[a] < glob_m2s[b]; });
    cert.mesh_to_cad_p99 = glob_m2s[order[std::min(nt - 1, size_t(0.99 * nt))]];
    cert.mesh_to_cad_max = glob_m2s[order.back()];
    const size_t n_worst = std::min<size_t>(10, nt);
    cert.worst_m2s.reserve(n_worst);
    for (size_t k = 0; k < n_worst; ++k) {
      const size_t idx = order[nt - 1 - k];
      const auto& T = mesh_tris[idx];
      const Point c{(T[0].x + T[1].x + T[2].x) / 3.0, (T[0].y + T[1].y + T[2].y) / 3.0,
                    (T[0].z + T[1].z + T[2].z) / 3.0};
      const double tol_i =
          (idx < tri_tolerances.size() && tri_tolerances[idx] > 0.0) ? tri_tolerances[idx] : global_tol;
      const auto winner = glob_winner[idx];
      Point p = c;
      if (winner > 0) {
        const size_t j = winner - 1;
        p = weighted_point(T, j < kW9.size() ? kW9[j] : kW3Extra[j - kW9.size()]);
      }
      cert.worst_m2s.push_back({glob_m2s[idx], tol_i, glob_m2s_face[idx], p, glob_m2s_ptype[idx]});
    }
  }

  // 2. S -> M via deterministic error-bounded UV reference sampling of every trimmed TopoDS_Face.
  // Build AABB per mesh triangle and a uniform 3D spatial hash grid for exact point-to-triangle distance.
  std::vector<AABB> tri_boxes(nt);
  AABB mesh_box;
  mesh_box.xmin = mesh_box.ymin = mesh_box.zmin = std::numeric_limits<double>::infinity();
  mesh_box.xmax = mesh_box.ymax = mesh_box.zmax = -std::numeric_limits<double>::infinity();
  for (size_t i = 0; i < nt; ++i) {
    const auto& T = mesh_tris[i];
    AABB b;
    b.xmin = std::min({T[0].x, T[1].x, T[2].x});
    b.ymin = std::min({T[0].y, T[1].y, T[2].y});
    b.zmin = std::min({T[0].z, T[1].z, T[2].z});
    b.xmax = std::max({T[0].x, T[1].x, T[2].x});
    b.ymax = std::max({T[0].y, T[1].y, T[2].y});
    b.zmax = std::max({T[0].z, T[1].z, T[2].z});
    b.valid = true;
    tri_boxes[i] = b;
    mesh_box.xmin = std::min(mesh_box.xmin, b.xmin);
    mesh_box.ymin = std::min(mesh_box.ymin, b.ymin);
    mesh_box.zmin = std::min(mesh_box.zmin, b.zmin);
    mesh_box.xmax = std::max(mesh_box.xmax, b.xmax);
    mesh_box.ymax = std::max(mesh_box.ymax, b.ymax);
    mesh_box.zmax = std::max(mesh_box.zmax, b.zmax);
  }
  const double mesh_diag = std::hypot(mesh_box.xmax - mesh_box.xmin,
                                      mesh_box.ymax - mesh_box.ymin,
                                      mesh_box.zmax - mesh_box.zmin);
  const double diag = std::max(mesh_diag, 1.0);
  const double cell_h = std::max(diag / 48.0, 1e-3);
  const double inv_h = 1.0 / cell_h;
  auto cell_key = [](int ix, int iy, int iz) -> uint64_t {
    return (uint64_t(uint32_t(ix + 1048576)) << 42) | (uint64_t(uint32_t(iy + 1048576)) << 21) |
           uint64_t(uint32_t(iz + 1048576));
  };
  std::map<uint64_t, WallBucket> grid;
  for (size_t i = 0; i < nt; ++i) {
    const auto& b = tri_boxes[i];
    const int x0 = int(std::floor((b.xmin - mesh_box.xmin) * inv_h));
    const int x1 = int(std::floor((b.xmax - mesh_box.xmin) * inv_h));
    const int y0 = int(std::floor((b.ymin - mesh_box.ymin) * inv_h));
    const int y1 = int(std::floor((b.ymax - mesh_box.ymin) * inv_h));
    const int z0 = int(std::floor((b.zmin - mesh_box.zmin) * inv_h));
    const int z1 = int(std::floor((b.zmax - mesh_box.zmin) * inv_h));
    for (int ix = x0; ix <= x1; ++ix)
      for (int iy = y0; iy <= y1; ++iy)
        for (int iz = z0; iz <= z1; ++iz) grid[cell_key(ix, iy, iz)].ids.push_back(uint32_t(i));
  }
  for (auto& entry : grid) {
    auto& bucket = entry.second;
    bucket.Build(tri_boxes, 0, bucket.ids.size());
  }

  // Exact point-to-mesh distance (and nearest triangle index): ring expansion terminates ONLY when
  // best_d2 <= exact lower bound to all unvisited cells outside the expanded ring; otherwise falls back
  // to AABB-pruned exhaustive scan.
  auto dist_to_mesh = [&](Point q, int* nearest_tri_out = nullptr) -> double {
    const int cx = int(std::floor((q.x - mesh_box.xmin) * inv_h));
    const int cy = int(std::floor((q.y - mesh_box.ymin) * inv_h));
    const int cz = int(std::floor((q.z - mesh_box.zmin) * inv_h));
    double best_d2 = std::numeric_limits<double>::infinity();
    int best_ti = -1;
    bool certified_exact = false;
    for (int ring = 0; ring <= 3; ++ring) {
      for (int dx = -ring; dx <= ring; ++dx)
        for (int dy = -ring; dy <= ring; ++dy)
          for (int dz = -ring; dz <= ring; ++dz) {
            if (ring > 0 && std::abs(dx) < ring && std::abs(dy) < ring && std::abs(dz) < ring) continue;
            const auto it = grid.find(cell_key(cx + dx, cy + dy, cz + dz));
            if (it == grid.end()) continue;
            it->second.Nearest(q, tri_boxes, mesh_tris, best_d2, best_ti);
          }
      const double dx_lo = q.x - (mesh_box.xmin + double(cx - ring) * cell_h);
      const double dx_hi = (mesh_box.xmin + double(cx + ring + 1) * cell_h) - q.x;
      const double dy_lo = q.y - (mesh_box.ymin + double(cy - ring) * cell_h);
      const double dy_hi = (mesh_box.ymin + double(cy + ring + 1) * cell_h) - q.y;
      const double dz_lo = q.z - (mesh_box.zmin + double(cz - ring) * cell_h);
      const double dz_hi = (mesh_box.zmin + double(cz + ring + 1) * cell_h) - q.z;
      const double min_out = std::max(0.0, std::min({dx_lo, dx_hi, dy_lo, dy_hi, dz_lo, dz_hi}));
      if (best_d2 <= min_out * min_out) {
        certified_exact = true;
        break;
      }
    }
    if (!certified_exact) {
      for (size_t ti = 0; ti < nt; ++ti) {
        if (tri_boxes[ti].MinDistSq(q) >= best_d2) continue;
        const double d2 = PointToTriangleDistSq(q, mesh_tris[ti][0], mesh_tris[ti][1], mesh_tris[ti][2]);
        if (d2 < best_d2) {
          best_d2 = d2;
          best_ti = int(ti);
        }
      }
    }
    if (nearest_tri_out) *nearest_tri_out = best_ti;
    return std::sqrt(best_d2);
  };

  // P0.4: Adaptive UV domain-covering S -> M certification.
  // Every non-OUT UV cell (plus domain boundaries / trim edges) is evaluated against dist_to_mesh.
  // - A verified point distance d > face_tol proves a VIOLATED sample (loc_s_exceed).
  // - On a plane the affine image of each UV triangle is bounded by its corners. Elsewhere
  //   midpoint deflection guides sampling only. A curved leaf needs an independent enclosure.
  std::vector<double> loc_s2m_dists;
  std::vector<CADHausdorffCertificate::WorstSample> loc_worst_s2m;
  double loc_ref_defl = (ref_deflection > 0.0) ? ref_deflection : 0.0;
  uint64_t loc_s_exceed = 0;
  uint64_t loc_expected_faces = 0;
  uint64_t loc_covered_faces = 0;
  uint64_t loc_occt_exc = 0;
  uint64_t loc_depth_exh = 0;
  uint64_t loc_unproven_s = 0;
  constexpr int kBaseGridN = 16;
  constexpr int kMaxSubdivDepth = 6;  // Up to 1024x1024 effective UV resolution.
  auto record_s2m_sample = [&](Point q, double face_tol, int fid, int* nearest_tri_out = nullptr) -> double {
    const double d = dist_to_mesh(q, nearest_tri_out);
    loc_s2m_dists.push_back(d);
    if (d > face_tol) ++loc_s_exceed;
    loc_worst_s2m.push_back({d, face_tol, fid, q, 0});
    return d;
  };
  auto tri_covers_3pts = [&](int ti, Point a, Point b, Point c, double max_d) -> bool {
    if (ti < 0 || size_t(ti) >= nt || max_d < 0.0) return false;
    const double max_d2 = max_d * max_d;
    const auto& T = mesh_tris[size_t(ti)];
    return PointToTriangleDistSq(a, T[0], T[1], T[2]) <= max_d2 &&
           PointToTriangleDistSq(b, T[0], T[1], T[2]) <= max_d2 &&
           PointToTriangleDistSq(c, T[0], T[1], T[2]) <= max_d2;
  };
  for (size_t fi = size_t(mpi_rank); fi < impl_->faces.size(); fi += size_t(mpi_size)) {
    if (!selected[fi]) continue;
    ++loc_expected_faces;
    const size_t samples_before = loc_s2m_dists.size();
    const auto& rec = impl_->faces[fi];
    double face_tol = global_tol;
    if (face_tolerances) {
      const auto it = face_tolerances->find(int(fi));
      if (it != face_tolerances->end() && it->second > 0.0) face_tol = it->second;
    }
    // A thin trimmed region can miss every grid point. Visit both sides of periodic seams.
    std::vector<Bnd_Box2d> trim_boxes;
    try {
      for (TopExp_Explorer it(rec.face, TopAbs_EDGE); it.More(); it.Next()) {
        const auto& edge = TopoDS::Edge(it.Current());
        Bnd_Box2d box;
        BRepTools::AddUVBounds(rec.face, edge, box);
        double lo = 0.0, hi = 0.0;
        const auto curve = BRep_Tool::CurveOnSurface(edge, rec.face, lo, hi);
        if (box.IsVoid() || curve.IsNull() || !std::isfinite(lo) || !std::isfinite(hi)) {
          ++loc_occt_exc;
          continue;
        }
        trim_boxes.push_back(box);
        for (double t : {lo, .5 * (lo + hi), hi}) {
          const gp_Pnt2d uv = curve->Value(t);
          const auto st = rec.fclass->Perform(uv);
          if (st == TopAbs_OUT) {
            // A p-curve on the trimming edge can round outside. Measure it and require continuous coverage.
            ++loc_unproven_s;
          } else if (st != TopAbs_IN && st != TopAbs_ON) {
            ++loc_occt_exc;
            continue;
          }
          const gp_Pnt p = rec.surface->Value(uv.X(), uv.Y());
          record_s2m_sample({p.X(), p.Y(), p.Z()}, face_tol, int(fi));
        }
      }
    } catch (const Standard_Failure&) {
      ++loc_occt_exc;
    }
    const double du0 = (rec.umax - rec.umin) / double(kBaseGridN);
    const double dv0 = (rec.vmax - rec.vmin) / double(kBaseGridN);
    const double eps_u = 1e-12 * std::max(1.0, std::abs(rec.umax - rec.umin));
    const double eps_v = 1e-12 * std::max(1.0, std::abs(rec.vmax - rec.vmin));
    struct UVCell { double u0, v0, du, dv; int depth; };
    std::vector<UVCell> stack;
    stack.reserve(kBaseGridN * kBaseGridN * 2);
    for (int iu = 0; iu < kBaseGridN; ++iu)
      for (int iv = 0; iv < kBaseGridN; ++iv)
        stack.push_back({rec.umin + double(iu) * du0, rec.vmin + double(iv) * dv0, du0, dv0, 0});
    while (!stack.empty()) {
      const UVCell c = stack.back();
      stack.pop_back();
      const double um = c.u0 + 0.5 * c.du;
      const double vm = c.v0 + 0.5 * c.dv;
      try {
        const TopAbs_State center_st = rec.fclass->Perform(gp_Pnt2d(um, vm));
        const TopAbs_State st00 = rec.fclass->Perform(gp_Pnt2d(c.u0, c.v0));
        const TopAbs_State st10 = rec.fclass->Perform(gp_Pnt2d(c.u0 + c.du, c.v0));
        const TopAbs_State st01 = rec.fclass->Perform(gp_Pnt2d(c.u0, c.v0 + c.dv));
        const TopAbs_State st11 = rec.fclass->Perform(gp_Pnt2d(c.u0 + c.du, c.v0 + c.dv));
        const bool any_corner_in =
            (st00 != TopAbs_OUT) || (st10 != TopAbs_OUT) || (st01 != TopAbs_OUT) || (st11 != TopAbs_OUT);
        if (center_st == TopAbs_UNKNOWN || st00 == TopAbs_UNKNOWN || st10 == TopAbs_UNKNOWN ||
            st01 == TopAbs_UNKNOWN || st11 == TopAbs_UNKNOWN) {
          ++loc_occt_exc;
          continue;
        }
        if (center_st == TopAbs_OUT && !any_corner_in) {
          Bnd_Box2d cell;
          cell.Update(c.u0, c.v0, c.u0 + c.du, c.v0 + c.dv);
          if (std::all_of(trim_boxes.begin(), trim_boxes.end(), [&](const auto& b) { return b.IsOut(cell); }))
            continue;
        }
        const gp_Pnt pm = rec.surface->Value(um, vm);
        const Point q{pm.X(), pm.Y(), pm.Z()};
        const gp_Pnt gp00 = rec.surface->Value(c.u0, c.v0);
        const gp_Pnt gp11 = rec.surface->Value(c.u0 + c.du, c.v0 + c.dv);
        const gp_Pnt gp10 = rec.surface->Value(c.u0 + c.du, c.v0);
        const gp_Pnt gp01 = rec.surface->Value(c.u0, c.v0 + c.dv);
        const Point p00{gp00.X(), gp00.Y(), gp00.Z()};
        const Point p11{gp11.X(), gp11.Y(), gp11.Z()};
        const Point p10{gp10.X(), gp10.Y(), gp10.Z()};
        const Point p01{gp01.X(), gp01.Y(), gp01.Z()};
        const Point lin1{0.5 * (p00.x + p11.x), 0.5 * (p00.y + p11.y), 0.5 * (p00.z + p11.z)};
        const Point lin2{0.5 * (p10.x + p01.x), 0.5 * (p10.y + p01.y), 0.5 * (p10.z + p01.z)};
        const double defl = std::max(Norm(Sub(q, lin1)), Norm(Sub(q, lin2)));
        const double cell_rad = 0.5 * std::max(Norm(Sub(p11, p00)), Norm(Sub(p10, p01)));

        int tri_c = -1, tri00 = -1, tri10 = -1, tri01 = -1, tri11 = -1;
        // An exterior center may bound a whole cell but cannot witness a violation.
        const double d_center = center_st == TopAbs_OUT ? dist_to_mesh(q, &tri_c)
                                                       : record_s2m_sample(q, face_tol, int(fi), &tri_c);
        const bool on_bdy = (c.u0 <= rec.umin + eps_u) || (c.u0 + c.du >= rec.umax - eps_u) ||
                            (c.v0 <= rec.vmin + eps_v) || (c.v0 + c.dv >= rec.vmax - eps_v);
        bool any_corner_violated = false;
        auto eval_corner = [&](TopAbs_State st, Point pc, int& tri_out) {
          if (st == TopAbs_OUT) return;
          double dc = on_bdy ? record_s2m_sample(pc, face_tol, int(fi), &tri_out) : dist_to_mesh(pc, &tri_out);
          if (dc > face_tol) {
            any_corner_violated = true;
            if (!on_bdy) {
              loc_s2m_dists.push_back(dc);
              ++loc_s_exceed;
              loc_worst_s2m.push_back({dc, face_tol, int(fi), pc, 0});
            }
          }
        };
        eval_corner(st00, p00, tri00);
        eval_corner(st10, p10, tri10);
        eval_corner(st01, p01, tri01);
        eval_corner(st11, p11, tri11);

        // If a violation is already proven in this cell, no need to subdivide just to prove coverage.
        if ((center_st != TopAbs_OUT && d_center > face_tol) || any_corner_violated) {
          loc_ref_defl = std::max(loc_ref_defl, defl);
          continue;
        }

        // Certificate (a): scale-invariant convex-triangle coverage of the two UV sub-triangles
        // (p00, p10, p11) and (p00, p11, p01), or (p00, p10, p01) and (p10, p11, p01).
        bool stop_sampling = (d_center + cell_rad + defl <= face_tol);
        if (!stop_sampling && defl <= face_tol) {
          const double rem = face_tol - defl;
          const std::array<int, 5> cands{tri_c, tri00, tri10, tri01, tri11};
          auto any_covers = [&](Point a, Point b, Point cc) -> bool {
            for (int ti : cands)
              if (tri_covers_3pts(ti, a, b, cc, rem)) return true;
            return false;
          };
          const bool diag1_ok = any_covers(p00, p10, p11) && any_covers(p00, p11, p01);
          const bool diag2_ok = !diag1_ok && any_covers(p00, p10, p01) && any_covers(p10, p11, p01);
          stop_sampling = diag1_ok || diag2_ok;
        }

        if (!stop_sampling) {
          if (c.depth < kMaxSubdivDepth) {
            const double hdu = 0.5 * c.du, hdv = 0.5 * c.dv;
            stack.push_back({c.u0, c.v0, hdu, hdv, c.depth + 1});
            stack.push_back({c.u0 + hdu, c.v0, hdu, hdv, c.depth + 1});
            stack.push_back({c.u0, c.v0 + hdv, hdu, hdv, c.depth + 1});
            stack.push_back({c.u0 + hdu, c.v0 + hdv, hdu, hdv, c.depth + 1});
            continue;
          }
          ++loc_depth_exh;
        } else if (rec.adaptor->GetType() != GeomAbs_Plane) {
          // A forward violation already rules out a pass. Still collect comparable inverse witnesses.
          // A ball that cannot contain two opposite corners cannot enclose this parameter cell.
          const double radius = face_tol - d_center;
          if (cert.mesh_exceeding_tol || cell_rad > radius || !CellInBall(rec, c.u0, c.v0, c.du, c.dv, q, radius))
            ++loc_unproven_s;
        }
        loc_ref_defl = std::max(loc_ref_defl, defl);
      } catch (const Standard_Failure&) {
        ++loc_occt_exc;
      }
    }
    if (loc_s2m_dists.size() > samples_before) ++loc_covered_faces;
  }
  std::sort(loc_worst_s2m.begin(), loc_worst_s2m.end(),
            [](const auto& a, const auto& b) { return a.dist > b.dist; });
  if (loc_worst_s2m.size() > 10) loc_worst_s2m.resize(10);

  std::vector<double> glob_s2m_dists;
  double glob_ref_defl = loc_ref_defl;
  uint64_t glob_s_exceed = loc_s_exceed;
  uint64_t glob_expected_faces = loc_expected_faces;
  uint64_t glob_covered_faces = loc_covered_faces;
  uint64_t glob_occt_exc = loc_occt_exc;
  uint64_t glob_depth_exh = loc_depth_exh;
  uint64_t glob_unproven_s = loc_unproven_s;
  std::vector<CADHausdorffCertificate::WorstSample> all_worst_s2m = loc_worst_s2m;
#ifdef HAVE_MPI
  if (mpi_size > 1) {
    MPI_Allreduce(&loc_ref_defl, &glob_ref_defl, 1, MPI_DOUBLE, MPI_MAX, comm);
    MPI_Allreduce(&loc_s_exceed, &glob_s_exceed, 1, MPI_UINT64_T, MPI_SUM, comm);
    MPI_Allreduce(&loc_expected_faces, &glob_expected_faces, 1, MPI_UINT64_T, MPI_SUM, comm);
    MPI_Allreduce(&loc_covered_faces, &glob_covered_faces, 1, MPI_UINT64_T, MPI_SUM, comm);
    MPI_Allreduce(&loc_occt_exc, &glob_occt_exc, 1, MPI_UINT64_T, MPI_SUM, comm);
    MPI_Allreduce(&loc_depth_exh, &glob_depth_exh, 1, MPI_UINT64_T, MPI_SUM, comm);
    MPI_Allreduce(&loc_unproven_s, &glob_unproven_s, 1, MPI_UINT64_T, MPI_SUM, comm);
    int loc_n = int(loc_s2m_dists.size());
    std::vector<int> counts(size_t(mpi_size), 0), displs(size_t(mpi_size), 0);
    MPI_Allgather(&loc_n, 1, MPI_INT, counts.data(), 1, MPI_INT, comm);
    int tot_n = 0;
    for (int r = 0; r < mpi_size; ++r) { displs[size_t(r)] = tot_n; tot_n += counts[size_t(r)]; }
    glob_s2m_dists.resize(size_t(tot_n));
    MPI_Allgatherv(loc_s2m_dists.data(), loc_n, MPI_DOUBLE, glob_s2m_dists.data(), counts.data(), displs.data(),
                   MPI_DOUBLE, comm);
    int loc_wb = int(loc_worst_s2m.size() * sizeof(CADHausdorffCertificate::WorstSample));
    std::vector<int> wcounts(size_t(mpi_size), 0), wdispls(size_t(mpi_size), 0);
    MPI_Allgather(&loc_wb, 1, MPI_INT, wcounts.data(), 1, MPI_INT, comm);
    int tot_wb = 0;
    for (int r = 0; r < mpi_size; ++r) { wdispls[size_t(r)] = tot_wb; tot_wb += wcounts[size_t(r)]; }
    all_worst_s2m.resize(size_t(tot_wb) / sizeof(CADHausdorffCertificate::WorstSample));
    MPI_Allgatherv(loc_worst_s2m.data(), loc_wb, MPI_BYTE, all_worst_s2m.data(), wcounts.data(), wdispls.data(),
                   MPI_BYTE, comm);
  } else
#endif
  {
    glob_s2m_dists.swap(loc_s2m_dists);
  }
  double glob_s2m_sampled_max = 0.0;
  double glob_s2m_p99 = 0.0;
  if (!glob_s2m_dists.empty()) {
    std::sort(glob_s2m_dists.begin(), glob_s2m_dists.end());
    glob_s2m_p99 = glob_s2m_dists[std::min(glob_s2m_dists.size() - 1, size_t(0.99 * glob_s2m_dists.size()))];
    glob_s2m_sampled_max = glob_s2m_dists.back();
  }
  std::sort(all_worst_s2m.begin(), all_worst_s2m.end(),
            [](const auto& a, const auto& b) { return a.dist > b.dist; });
  if (all_worst_s2m.size() > 10) all_worst_s2m.resize(10);

  cert.ref_deflection = glob_ref_defl;
  cert.cad_to_mesh_sampled_max = glob_s2m_sampled_max;
  cert.cad_to_mesh_max = glob_s2m_sampled_max + glob_ref_defl;
  cert.cad_to_mesh_p99 = glob_s2m_p99;
  cert.cad_ref_samples_checked = glob_s2m_dists.size();
  cert.cad_exceeding_tol = size_t(glob_s_exceed);
  cert.expected_cad_faces = size_t(glob_expected_faces);
  cert.covered_cad_faces = size_t(glob_covered_faces);
  cert.occt_exceptions = size_t(glob_occt_exc);
  cert.depth_exhausted_cells = size_t(glob_depth_exh);
  cert.unproven_cad_cells = size_t(glob_unproven_s);
  cert.worst_s2m = std::move(all_worst_s2m);
  cert.bidirectional_max = std::max(cert.mesh_to_cad_max, cert.cad_to_mesh_max);
  cert.initial_open_mesh = cert.unproven_mesh_triangles;
  cert.initial_open_cad = cert.unproven_cad_cells;
  cert.initial_depth_exhausted = cert.depth_exhausted_cells;
#if defined(__SIZEOF_INT128__) && !defined(__FAST_MATH__)
  // All ranks have the same wall. Build just one pair of trees after the collective sample checks.
  if (!cert.mesh_exceeding_tol && !cert.cad_exceeding_tol && !cert.occt_exceptions && !cert.failed_projections &&
      cert.covered_cad_faces == cert.expected_cad_faces && cert.expected_cad_faces &&
      (cert.unproven_mesh_triangles || cert.unproven_cad_cells || cert.depth_exhausted_cells)) {
    uint64_t tiles = 0;
    if (mpi_rank == 0) {
      try {
        tiles = coverage::Prove(impl_->faces, selected, mesh_tris, tri_tolerances, global_tol, face_tolerances);
      } catch (const coverage::Incomplete&) {
        // The entire wall has to be proved. No partial result is exported.
      } catch (const Standard_Failure&) {
        tiles = 0;
      } catch (const std::exception&) {
        tiles = 0;
      }
    }
#ifdef HAVE_MPI
    if (mpi_size > 1) MPI_Bcast(&tiles, 1, MPI_UINT64_T, 0, comm);
#endif
    if (tiles) {
      cert.continuous_tiles = size_t(tiles);
      cert.unproven_mesh_triangles = cert.unproven_cad_cells = cert.depth_exhausted_cells = 0;
    }
  }
#endif
  if (cert.mesh_exceeding_tol > 0 || cert.cad_exceeding_tol > 0) {
    cert.verdict = CADHausdorffCertificate::Verdict::Violated;
  } else if (cert.occt_exceptions > 0 || cert.failed_projections > 0 ||
             cert.unproven_mesh_triangles > 0 || cert.unproven_cad_cells > 0 ||
             cert.covered_cad_faces < cert.expected_cad_faces || cert.depth_exhausted_cells > 0) {
    cert.verdict = CADHausdorffCertificate::Verdict::Incomplete;
  } else {
    cert.verdict = CADHausdorffCertificate::Verdict::Passed;
  }
  cert.within_tolerance = (cert.verdict == CADHausdorffCertificate::Verdict::Passed);
  return cert;
}

std::shared_ptr<const PlanarReference> AttachCADToExistingReference(
    std::shared_ptr<const PlanarReference> reference, const std::vector<Facet>& facets,
    const std::set<int>& planar_markers, const std::string& cad_file, const std::string& cad_unit,
    const std::set<int>& excluded_markers) {
  if (!reference || !reference->Parameters()) return reference;
  if (reference->Parameters()->CADAttachment() && reference->Parameters()->CADAttachment()->model) return reference;
  const auto cad = CADModel3D::Load(cad_file, cad_unit);
  auto attachment = std::make_shared<CADReferenceAttachment>();
  attachment->model = cad;
  attachment->planar_markers = planar_markers;
  attachment->excluded_markers = excluded_markers;
  // Reattachment must also work on one caller outside a worker collective.
  CADPromotionStats stats;
  AssociateReference(*reference, facets, *attachment, stats, 0, 1);
  // Only mapped facets belong in the restart table. Promotion also needs the negative placeholders.
  auto& mapped = attachment->facet_to_cad_face;
  for (auto it = mapped.begin(); it != mapped.end();) {
    if (it->second < 0) it = mapped.erase(it);
    else ++it;
  }
  for (const auto& row : reference->Parameters()->Records())
    attachment->IndexVertex(row.first, row.second.point.binding);
  auto updated = reference->Parameters()->WithCADAttachment(std::move(attachment));
  return reference->WithParameterState(std::move(updated));
}

#endif  // HAVE_OCCT

}  // namespace SU2NativeCAD
