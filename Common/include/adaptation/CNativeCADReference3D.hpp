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
#ifdef HAVE_MPI
#include <mpi.h>
#endif
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace SU2NativeCAD {

using SU2Native3D::Facet;
using SU2Native3D::Id;
using SU2Native3D::PlanarReference;
using SU2Native3D::Point;

/*! True when SU2 was compiled with OpenCASCADE (-Denable-occt=true / HAVE_OCCT). */
bool Available();

/*! Persistent CAD B-Rep association for a single mesh vertex (independent of mesh facet barycentric coordinates). */
struct CADEntityAssociation {
  uint8_t dim = 3;        // 0 = TopoDS_Vertex, 1 = TopoDS_Edge, 2 = TopoDS_Face, 3 = unassociated
  int entity_id = -1;     // CAD vertex_id (dim 0), edge_id (dim 1), or face_id (dim 2)
  double u = 0.0;         // curve parameter t (dim 1) or surface parameter u (dim 2)
  double v = 0.0;         // surface parameter v (dim 2)
  double distance = 0.0;  // Euclidean distance from mesh point to CAD entity
  bool in_trim = false;   // true when inside/on trimmed CAD face (dim 2) or on curve/vertex (dim 0/1)
  bool Valid() const { return dim <= 2 && entity_id >= 0; }
};

struct CADProjection {
  Point point{};
  Point normal{};
  Point d1{}, d2{};
  double u = 0.0, v = 0.0;
  double k1 = 0.0, k2 = 0.0;
  double distance = 0.0;
  int face_id = -1;
  bool valid = false;
  bool in_trim = false;
  bool has_curvature = false;
};

double PointToTriangleDistSq(Point p, Point a, Point b, Point c);

// Construction uses ordered panel errors and rank-local inverse misses. Only the full certificate can pass a wall.
struct CADWallSamples {
  struct Gap {
    size_t triangle;
    Point point;
    double tolerance;
  };
  std::vector<double> forward;
  std::vector<Gap> inverse;
  bool truncated = false;
};

struct CADHausdorffCertificate {
  enum class Verdict : uint8_t { Passed = 0, Violated = 1, Incomplete = 2 };
  struct WorstSample {
    double dist = 0.0;
    double tol = 0.0;
    int face_id = -1;
    Point p{};
    uint8_t proj_type = 0;  ///< 0 = trimmed face, 1 = B-Rep trim edge, 2 = failed projection.
  };
  double mesh_to_cad_max = 0.0;
  double mesh_to_cad_p99 = 0.0;
  double cad_to_mesh_sampled_max = 0.0;
  double cad_to_mesh_max = 0.0;  ///< Diagnostic sample maximum plus estimated deflection, not a proof.
  double cad_to_mesh_p99 = 0.0;  ///< True 99th percentile over all CAD samples across all participating MPI ranks.
  double ref_deflection = 0.0;
  double bidirectional_max = 0.0;
  size_t mesh_triangles_checked = 0;
  size_t cad_ref_samples_checked = 0;
  size_t mesh_exceeding_tol = 0;
  size_t cad_exceeding_tol = 0;
  size_t expected_cad_faces = 0;
  size_t covered_cad_faces = 0;
  size_t occt_exceptions = 0;
  size_t depth_exhausted_cells = 0;
  size_t unproven_mesh_triangles = 0;
  size_t unproven_cad_cells = 0;
  size_t continuous_tiles = 0;  ///< Nonzero only after proving both directions on the entire selected domain.
  size_t initial_open_mesh = 0, initial_open_cad = 0, initial_depth_exhausted = 0;
  size_t failed_projections = 0;
  Verdict verdict = Verdict::Incomplete;
  bool within_tolerance = false;
  std::vector<WorstSample> worst_m2s;
  std::vector<WorstSample> worst_s2m;
};

struct CADProfileStats {
  uint64_t proj_local_calls = 0;
  uint64_t cache_hits = 0;
  uint64_t cache_misses = 0;
  uint64_t ref_normal_bypass = 0;
  uint64_t l0_accept = 0;
  uint64_t l0b_global_calls = 0;
  uint64_t l1_ring_calls = 0;
  uint64_t l2_ring_calls = 0;
  uint64_t dim1_calls = 0;
  uint64_t dim0_calls = 0;
  uint64_t proj_to_face_calls = 0;
  uint64_t eval_face_calls = 0;
  double t_l0 = 0.0;
  double t_l0b = 0.0;
  double t_l1 = 0.0;
  double t_l2 = 0.0;
  double t_dim10 = 0.0;
  double t_proj_to_face = 0.0;
};

/*! CAD-8B: Immutable B-Rep curve chain segment (mesh-independent CAD topology). */
using CADCurveChainSegment = SU2Native3D::BoundaryParameterState::CADCurveChainEntry;

/*! Keep an identified seam even if projection fails, so a frozen seam cannot fall back to a polyline. */
struct CADCurveSplit {
  std::optional<SU2NativeGeometry::SeamInterval> interval;
  std::optional<SU2Native3D::BoundaryPoint> point;
};
CADCurveSplit ProjectCurveSplit(const SU2Native3D::BoundaryParameterState& state,
                               const SU2Native3D::BoundaryPoint& a, const SU2Native3D::BoundaryPoint& b,
                               Id facet0, Id facet1, SU2Native3D::Node query);

/*! CAD-8B: Per-model B-Rep curve chain cache statistics (memory & hit/miss accounting). */
struct CADChainCacheStats {
  uint64_t calls = 0;
  uint64_t hits = 0;
  uint64_t misses = 0;
  uint64_t chains_built = 0;
  uint64_t eval_edges_saved = 0;
  size_t resident_bytes = 0;
  double build_seconds = 0.0;
  double query_seconds = 0.0;
};

struct CADPromotionStats {
  size_t cad_vertices = 0;
  size_t cad_faces = 0;
  size_t cad_edges = 0;
  size_t cad_smooth_seams = 0;
  size_t cad_physical_edges = 0;
  size_t facets_matched = 0;
  size_t facets_curved = 0;
  size_t facets_flat_fallback = 0;
  size_t edges_on_cad_curve = 0;
  size_t facets_out_of_trim_accepted = 0;
  size_t facets_reassigned_by_trim = 0;
  size_t facets_reassigned_by_topo = 0;
  size_t adj_same_face = 0;
  size_t adj_smooth_seam = 0;
  size_t adj_physical_edge = 0;
  size_t adj_vertex_corner = 0;
  size_t adj_incompatible = 0;
  size_t vtx_face_pairs = 0;
  size_t vtx_cad_associated = 0;
  size_t vtx_dim0 = 0;
  size_t vtx_dim1 = 0;
  size_t vtx_dim2 = 0;
  size_t vtx_out_of_trim = 0;
  double max_vertex_dist = 0.0;
  double p99_vertex_dist = 0.0;
  double max_vertex_pair_dist = 0.0;
  double vtx_cad_dist_p99 = 0.0;
  double vtx_cad_dist_max = 0.0;
  double max_patch_error = 0.0;
  uint64_t association_digest = 0;         // Partition-independent canonical facet association digest
  uint64_t vertex_association_digest = 0;  // Partition-independent canonical vertex association digest
  std::string resolved_unit;
};

/*! Partition-independent canonical keys for MPI-deterministic CAD association digests and ordering. */
uint64_t CanonicalCoordBits(double x);
std::array<uint64_t, 3> CanonicalPointKey(Point p);
std::array<uint64_t, 10> CanonicalFacetKey(int marker, Point p0, Point p1, Point p2);

struct CADFreeCurvePair {
  int a, b, relative_sign;
  double resolution;
  Id facet_a = UINT64_MAX, facet_b = UINT64_MAX;
};

/*!
 * \brief Immutable OpenCASCADE B-Rep CAD model wrapper (PIMPL; no OCCT headers leak into SU2 headers).
 */
class CADModel3D {
 public:
  ~CADModel3D();
  static std::shared_ptr<const CADModel3D> Load(const std::string& filename, const std::string& unit = "AUTO");

  size_t NumVertices() const;
  size_t NumFaces() const;
  size_t NumEdges() const;
  size_t NumSmoothSeams() const;
  size_t NumPhysicalEdges() const;
  /*! Geometric candidates for wall patches only. Leaves the B-Rep and its adjacency unchanged. */
  std::vector<CADFreeCurvePair> FreeCurvePairs() const;
  const std::string& ResolvedUnit() const;
  double Diagonal() const;

  /*! True when CAD faces f0 and f1 share a B-Rep edge (or f0 == f1). */
  bool FacesAdjacent(int f0, int f1) const;
  /*! True when CAD faces f0 and f1 share a G1-smooth internal seam (dihedral < 15 deg). */
  bool FacesSmoothAdjacent(int f0, int f1) const;
  /*! Conservative broad phase for a nearer projection on an adjacent support. */
  bool FaceInRange(Point query, int face_id, double distance) const;
  /*! True when CAD faces f0 and f1 share a B-Rep TopoDS_Vertex (corner adjacency, or f0 == f1). */
  bool FacesShareVertex(int f0, int f1) const;
  /*! List of CAD face indices adjacent to face_id via a B-Rep edge. */
  std::vector<int> AdjacentFaces(int face_id) const;
  /*! List of CAD face indices smooth-adjacent to face_id across a G1-smooth internal seam. */
  std::vector<int> SmoothAdjacentFaces(int face_id) const;
  /*! Include a mixed junction only when its nearest shared curve is regular at the query. */
  std::vector<int> SmoothAdjacentFaces(int face_id, Point query) const;
  /*! List of CAD face indices sharing a B-Rep TopoDS_Vertex with face_id. */
  std::vector<int> VertexAdjacentFaces(int face_id) const;

  /*! B-Rep edge topology queries. */
  bool EdgeIsSmoothSeam(int edge_id) const;
  std::pair<int, int> EdgeFaces(int edge_id) const;
  std::pair<int, int> EdgeVertices(int edge_id) const;
  std::pair<double, double> EdgeParamBounds(int edge_id) const;
  std::vector<int> VertexIncidentEdges(int vertex_id) const;
  std::vector<int> VertexIncidentFaces(int vertex_id) const;
  std::vector<int> FaceIncidentEdges(int face_id) const;
  bool EdgePeriodicity(int edge_id, bool& periodic, double& period) const;

  /*! Direct OCCT parametric evaluation (no projection search). */
  bool EvaluateVertex(int vertex_id, Point& point) const;
  bool EvaluateEdge(int edge_id, double t, Point& point, Point& tangent) const;
  CADProjection EvaluateFace(int face_id, double u, double v, bool with_curvature = false,
                             bool need_normal = true) const;
  /*! CAD-5D: Query parametric UV periodicity of a CAD face (for UV unwrapping across periodic seams). */
  bool FacePeriodicity(int face_id, bool& u_periodic, double& u_period, bool& v_periodic, double& v_period) const;

  /*! Exact closest point on a CAD face (deterministic tie-break; enforces trimmed face domain when require_in_trim). */
  CADProjection ProjectToFace(Point query, int hint_face = -1, const Point* ref_normal = nullptr,
                              double max_dist = 1e30, bool require_in_trim = true) const;

  /*! Project query directly onto a specific CAD face index in [0, NumFaces()). */
  CADProjection ProjectOnSpecificFace(Point query, int face_id, bool with_curvature = false,
                                      bool need_normal = true) const;

  /*! Local projection on a specific CAD face initialized from a previous (u, v) guess via NextValueOfUV. */
  CADProjection ProjectOnFaceWithGuess(Point query, int face_id, double u_guess, double v_guess,
                                       bool need_normal = true) const;

  /*! L0-L2 local projection initialized from a persistent CADEntityAssociation with topologically constrained fallback. */
  CADProjection ProjectLocal(Point query, const CADEntityAssociation& hint, double max_dist,
                             const Point* ref_normal = nullptr, bool allow_smooth_seam_cross = true) const;

  /*! Closest point on any CAD B-Rep vertex within max_dist; returns vertex index or -1. */
  int ProjectToAnyVertex(Point query, double max_dist, Point& projected, double& dist) const;

  /*! Closest point on any CAD B-Rep edge within max_dist; returns edge index or -1. */
  int ProjectToAnyEdge(Point query, double max_dist, Point& projected, double& dist) const;
  int ProjectToAnyEdgeParam(Point query, double max_dist, Point& projected, double& t, double& dist,
                            bool physical_only = false) const;

  /*! Project query onto a specific CAD B-Rep edge index in [0, NumEdges()). */
  bool ProjectOnSpecificEdge(Point query, int edge_id, Point& projected, double& dist) const;
  /*! Pointwise upper bound on this face's trim, or infinity if no witness fits the limit. */
  double TrimDistance(Point query, int face_id, double limit, SU2NativeGeometry::AtlasBudget* budget) const;
  bool ProjectOnSpecificEdgeParam(Point query, int edge_id, Point& projected, double& t, double& dist) const;
  /*! CAD-7C: Project query onto a specific CAD B-Rep edge constrained to open parameter interval (t0, t1). */
  bool ProjectOnEdgeInInterval(Point query, int edge_id, double t0, double t1, Point& projected, double& t,
                               double& dist) const;

  /*! With zero inverse capacity, evaluate only the proposed panels on this rank. */
  CADWallSamples SampleWall(const std::vector<std::array<Point, 3>>& triangles, const std::vector<double>& tolerances,
                            double global_tol, const std::map<int, double>& faces, size_t max_gaps = 0
#ifdef HAVE_MPI
                            , MPI_Comm comm = MPI_COMM_SELF
#endif
                            ) const;

  /*! A nonempty active face set restricts both directions, including trim edges. Unproven coverage
   *  cannot pass. All collectives use the supplied communicator. */
  CADHausdorffCertificate CertifyHausdorff(const std::vector<std::array<Point, 3>>& mesh_tris,
                                           const std::vector<double>& tri_tolerances, double global_tol,
                                           double ref_deflection = 0.0,
                                           const std::set<int>* active_cad_faces = nullptr,
                                           const std::map<int, double>* face_tolerances = nullptr
#ifdef HAVE_MPI
                                           , MPI_Comm comm = MPI_COMM_WORLD
#endif
                                           ) const;

  /*! CAD-3F / CAD-4C: Direct-mapped L1 projection cache and per-path OCCT profile statistics. */
  std::pair<uint64_t, uint64_t> CacheStats() const;
  CADProfileStats ProfileStats() const;

  /*! CAD-8B: Return canonical simple open B-Rep curve chains (M >= 2 edges) for (cf, affine plane) or (cf0, cf1).
   *  Memoized per CADModel3D instance (thread-safe, memory-accounted, strictly mesh-independent). */
  std::vector<std::vector<CADCurveChainSegment>> CurveChains(int cf0, int cf1, bool has_affine, Point plane_p,
                                                             Point plane_n, double plane_tol,
                                                             bool bypass_cache = false) const;
  CADChainCacheStats ChainCacheStats() const;

 private:
  CADHausdorffCertificate MeasureWall(CADWallSamples* samples, size_t max_gaps,
                                       const std::vector<std::array<Point, 3>>& triangles,
                                       const std::vector<double>& tolerances, double global_tol, double deflection,
                                       const std::set<int>* active_faces, const std::map<int, double>* face_tolerances
#ifdef HAVE_MPI
                                       , MPI_Comm comm
#endif
                                       ) const;
  CADProjection ProjectToSelectedFace(Point query, int hint_face, const Point* ref_normal, double max_dist,
                                      bool require_in_trim, const std::vector<uint8_t>& selected) const;
  int ProjectToSelectedEdge(Point query, double max_dist, Point& projected, double& t, double& dist,
                            bool physical_only, const std::vector<int>& support) const;
  struct Impl;
  std::unique_ptr<Impl> impl_;
  explicit CADModel3D(std::unique_ptr<Impl> impl);
};

/*!
 * \brief Immutable CAD model + persistent per-facet/per-vertex associations attached to BoundaryParameterState.
 */
struct CADReferenceAttachment {
  std::shared_ptr<const CADModel3D> model;
  std::vector<CADFreeCurvePair> patch_pairs;
  std::map<Id, int> facet_to_cad_face;
  std::map<Id, CADEntityAssociation> vertex_associations;      // Keyed by live mesh node.id (remapped by Rebind).
  std::map<Id, CADEntityAssociation> ref_vertex_associations;  // Keyed by immutable PlanarReference vertex ID.
  std::set<int> planar_markers;
  std::set<int> excluded_markers;

  /*! Populate a fresh live index from a decoded mesh's own numbering. */
  void IndexVertex(Id id, const SU2NativeGeometry::SurfaceBinding& binding);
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

/*! CAD-3E: Re-attach an immutable OCCT CADModel3D + persistent associations to a restarted .native_ref state. */
std::shared_ptr<const PlanarReference> AttachCADToExistingReference(
    std::shared_ptr<const PlanarReference> reference, const std::vector<Facet>& facets,
    const std::set<int>& planar_markers, const std::string& cad_file, const std::string& cad_unit,
    const std::set<int>& excluded_markers = {});

}  // namespace SU2NativeCAD
