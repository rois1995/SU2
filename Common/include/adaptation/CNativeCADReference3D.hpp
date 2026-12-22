/*!
 * \file CNativeCADReference3D.hpp
 * \brief OpenCASCADE (OCCT) CAD reference geometry backend for native 3D adaptation.
 * \details Loads STEP/IGES/BREP models directly inside SU2_CFD (when built with -Denable-occt=true),
 *          provides exact NURBS surface/curve projection and analytical principal curvatures, and
 *          promotes a faceted mesh reference into a watertight CAD-fitted curved MappedFacetReference.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#pragma once

#include "CNativeBoundary3D.hpp"
#include "CNativeAffineReference.hpp"
#include <cstddef>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace SU2NativeCAD {

using SU2Native3D::Facet;
using SU2Native3D::Id;
using SU2Native3D::PlanarReference;
using SU2Native3D::Point;

/*! True when SU2 was compiled with OpenCASCADE (-Denable-occt=true / HAVE_OCCT). */
bool Available();

struct CADProjection {
  Point point{};
  Point normal{};
  Point d1{}, d2{};
  double k1 = 0.0, k2 = 0.0;
  double distance = 0.0;
  int face_id = -1;
  bool valid = false;
  bool has_curvature = false;
};

struct CADPromotionStats {
  size_t cad_faces = 0;
  size_t cad_edges = 0;
  size_t facets_matched = 0;
  size_t facets_curved = 0;
  size_t facets_flat_fallback = 0;
  size_t edges_on_cad_curve = 0;
  double max_vertex_dist = 0.0;
  double max_patch_error = 0.0;
  std::string resolved_unit;
};

/*!
 * \brief Immutable OpenCASCADE B-Rep CAD model wrapper (PIMPL; no OCCT headers leak into SU2 headers).
 */
class CADModel3D {
 public:
  ~CADModel3D();
  static std::shared_ptr<const CADModel3D> Load(const std::string& filename, const std::string& unit = "AUTO");

  size_t NumFaces() const;
  size_t NumEdges() const;
  const std::string& ResolvedUnit() const;
  double Diagonal() const;

  /*! Exact closest point on a CAD face (optional hint_face and preferred outward normal for thin-wall disambiguation). */
  CADProjection ProjectToFace(Point query, int hint_face = -1, const Point* ref_normal = nullptr,
                              double max_dist = 1e30) const;

  /*! Project query directly onto a specific CAD face index in [0, NumFaces()). */
  CADProjection ProjectOnSpecificFace(Point query, int face_id, bool with_curvature = false,
                                      bool need_normal = true) const;

  /*! Closest point on any CAD B-Rep edge within max_dist; returns edge index or -1. */
  int ProjectToAnyEdge(Point query, double max_dist, Point& projected, double& dist) const;

  /*! Project query onto a specific CAD B-Rep edge index in [0, NumEdges()). */
  bool ProjectOnSpecificEdge(Point query, int edge_id, Point& projected, double& dist) const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  explicit CADModel3D(std::unique_ptr<Impl> impl);
};

/*!
 * \brief Promote a plain faceted PlanarReference using an exact STEP/IGES/BREP CAD model.
 * \details Planar markers (e.g., symmetry planes) keep exact affine planes with straight cubic controls.
 *          All curved/CAD facets are associated to their exact TopoDS_Face / TopoDS_Edge, fitted with
 *          watertight 10-point CAD-interpolating CubicNets (verified by PositiveCubicJacobian), and
 *          wrapped into a standard v7 MappedFacetReference compatible with Mode S, BL, TOL1, and MPI.
 */
std::shared_ptr<const PlanarReference> PromoteCADReference(
    std::shared_ptr<const PlanarReference> reference, const std::vector<Facet>& facets,
    const std::set<int>& planar_markers, const std::string& cad_file, const std::string& cad_unit,
    double relative_error, double& declared_error, CADPromotionStats& stats,
    size_t ceiling = SIZE_MAX, const std::set<int>& excluded_markers = {});

}  // namespace SU2NativeCAD
