/*!
 * \file CNativeLocalBL3D.hpp
 * \brief BL-1 wall-layer target (H0, H1b geometric frame, H1 tangent surface target, joint complexity budget).
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#pragma once

#include "CNativeBoundary3D.hpp"
#include "CNativeDistributed3D.hpp"
#include "CNativeMetric3D.hpp"
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace SU2NativeLocal3D {

using SU2Native3D::Id;
using SU2Native3D::Owned;
using SU2Native3D::Point;
using SU2Native3D::Tensor;
using SU2Native3D::World;

/*! H0: Per-marker boundary-layer specification (identical on all ranks). Empty list = Euler default. */
struct BLWallSpec {
  std::string marker;
  double h0 = 0.0;                 ///< Requested first-layer normal height (> 0).
  double growth = 1.2;             ///< Normal geometric growth ratio (> 1).
  double thickness = 0.0;          ///< Maximum requested BL thickness T (> 0).
  double hgrad = 1.6;              ///< Tangential surface metric gradation ratio (> 1).
  double crease_angle_deg = 60.0;  ///< Dihedral turn threshold for sharp creases (degrees).
  double hmin = 1e-6;              ///< Global minimum metric size floor.
  double hmax = 100.0;             ///< Global maximum metric size ceiling.
};

/*! Replicated wall surface mesh (vertices + triangles oriented with outward normal pointing into the fluid). */
struct WallSurfaceMesh {
  std::vector<Id> vertex_ids;
  std::vector<Point> coords;
  std::vector<std::array<uint32_t, 3>> triangles;  ///< Indices into coords/vertex_ids; CCW viewed from fluid.
  std::vector<uint32_t> tri_spec;                  ///< Index into wall_specs for each triangle.
  std::unordered_map<Id, uint32_t> id_to_index;

  void BuildIndex();
  bool Empty() const { return triangles.empty(); }
};

/*! One rank-local volume sensor sample (for Decision 6 column projection onto H1). */
struct VolumeSensorSample {
  Point p{};
  Tensor sensor{};  ///< 3x3 symmetric positive-definite sensor metric at p.
};

/*! 2x2 symmetric positive-definite metric in a vertex tangent basis (e1, e2): [m00, m01, m11]. */
struct TangentMetric2D {
  double m00 = 0.0, m01 = 0.0, m11 = 0.0;

  double Density() const;                   ///< sqrt(det(M))
  std::array<double, 2> Sizes() const;      ///< (h_small, h_large) = 1/sqrt(lambda_max), 1/sqrt(lambda_min)
  Tensor Lift3D(const std::array<double, 3>& e1, const std::array<double, 3>& e2,
                const std::array<double, 3>& n, double h_normal) const;
};

/*! H1b: Geometric-only wall frame and local thickness limit T_loc <= T (Decision 5). */
struct BLWallFrame {
  std::vector<std::array<double, 3>> normal;      ///< Smooth unit outward normal into fluid.
  std::vector<std::array<double, 3>> growth_dir;  ///< Unit growth direction (bisector at concave creases).
  std::vector<std::array<double, 3>> tangent1;    ///< First unit tangent basis vector e1.
  std::vector<std::array<double, 3>> tangent2;    ///< Second unit tangent basis vector e2.
  std::vector<double> k1, k2;                     ///< Signed principal curvatures (+ convex, - concave).
  std::vector<double> t_raw;                      ///< Unsmoothed local thickness limit <= T.
  std::vector<double> t_loc;                      ///< Slope-smoothed local thickness limit <= t_raw <= T.
  std::vector<double> rows;                       ///< Analytic normal row count to t_loc.
  std::vector<uint8_t> crease_kind;               ///< 0 = smooth, 1 = convex crease, 2 = concave crease.
  std::vector<std::array<double, 3>> crease_dir;  ///< Unit direction along crease (zero if smooth).
  std::vector<uint32_t> vertex_spec;              ///< Primary BLWallSpec index per wall vertex.

  // Diagnostic counters (report only).
  size_t convex_crease_vertices = 0;
  size_t concave_crease_vertices = 0;
  size_t curvature_limited_vertices = 0;
  size_t corner_limited_vertices = 0;
  size_t gap_limited_vertices = 0;
};

