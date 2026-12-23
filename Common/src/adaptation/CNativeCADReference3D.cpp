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
#include <cstdlib>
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
#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepLProp_SLProps.hxx>
#include <BRepTools.hxx>
#include <BRepTopAdaptor_FClass2d.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <GeomAPI_ProjectPointOnCurve.hxx>
#include <Geom_Curve.hxx>
#include <Geom_Surface.hxx>
#include <IFSelect_ReturnStatus.hxx>
#include <IGESControl_Reader.hxx>
#include <Interface_Static.hxx>
#include <STEPControl_Reader.hxx>
#include <ShapeAnalysis_Surface.hxx>
#include <Standard_Failure.hxx>
#include <TopAbs_Orientation.hxx>
#include <TopAbs_State.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopTools_ListIteratorOfListOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Trsf.hxx>
#endif

namespace SU2NativeCAD {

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
size_t CADModel3D::NumFaces() const { return 0; }
size_t CADModel3D::NumEdges() const { return 0; }
size_t CADModel3D::NumSmoothSeams() const { return 0; }
size_t CADModel3D::NumPhysicalEdges() const { return 0; }
const std::string& CADModel3D::ResolvedUnit() const { return impl_->unit; }
double CADModel3D::Diagonal() const { return 0.0; }
bool CADModel3D::FacesAdjacent(int f0, int f1) const { return f0 >= 0 && f0 == f1; }
bool CADModel3D::FacesSmoothAdjacent(int f0, int f1) const { return f0 >= 0 && f0 == f1; }
std::vector<int> CADModel3D::AdjacentFaces(int) const { return {}; }
CADProjection CADModel3D::ProjectToFace(Point, int, const Point*, double, bool) const { return {}; }
CADProjection CADModel3D::ProjectOnSpecificFace(Point, int, bool, bool) const { return {}; }
CADProjection CADModel3D::ProjectOnFaceWithGuess(Point, int, double, double, bool) const { return {}; }
int CADModel3D::ProjectToAnyEdge(Point, double, Point&, double&) const { return -1; }
bool CADModel3D::ProjectOnSpecificEdge(Point, int, Point&, double&) const { return false; }

std::shared_ptr<const PlanarReference> PromoteCADReference(
    std::shared_ptr<const PlanarReference>, const std::vector<Facet>&, const std::set<int>&,
    const std::string&, const std::string&, double, double&, CADPromotionStats&, size_t, const std::set<int>&) {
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

struct FaceRecord {
  TopoDS_Face face;
  Handle(Geom_Surface) surface;
  Handle(ShapeAnalysis_Surface) analyzer;
  std::unique_ptr<BRepTopAdaptor_FClass2d> fclass;
  AABB box;
  double umin = 0, umax = 0, vmin = 0, vmax = 0;
  bool reversed = false;
};

struct EdgeRecord {
  TopoDS_Edge edge;
  Handle(Geom_Curve) curve;
  AABB box;
  double first = 0, last = 0;
  Point p_first{}, p_last{};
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
  TopoDS_Shape shape;
  std::string resolved_unit;
  std::vector<FaceRecord> faces;
  std::vector<EdgeRecord> edges;
  std::vector<std::vector<std::pair<int, bool>>> face_adj;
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
    BRepTools::UVBounds(face, rec.umin, rec.umax, rec.vmin, rec.vmax);
    Bnd_Box b;
    BRepBndLib::AddOptimal(face, b, Standard_False, Standard_False);
    rec.box = FromBndBox(b);
    rec.reversed = (face.Orientation() == TopAbs_REVERSED);
    if (rec.box.valid) {
      occt_face_to_rec[size_t(i)] = int(impl->faces.size());
      impl->faces.push_back(std::move(rec));
    }
  }

  TopTools_IndexedDataMapOfShapeListOfShape edge_to_faces;
  TopExp::MapShapesAndAncestors(impl->shape, TopAbs_EDGE, TopAbs_FACE, edge_to_faces);
  impl->face_adj.resize(impl->faces.size());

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
          bool all_smooth = true;
          int valid_samples = 0;
          constexpr double kCos15Deg = 0.9659258262890683;
          for (double frac : {0.25, 0.5, 0.75}) {
            const gp_Pnt qp = curve->Value(first + frac * (last - first));
            Point n0{}, n1{};
            if (eval_face_normal(rec.face0, {qp.X(), qp.Y(), qp.Z()}, n0) &&
                eval_face_normal(rec.face1, {qp.X(), qp.Y(), qp.Z()}, n1)) {
              ++valid_samples;
              if (std::abs(Dot(n0, n1)) < kCos15Deg) all_smooth = false;
            }
          }
          rec.smooth_seam = (valid_samples > 0 && all_smooth);
          auto add_adj = [&](int a, int b, bool smooth) {
            for (auto& kv : impl->face_adj[size_t(a)]) {
              if (kv.first == b) {
                kv.second = kv.second || smooth;
                return;
              }
            }
            impl->face_adj[size_t(a)].emplace_back(b, smooth);
          };
          add_adj(rec.face0, rec.face1, rec.smooth_seam);
          add_adj(rec.face1, rec.face0, rec.smooth_seam);
        }
      }
      if (rec.smooth_seam) ++impl->smooth_seams;
      else ++impl->physical_edges;
      impl->edges.push_back(std::move(rec));
    }
  }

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
    if (kv.first == f1) return true;
  return false;
}

