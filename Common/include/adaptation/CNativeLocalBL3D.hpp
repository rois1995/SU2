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
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace SU2NativeLocal3D {

using SU2Native3D::Id;
using SU2Native3D::Owned;
using SU2Native3D::Point;
using SU2Native3D::Tensor;
using SU2Native3D::World;

//! Use the same coordinates as the ASCII mesh writer before validating the boundary and transferring the solution.
inline Point CanonicalBLPoint(Point p) {
  const auto coordinate = [](double x) { return std::abs(x) < 1e-300 ? 0.0 : x; };
  return {coordinate(p.x), coordinate(p.y), coordinate(p.z)};
}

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
  double hausd = 0.0;              ///< Optional per-marker Hausdorff tolerance (> 0 overrides scalar surface_tolerance).
  double h0_max = 0.0;             ///< Upper bound on variable first height (> 0; 0 = auto 0.05*thickness).
};

/*! One wall-vertex target first-height sample computed from local y+ / Spalding law. */
struct WallH0Sample {
  Point p{};
  double h0 = 0.0;
};

/*! Replicated wall surface mesh (vertices + triangles oriented with outward normal pointing into the fluid). */
struct WallSurfaceMesh {
  std::vector<Id> vertex_ids;
  std::vector<Point> coords;
  std::vector<std::array<uint32_t, 3>> triangles;  ///< Indices into coords/vertex_ids; CCW viewed from fluid.
  std::vector<uint32_t> tri_spec;                  ///< Index into wall_specs for each triangle.
  std::vector<std::array<double, 3>> plane_normal; ///< Optional per-vertex symmetry/plane constraint normal (zero = free).
  // CAD-3D: optional exact OCCT surface normals & signed principal curvatures (empty for non-CAD NativeMapped runs).
  std::vector<std::array<double, 3>> cad_normal;
  std::vector<double> cad_k1, cad_k2;
  std::vector<uint8_t> cad_has_diff;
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
  std::vector<std::array<uint32_t, 4>> ridges;  ///< Directed convex edges with their left and right panels.
  std::vector<uint32_t> rim;                   ///< Sites on the open boundary of the wall mesh.
  std::vector<std::array<double, 3>> normal;      ///< Smooth unit outward normal into fluid.
  std::vector<std::array<double, 3>> growth_dir;  ///< Unit growth direction (bisector at concave creases).
  std::vector<std::array<double, 3>> tangent1;    ///< First unit tangent basis vector e1.
  std::vector<std::array<double, 3>> tangent2;    ///< Second unit tangent basis vector e2.
  std::vector<double> k1, k2;                     ///< Signed principal curvatures (+ convex, - concave).
  std::vector<double> t_raw;                      ///< Unsmoothed local thickness limit <= T.
  std::vector<double> t_loc;                      ///< Slope-smoothed local thickness limit <= t_raw <= T.
  std::vector<double> h0_loc;                     ///< Per-vertex first-layer normal height (constant sp.h0 or y+-adapted).
  std::vector<double> rows;                       ///< Analytic normal row count to t_loc.
  std::vector<double> miter_scale;                ///< Exact secant miter factor 1/cos(theta) >= 1 for crease vertices.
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

/*! Minimum altitude to an opposite face over every incident cell, in replicated wall order. */
std::vector<double> WallVertexAltitudes(World& world, const Owned& working, const WallSurfaceMesh& wall);

/*! H1b: Build geometric wall frame, curvatures, creases, h0_loc, and T_loc <= T (deterministic). */
BLWallFrame BuildBLWallFrame(const WallSurfaceMesh& wall, const std::vector<BLWallSpec>& specs,
                             const std::vector<WallH0Sample>* h0_samples = nullptr,
                             const std::vector<double>* vol_alt_cap = nullptr);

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

/* --- BL-2: H5 first structured row, volume stitching, H7 protection marks, H9 mesh-face height gate --- */

/*! One extruded tetrahedron inside the structured BL stack. */
struct BLExtrudedTet {
  SU2Native3D::Cell cell{};
  uint8_t layer_id = 1;       ///< 1 = first row (H5), 2..N = growth layers (H6).
  uint32_t wall_tri = 0;      ///< Source triangle index in WallSurfaceMesh.
  uint32_t spec_index = 0;    ///< Index into BLWallSpec.
  bool on_wall = false;       ///< True if face (v[0], v[1], v[2]) lies directly on the wall mesh.
  bool on_outer_skin = false; ///< True if one face lies directly on the outer skin.
};

/*! Local provenance until the quality pass. Each two-bit slot identifies a wall corner, or 3 for a cap. */
struct BLRowCell {
  Id id;
  uint32_t panel;
  uint8_t level, corners;
};

/*! Output of H5 (first row) or H6 (multi-layer) structured extrusion. */
struct BLExtrusionResult {
  std::vector<uint32_t> primary;  ///< Skin site reached by each parent after contractions.
  uint32_t Primary(uint32_t column) const { return primary.empty() ? column : primary.at(column); }
  bool valid = false;
  std::string reason;
  struct Strip {
    BLRowCell cell;
    std::array<double, 3> normal;
  };
  std::vector<Strip> strips;
  std::unordered_map<uint64_t, std::array<double, 3>> panel_normal;
  std::vector<uint32_t> source;                 ///< Parent column of each site on a changed skin.
  std::vector<std::array<double, 3>> skin_normal;
  std::vector<uint8_t> released;                ///< First split station, zero for conventional columns.
  // Temporary directions for tangential motion. A zero direction pins a fan origin.
  std::unordered_map<Id, std::array<double, 3>> fan_axis;
  std::unordered_map<Id, std::vector<uint32_t>> caps;  ///< Unadvanced wall faces protected by each first-row cell.
  size_t stellar_points = 0;
  size_t extra_sites = 0;
  std::vector<BLRowCell> local_rows;
  std::vector<Tensor> wall_sensors;
  std::vector<BLExtrudedTet> tets;
  WallSurfaceMesh outer_skin;          ///< Top closed triangular surface (CCW viewed from fluid).
  std::vector<uint8_t> vertex_stopped; ///< 1 if vertex stopped advancing (used by BL-3 pinch-out).
  std::vector<uint8_t> vertex_layers;  ///< Number of layers actually built at each wall vertex.
  unsigned layers_built = 0;
  size_t prisms_built = 0;
  size_t pyramids_built = 0;
  size_t single_tets_built = 0;
  size_t stopped_by_thickness = 0;
  size_t stopped_by_collision = 0;
  size_t stopped_by_validity = 0;
};

/*! H7: Layer protection marks and frozen outer-skin boundary for H8 (outer volume pass). */
struct BLProtectionState {
  std::unordered_map<Id, uint8_t> cell_layer;  ///< Cell ID -> layer_id (1..N); absent or 0 = free outer volume.
  std::unordered_set<Id> wall_vertices;        ///< Original wall vertex IDs (frozen).
  std::unordered_set<Id> outer_skin_vertices;  ///< Outer-skin vertex IDs (frozen during H8).
  std::unordered_set<Id> outer_skin_tets;      ///< Outer-volume cells touching outer_skin (diagnostic).