/*! H1: Tangent-plane wall surface target (no h0/sin leak; Decision 1, 4, 6). */
struct BLSurfaceTarget {
  std::vector<TangentMetric2D> sensor_metric;  ///< Pure sensor + column-projected 2D tangent metric (scalable by alpha).
  std::vector<TangentMetric2D> floor_metric;   ///< Mandatory geometry/curvature/crease floor (never coarsened by alpha).
  std::vector<TangentMetric2D> metric;         ///< Effective 2D tangent metric = Intersect(alpha*sensor, floor), graded.
  double surface_complexity = 0.0;             ///< Sum_f area * mean(sqrt(det(M))).
  double expected_triangles = 0.0;             ///< (4 / sqrt(3)) * surface_complexity.
  double expected_bl_points = 0.0;             ///< Analytic structured BL points up to T_loc.
  double expected_bl_tets = 0.0;               ///< Analytic structured BL tets (3 * tri * rows).
  double max_edge_gradation_ratio = 1.0;       ///< Post-gradation audit across wall edges.
  size_t column_hits_global = 0;               ///< Number of volume samples projected onto the wall (Decision 6).

  bool Empty() const { return metric.empty(); }
};

/*! Joint complexity budget result (Decision 1: scale H1 and H2 together before H4). */
struct BLComplexityBudget {
  double target_complexity = 0.0;
  double sensor_scale_alpha = 1.0;  ///< Global scalar multiplying sensor metric (in both H1 and outer volume).
  double bl_complexity = 0.0;
  double outer_complexity = 0.0;
  double total_complexity = 0.0;
  double bl_min_complexity = 0.0;   ///< Mandatory floor complexity (geometry + curvature + crease + h0/g/T_loc).
  bool overshoot = false;           ///< True when bl_min_complexity > target_complexity (h0/g kept intact).
};

/*! Extract a WallSurfaceMesh from a replicated PlanarReference for markers present in marker_to_spec.
 *  When inward_normals is true (default for SU2 outward-oriented physical facets), triangle winding is reversed so
 *  Cross(v1-v0, v2-v0) points into the fluid. */
WallSurfaceMesh ExtractWallSurface(const SU2Native3D::PlanarReference& reference,
                                   const std::map<int, uint32_t>& marker_to_spec, bool inward_normals = true);

/*! Closed-form analytic normal row count from 0 to thickness for (h0, g). */
double AnalyticBLRows(double h0, double growth, double thickness);

/*! Validate H0 specs locally (strict positivity and finite bounds). */
bool ValidateBLWallSpecs(const std::vector<BLWallSpec>& specs, std::string& reason);

/*! H1b: Build geometric wall frame, curvatures, creases, and T_loc <= T (deterministic, geometry-only). */
BLWallFrame BuildBLWallFrame(const WallSurfaceMesh& wall, const std::vector<BLWallSpec>& specs);

/*! H1: Build tangent-plane wall surface target with Decision 6 column projection, curvature & crease floors,
 *  and 2D surface metric gradation. Collective on world (one Allreduce(MAX) over fixed tangent directions). */
BLSurfaceTarget BuildBLSurfaceTarget(World& world, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                     const std::vector<BLWallSpec>& specs,
                                     const std::vector<VolumeSensorSample>& local_samples,
                                     double surface_tolerance);

/*! Decision 1: Joint 1D bisection on sensor_scale_alpha so C_BL(alpha) + C_outer(alpha) = target_complexity,
 *  then recompute graded H1 effective metrics at the chosen alpha. */
BLComplexityBudget SolveBLComplexityBudget(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                           const std::vector<BLWallSpec>& specs, BLSurfaceTarget& h1,
                                           double outer_sensor_complexity, double target_complexity);

/*! Apply the H1 tangent-plane target to wall vertices in working Owned cells (preserving interior vertices).
 *  No-op if h1.Empty() (Euler path untouched). */
size_t ApplySurfaceTargetH1(Owned& working, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                            const BLSurfaceTarget& h1, const std::vector<BLWallSpec>& specs);

}  // namespace SU2NativeLocal3D