bool CADModel3D::FacesSmoothAdjacent(int f0, int f1) const {
  if (f0 < 0 || f1 < 0 || size_t(f0) >= impl_->face_adj.size() || size_t(f1) >= impl_->face_adj.size()) return false;
  if (f0 == f1) return true;
  for (const auto& kv : impl_->face_adj[size_t(f0)])
    if (kv.first == f1) return kv.second;
  return false;
}

std::vector<int> CADModel3D::AdjacentFaces(int face_id) const {
  std::vector<int> out;
  if (face_id < 0 || size_t(face_id) >= impl_->face_adj.size()) return out;
  out.reserve(impl_->face_adj[size_t(face_id)].size());
  for (const auto& kv : impl_->face_adj[size_t(face_id)]) out.push_back(kv.first);
  std::sort(out.begin(), out.end());
  return out;
}

CADProjection CADModel3D::ProjectOnSpecificFace(Point query, int face_id, bool with_curvature,
                                                bool need_normal) const {
  CADProjection out;
  if (face_id < 0 || size_t(face_id) >= impl_->faces.size()) return out;
  const auto& rec = impl_->faces[size_t(face_id)];
  try {
    const gp_Pnt qp(query.x, query.y, query.z);
    gp_Pnt2d uv = rec.analyzer->ValueOfUV(qp, 1e-6);
    const double u = std::clamp(uv.X(), rec.umin, rec.umax);
    const double v = std::clamp(uv.Y(), rec.vmin, rec.vmax);
    const gp_Pnt sp = rec.surface->Value(u, v);
    out.point = {sp.X(), sp.Y(), sp.Z()};
    out.u = u;
    out.v = v;
    out.distance = Norm(Sub(query, out.point));
    out.face_id = face_id;
    out.in_trim = (rec.fclass->Perform(gp_Pnt2d(u, v)) != TopAbs_OUT);
    out.valid = std::isfinite(out.distance);

    if (need_normal || with_curvature) {
      BRepAdaptor_Surface adaptor(rec.face, Standard_False);
      BRepLProp_SLProps props(adaptor, u, v, with_curvature ? 2 : 1, 1e-7);
      if (props.IsNormalDefined()) {
        gp_Dir n = props.Normal();
        if (rec.reversed) n.Reverse();
        out.normal = {n.X(), n.Y(), n.Z()};
      }
      if (with_curvature && props.IsCurvatureDefined()) {
        out.k1 = props.MaxCurvature();
        out.k2 = props.MinCurvature();
        gp_Dir d1, d2;
        props.CurvatureDirections(d1, d2);
        out.d1 = {d1.X(), d1.Y(), d1.Z()};
        out.d2 = {d2.X(), d2.Y(), d2.Z()};
        out.has_curvature = std::isfinite(out.k1) && std::isfinite(out.k2);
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
    const gp_Pnt qp(query.x, query.y, query.z);
    gp_Pnt2d uv = rec.analyzer->NextValueOfUV(gp_Pnt2d(u_guess, v_guess), qp, 1e-6);
    const double u = std::clamp(uv.X(), rec.umin, rec.umax);
    const double v = std::clamp(uv.Y(), rec.vmin, rec.vmax);
    const gp_Pnt sp = rec.surface->Value(u, v);
    out.point = {sp.X(), sp.Y(), sp.Z()};
    out.u = u;
    out.v = v;
    out.distance = Norm(Sub(query, out.point));
    out.face_id = face_id;
    out.in_trim = (rec.fclass->Perform(gp_Pnt2d(u, v)) != TopAbs_OUT);
    out.valid = std::isfinite(out.distance);
    if (need_normal) {
      BRepAdaptor_Surface adaptor(rec.face, Standard_False);
      BRepLProp_SLProps props(adaptor, u, v, 1, 1e-7);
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

  if (hint_face >= 0 && size_t(hint_face) < impl_->faces.size()) {
    const auto cand = ProjectOnSpecificFace(query, hint_face, false, need_n);
    if (accept_better(cand)) {
      best = cand;
      const bool aligned = !ref_normal || (NormSq(cand.normal) > 0.25 && std::abs(Dot(cand.normal, *ref_normal)) >= 0.5);
      if (aligned && best.distance <= 1e-3 * max_dist) return best;
    }
  }

  // Sort candidate faces by (AABB lower-bound distance, face_id) for deterministic branch-and-bound pruning.
  std::vector<std::pair<double, int>> order;
  order.reserve(impl_->faces.size());
  const double max_d2 = best.valid ? (best.distance * best.distance * 1.0001 + 1e-18)
                                   : (max_dist < 1e15 ? max_dist * max_dist : std::numeric_limits<double>::infinity());
  for (size_t i = 0; i < impl_->faces.size(); ++i) {
    if (int(i) == hint_face) continue;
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

bool CADModel3D::ProjectOnSpecificEdge(Point query, int edge_id, Point& projected, double& dist) const {
  if (edge_id < 0 || size_t(edge_id) >= impl_->edges.size()) return false;
  const auto& rec = impl_->edges[size_t(edge_id)];
  Point best_p = rec.p_first;
  double best_d = Norm(Sub(query, rec.p_first));
  const double d_last = Norm(Sub(query, rec.p_last));
  if (d_last < best_d) {
    best_d = d_last;
    best_p = rec.p_last;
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
      }
    }
  } catch (const Standard_Failure&) {
    // Endpoint fallback already populated.
  }
  projected = best_p;
  dist = best_d;
  return std::isfinite(dist);
}

int CADModel3D::ProjectToAnyEdge(Point query, double max_dist, Point& projected, double& dist) const {
  int best_id = -1;
  double best_d = max_dist;
  Point best_p{};

  std::vector<std::pair<double, int>> order;
  const double max_d2 = max_dist * max_dist;
  for (size_t i = 0; i < impl_->edges.size(); ++i) {
    const double d2 = impl_->edges[i].box.MinDistSq(query);
    if (d2 <= max_d2) order.emplace_back(d2, int(i));
  }
  std::sort(order.begin(), order.end());

  for (const auto& [d2, eid] : order) {
    if (best_id >= 0 && d2 > best_d * best_d * 1.0001 + 1e-18) break;
    Point cand_p{};
    double cand_d = 0.0;
    if (ProjectOnSpecificEdge(query, eid, cand_p, cand_d) && cand_d < best_d) {
      best_d = cand_d;
      best_p = cand_p;
      best_id = eid;
    }
  }
  if (best_id >= 0) {
    projected = best_p;
    dist = best_d;
  }
  return best_id;
}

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

  // 2. Associate each non-affine, non-excluded wall facet deterministically to its closest trimmed-IN CAD TopoDS_Face.
  const size_t nf = facets.size();
  const double cad_diag = cad->Diagonal();
  const double max_cad_search = (cad_diag > 0.0) ? (0.05 * cad_diag) : 1e30;
  std::vector<int> loc_cad_face(nf, -1);
  double loc_max_dist = 0.0;
  uint64_t loc_trim_reassigned = 0, loc_trim_out_accepted = 0;
  for (size_t i = size_t(mpi_rank); i < nf; i += size_t(mpi_size)) {
    const auto& f = facets[i];
    if (fitted_ref->Affine().count(f.id) || excluded_markers.count(f.marker)) continue;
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
      else ++stats.adj_incompatible;
    }
  }

  std::map<Id, int> facet_cad_face;
  for (size_t i = 0; i < nf; ++i) {
    facet_cad_face[facets[i].id] = glob_cad_face[i];
    if (glob_cad_face[i] >= 0) ++stats.facets_matched;
  }
  uint64_t digest = 14695981039346656037ULL;
  for (const auto& [fid, cf] : facet_cad_face) {
    digest ^= uint64_t(fid);
    digest *= 1099511628211ULL;
    digest ^= uint64_t(uint32_t(cf));
    digest *= 1099511628211ULL;
  }
  stats.association_digest = digest;

  // 2b. Evaluate exact OCCT unit surface normals per (vertex_id, cad_face) pair (MPI-sharded).
  //     Used for G1-smooth Curved PN-triangle cubic Bezier patches: every vertex retains its exact CAD tangent
  //     plane per CAD face, preserving sharp creases (TE, junctions) while eliminating C0-only slope kinks
  //     across coarse mesh edges.
  using VtxFaceKey = std::pair<Id, int>;
  struct VtxFaceRec {
    Point p{};
    Point n{};
    bool valid = false;
  };
  std::map<VtxFaceKey, VtxFaceRec> vtx_face_map;
  for (size_t i = 0; i < nf; ++i) {
    const auto& f = facets[i];
    const int cf = glob_cad_face[i];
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
    const int cf = vf_list[i].first.second;
    const auto pr = cad->ProjectOnSpecificFace(vf_list[i].second->p, cf, false, /*need_normal=*/true);
    const double nl = Norm(pr.normal);
    if (pr.valid) loc_vf_d[i] = pr.distance;
    if (pr.valid && nl > 0.5) {
      loc_vf_n[3 * i + 0] = pr.normal.x / nl;
      loc_vf_n[3 * i + 1] = pr.normal.y / nl;
      loc_vf_n[3 * i + 2] = pr.normal.z / nl;
      loc_vf_ok[i] = 1;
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
  return PlanarReference::WithParameters(
      fitted_ref, std::make_shared<SU2Native3D::BoundaryParameterState>(authority, points, skin, 1, ceiling));
}

#endif  // HAVE_OCCT

}  // namespace SU2NativeCAD