  bool IsProtectedCell(Id cell_id) const {
    const auto it = cell_layer.find(cell_id);
    return it != cell_layer.end() && it->second > 0;
  }
  bool IsFrozenVertex(Id vid) const {
    return wall_vertices.count(vid) != 0 || outer_skin_vertices.count(vid) != 0;
  }
};

/*! Result of stitching extruded BL cells into a pre-existing volume mesh. */
struct BLStitchResult {
  bool valid = false;
  std::string reason;
  size_t displaced_volume_vertices = 0;
  size_t inserted_bl_tets = 0;
  size_t untangle_passes = 0;
  size_t non_positive_volume_cells = 0;
  BLProtectionState protection;
};

/*! H9: Mesh-face first-row height audit (Decision 8: measured from adapted wall mesh face, 10% tolerance). */
struct BLHeightAudit {
  bool passed = false;
  size_t total_wall_faces = 0;
  size_t passed_faces = 0;
  size_t failed_faces = 0;
  double min_ratio = 0.0;  ///< min(h_actual / h0)
  double max_ratio = 0.0;  ///< max(h_actual / h0)
};

/*! H5: Extrude one structured first row of height h0 along frame.growth_dir, splitting each prism into 3
 *  globally conforming tetrahedra using the canonical min-global-ID diagonal rule.
 *  top_point_id_base and cell_id_base must exceed all existing point/cell IDs in the mesh. */
BLExtrusionResult ExtrudeBLFirstRow(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                    const std::vector<BLWallSpec>& specs, Id top_point_id_base, Id cell_id_base);

/*! H6: Extrude multiple structured BL layers with geometric progression g up to local thickness T_loc(v),
 *  performing reactive layer-by-layer front-collision and positivity checks with 100%-conforming pinch-out
 *  (prism -> 3 tets, pyramid -> 2 tets, single tet -> 1 tet). */
BLExtrusionResult ExtrudeBLMultiLayer(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                      const std::vector<BLWallSpec>& specs, Id top_point_id_base, Id cell_id_base,
                                      unsigned max_layers = 64);

/*! Stitch an extruded BL stack into an existing distributed Owned volume mesh:
 *  - Remaps wall vertices of existing volume cells to their matching outer_skin vertices (1-to-1 conforming);
 *  - Smoothly pushes nearby interior volume vertices along the replicated frame field (rank-consistent, zero MPI);
 *  - Verifies strict positivity of every volume and BL tetrahedron (Validity First);
 *  - Inserts the rank-owned BL tetrahedra (owned by the rank that owns the adjacent volume cell) and builds H7 marks. */
BLStitchResult StitchBLIntoVolume(World& world, Owned& working, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                  const std::vector<BLWallSpec>& specs, const BLExtrusionResult& extrusion,
                                  double blend_radius_factor = 4.0);

/*! Options for coupled multi-layer BL extrusion and volume stitching. */
struct BLMultiStitchOptions {
  unsigned max_layers = 64;
  unsigned smoothing_iters = 30;  ///< Iterations of the constrained elastic solve per layer.
  double min_outer_tet_ratio = 1e-3;  ///< Min Euclidean hmin/lmax floor for pushed-back outer tets.
  /// Volume boundary vertices that must stay fixed (e.g. FARFIELD).
  std::unordered_set<Id> fixed_boundary_ids;
  /// Volume boundary vertices constrained to slide on a plane (e.g. SYMMETRY: vertex_id -> unit plane normal).
  std::unordered_map<Id, std::array<double, 3>> slip_plane_normals;
  /// Optional FacetBinding to assign to extruded BL side faces whose 3 vertices all lie on a slip/symmetry plane.
  SU2Native3D::FacetBinding slip_plane_binding{};
  double first_height_tolerance = 0.10;  ///< Relative tolerance used by the subsequent H9 audit.
  bool retain_tets = true;  ///< Keep the explicit global extrusion as well as the stitched local volume.
};

/*! Result of coupled multi-layer BL extrusion + elastic volume displacement + conforming stitching. */
struct BLMultiStitchResult {
  bool valid = false;
  std::string reason;
  BLExtrusionResult extrusion;
  BLStitchResult stitch;
  size_t generated_tets = 0;  ///< Global extrusion count, before the zero-layer fallback.
};

/*! Coupled H6 + volume stitching: advances the BL layer-by-layer (up to max_layers), smoothly pushing the
 *  distributed volume mesh with constrained elastic motion (slip on symmetry planes, fixed on farfield),
 *  reconstructing obstructed cavities and growing adaptive sections at their local layer heights.
 *  The protected outer skin may have a different triangulation from the wall. Collective on world. */
BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(World& world, Owned& working, const WallSurfaceMesh& wall,
                                                 const BLWallFrame& frame, const std::vector<BLWallSpec>& specs,
                                                 Id top_point_id_base, Id cell_id_base,
                                                 const BLMultiStitchOptions& options = {});

/*! H8: apply the graded normal constraint on both sides of the stitched surface. Collective on world. */
void ApplyBLTransition(World& world, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                       const std::vector<BLWallSpec>& specs, const BLExtrusionResult& extrusion, unsigned max_layers,
                       Owned& outer, Owned& layers);

struct BLMergers {
  uint64_t points = 0, layer = 0, outer = 0;
};

// Collective contraction on the final skin, preserving both normal projections.
BLMergers MergeBLEnds(World& world, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                      const std::vector<BLWallSpec>& specs, BLExtrusionResult& extrusion, double clearance,
                      Owned& layers, Owned& outer, BLProtectionState& protection);

class IdSequence;
struct MemoryBudget;
struct BLReconnections {
  size_t cavities = 0, erased = 0, made = 0;
};

/*! Rebuild exterior cavities against the final protected layer. Collective on world. */
BLReconnections ReconnectBLExterior(World& world, const WallSurfaceMesh& skin, Owned& outer, IdSequence& ids,
                                    double clearance, MemoryBudget& budget);
struct BLRowChanges {
  uint64_t points = 0, removed = 0, inserted = 0;
  // A bisector inherits the mean of the two constrained endpoint tensors.
  // Its sensor alone cannot recover this value after the old prism is removed.
  struct Replacement {
    Id id;
    uint32_t panel;
    uint8_t level;
    std::array<uint8_t, 4> corners;
    std::array<Tensor, 4> metric;
  };
  std::vector<Replacement> replacements;
  uint64_t before = 0, after = 0, unmeasured = 0;
};

// Both surrounding sections and all exposed sides are fixed. New cells use the H8 owner's sequence.
BLRowChanges RecombineBLRows(World& world, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                             const std::vector<BLWallSpec>& specs, const BLExtrusionResult& extrusion,
                             double tolerance, Id last_point, IdSequence& ids, Owned& layers,
                             BLProtectionState& protection);

struct BLQualityReport {
  uint64_t cells = 0, layers = 0, layer_rejected = 0, moved = 0;
  uint64_t shape = 0, large = 0, rejected = 0, severe = 0, over4 = 0;
};

/*! Redistribute complete joined stars tangentially and measure the final rows on the bound mesh. */
BLQualityReport ImproveBLQuality(World& world, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                 const std::vector<BLWallSpec>& specs, const BLExtrusionResult& extrusion,
                                 const BLRowChanges& changes, const BLProtectionState& protection, Owned& mesh,
                                 double clearance, bool timings);

/*! H9: Verify first-row normal height measured directly from each adapted wall mesh face (Decision 8, 10% tol).
 *  When `frame` is provided with non-empty `h0_loc`, checks against each face's mean local target h0. Collective on world. */
BLHeightAudit VerifyBLFirstHeights(World& world, const Owned& working, const WallSurfaceMesh& wall,
                                   const std::vector<BLWallSpec>& specs, const BLProtectionState& protection,
                                   double tolerance = 0.10, const BLWallFrame* frame = nullptr);

/* --- BL-6: Strip & Re-extrude (Event 2+ full surface + BL regeneration) --- */

/*! Lightweight pre-BL base mesh + matching BoundaryParameterState reference saved right before BL extrusion. */
struct BLFreeBase {
  Owned working;                                                   ///< Conforming BL-free volume mesh (rank-local).
  std::shared_ptr<const SU2Native3D::PlanarReference> reference;   ///< Matching PlanarReference / BoundaryParameterState.
  size_t wall_faces = 0;                                           ///< Global BL wall face count at capture time.
  bool Valid() const { return bool(reference) && reference->Mapped(); }
};

/*! Process-local in-memory cache of the most recent BLFreeBase per immutable authority & communicator shape.
 *  Strictly Mode S BL only; avoids modifying SU2Native3D::ReferenceState or Euler WW1 storage accounting. */
void StoreBLFreeBase(const SU2Native3D::PlanarReference& authority_owner, int world_size, int world_rank,
                     BLFreeBase base);
bool HasBLFreeBase(const SU2Native3D::PlanarReference& authority_owner, int world_size, int world_rank);
bool LoadBLFreeBase(const SU2Native3D::PlanarReference& authority_owner, int world_size, int world_rank,
                    BLFreeBase& out);
void ClearBLFreeBaseCache();

/*! Persist/restore `<mesh_path>.native_bl_base` alongside `.native_ref`. Collective on world.
 *  Version 2 restores cell owners on the same worker count. Other sizes and v1 use weighted Morton cuts.
 *  A failed read leaves the output unchanged. An empty reason denotes an absent optional sidecar. */
bool WriteBLFreeBase(World& world, const std::string& path, const BLFreeBase& base, std::string& reason);
bool WriteCachedBLFreeBase(World& world, const SU2Native3D::PlanarReference& authority_owner,
                           const std::string& path, std::string& reason);
bool ReadBLFreeBase(World& world, const std::string& path,
                    const std::shared_ptr<const SU2Native3D::PlanarReference>& current_reference,
                    size_t memory_ceiling, BLFreeBase& out, std::string& reason);

/*! Summary of projecting a Cycle N RANS donor metric onto a BL-free base mesh for Event 2+ Strip & Re-extrude. */
struct BLMetricProjectionResult {
  bool valid = false;
  std::string reason;
  size_t base_vertices = 0;
  size_t p1_hits = 0;           ///< Base vertices interpolated via exact P1 barycentric donor tet lookup.
  size_t fallback_hits = 0;     ///< Base vertices resolved via nearest-donor-vertex fallback.
  size_t column_hits = 0;       ///< Donor vertices projected onto wall tangent plane within 0 <= d <= thickness.
  double sensor_scale_alpha = 1.0;
  double outer_scale_alpha = 1.0;
  double predicted_total_points = 0.0;
};

/*! Project the distributed Cycle N RANS metric (held in donor_working) onto a BL-free base_working mesh:
 *  1) Exact distributed P1 barycentric interpolation (with nearest-donor-vertex fallback for curved boundaries);
 *  2) Column tangential projection (0 <= d <= thickness) onto wall 2D tangent plane (e1, e2) with normal-eigenvalue
 *     stripping (eliminating the 1/h0^2 BL normal eigenvalue leak while preserving shock/wake tangential anisotropy);
 *  3) Normal-component stripping on near-wall interior vertices (0 < d <= 2*T) + outer AR <= 5.0 cap;
 *  4) 1D bisection on global scalar alpha so predicted (outer + newly-extruded BL + H8) points hit target_points
 *     using the extrusion law including sampled heights and incident altitude limits on the current base
 *     (when target_points > 0; if target_points <= 0, alpha = 1.0 is preserved verbatim).
 *  Collective on world. */
BLMetricProjectionResult ProjectMetricOntoBLFreeBase(
    World& world, const Owned& donor_working, Owned& base_working,
    const SU2Native3D::PlanarReference& base_reference,
    const std::unordered_map<int, uint32_t>& marker_to_spec,
    const std::vector<BLWallSpec>& specs,
    double target_points, double surface_tolerance = 0.0,
    bool hausd_aniso = false, double geom_angle_deg = 0.0,
    const std::vector<WallH0Sample>* h0_samples = nullptr);

/*! Result of Approach 1A topological BL strip directly from a distributed BL volume mesh. */
struct BLStripResult {
  bool valid = false;
  std::string reason;
  size_t removed_bl_cells = 0;
  size_t snapped_vertices = 0;
  size_t inverted_outer_cells = 0;
};

/*! Secondary fallback (Approach 1A): topologically strip extruded BL cells from a distributed BL mesh,
 *  snapping exposed outer_skin vertices back onto their closest wall surface footprint and restoring
 *  wall physical bindings while certifying strict positivity (rolling back cleanly on any inversion).
 *  Collective on world. */
BLStripResult StripBLFromVolume(World& world, Owned& working,
                                const SU2Native3D::PlanarReference& reference,
                                const std::unordered_map<int, uint32_t>& marker_to_spec,
                                const std::vector<BLWallSpec>& specs);

}  // namespace SU2NativeLocal3D
