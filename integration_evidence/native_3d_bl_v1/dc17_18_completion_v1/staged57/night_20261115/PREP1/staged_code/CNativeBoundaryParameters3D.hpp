/*!
 * \file CNativeBoundaryParameters3D.hpp
 * \brief Sparse boundary geometry records and staged, allocation-free publication.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#pragma once
#include "CNativeAffineReference.hpp"
#include "../parallelization/CPassiveComm.hpp"
#include <optional>
#include <set>
#include <tuple>
namespace SU2Native3D {
struct Patch;
class Directory;
/*! PREP1: the ranks that share the replicated geometry preparation of one remesh job. Each rank works on one
 * contiguous block of the policy edges, the trace edges and the surface faces; the blocks are gathered in rank order
 * and every rank assembles the same result as the serial preparation. The default (one rank) is the serial
 * preparation. */
struct PreparationRanks {
  CPassiveComm::Communicator comm{};
  int rank = 0, size = 1;
  bool Shared() const { return size > 1; }
  /*! The contiguous block [first, last) of n items that this rank works on. */
  std::pair<size_t, size_t> Block(size_t n) const {
    return {n * size_t(rank) / size_t(size), n * size_t(rank + 1) / size_t(size)};
  }
};
class MarkerTolerance3D;
/*! PREP1 (Codex PREP1 pass 2, blocker 2): the inputs of a preparation besides the floating-point environment: a digest
 * of the authority (MobilityInputsDigest), the bit patterns of the feature angle (ADAP_ANGLE) and of the geometry
 * tolerance (ADAP_HAUSD), and a digest of the marker roles with the bit patterns of the marker tolerances (TOL1). */
struct PreparationInputs {
  uint64_t authority = 0, angle = 0, tolerance = 0, markers = 0;
};
/*! The digest of the marker roles and, when `tolerances` is set, of its strict value and the value of each role's
 * marker (bit patterns). */
uint64_t MarkerInputsDigest(const std::map<int, int>& roles, const MarkerTolerance3D* tolerances);
PreparationInputs PreparationInputsOf(const SU2NativeGeometry::MappedFacetReference& authority, double angle,
                                      double tolerance, const std::map<int, int>& roles,
                                      const MarkerTolerance3D* tolerances);
/*! PREP1, collective over ranks: code when every rank proposes the same positive code with the same inputs, otherwise
 * 0 (then every rank prepares alone). The agreement is communication. Without a complete floating-point environment
 * (any target other than x86-64; Codex PREP1 pass 2, blocker 3) it is 0 on every rank and nothing is communicated. */
int AgreedPreparation(int code, const PreparationInputs& inputs, const PreparationRanks& ranks);
/*! PREP1, collective over ranks: the policy edge decisions of all ranks, decided in blocks and gathered in rank order.
 * Empty on every rank when any rank cannot share them (its block failed or threw, another floating-point environment,
 * angle or authority, its local record or its transport does not fit the policy window over live with this budget and
 * ceiling, a malformed record); then each rank decides all edges itself. Every rank returns after the same
 * collectives, whatever fails on it. */
std::optional<SU2NativeGeometry::MobilityEdgeDecisions> SharedMobilityEdges(
    const SU2NativeGeometry::MappedFacetReference& geometry, double angle, const SU2NativeGeometry::AtlasBudget& budget,
    size_t live, size_t ceiling, const PreparationRanks& ranks);
/*! PREP1, collective over ranks: the part of a shared entity-geometry preparation of a rank that has no state to
 * prepare (its policy setup failed). The other ranks then prepare alone. */
void AbsentFromSharedEntityGeometry(const PreparationRanks& ranks);
/*! PREP1 (tests only): the points of the shared preparation where a test makes one rank fail. */
enum class PreparationFault {
  None = 0,
  EdgeBlock,
  EdgeBuffers,
  EdgeAssembly,
  EntityBlock,
  EntityBuffers,
  EntityAssembly
};
/*! Tests only: from now on, rank `rank` throws std::bad_alloc at `point` (PreparationFault::None clears it). No
 * production path calls this; the default matches nothing. */
void InjectPreparationFault(PreparationFault point, int rank);
/*! PREP1 (tests): the traces of `in` written as the shared entity record writes them and read back into `out` as every
 * rank reads them. False when a decoded trace does not have its recorded storage (TraceBytes, capacities included). */
bool RoundTripSharedTraces(const SU2NativeGeometry::BoundaryCoverage& in, SU2NativeGeometry::BoundaryCoverage& out);
/*! Count of policy constructions in this process that were answered from the policy memo (tests only; no decision
 * reads it). */
size_t MobilityPolicyReplays();
/*! Count of entity-geometry preparations in this process that were assembled from shared rank blocks (tests only;
 * no decision reads it). */
size_t SharedEntityAssemblies();
/*! Count of shared preparation steps in this process that a rank refused because its local record did not fit its
 * window (Codex PREP1 pass 2, blocker 1; tests only, no decision reads it). */
size_t PreparationStagingRefusals();
struct ModelShareBound {
  double model_to_mesh = 0;
  bool outside = false;
  size_t roots = 0;
};
struct SurfaceFace {
  Face v;
  Id facet = 0;
  template <class Stream>
  void Fields(Stream& s) {
    s(v, facet);
  }
};

struct BoundaryPoint {
  Node node;
  SU2NativeGeometry::SurfaceBinding binding;
  template<class S>void Fields(S& s){s(node,binding);}
};
using BoundaryPoints=std::map<Id,BoundaryPoint>;
size_t BoundaryCoverageBytes(const SU2NativeGeometry::BoundaryCoverage&);
/*! ZR1: true while a local-core patch scope is open on this thread; then a private view bounds a new parameter row
 *  before it mutates (ZR1-29). Without a patch scope the legacy insertion order is kept. */
inline thread_local bool patch_view_bound = false;
/*! Deep payload bytes of one trace record, the per-trace measure that BoundaryCoverageBytes sums. */
size_t EdgeTraceBytes(const SU2NativeGeometry::EdgeTrace&);
size_t BoundaryAtlasBytes(const SU2NativeGeometry::BoundaryCoverage&,const SU2NativeGeometry::MobilityPolicy&);
std::vector<char> EncodeBoundaryAtlas(const SU2NativeGeometry::BoundaryCoverage&,const SU2NativeGeometry::MobilityPolicy&,
                                    size_t ceiling=SIZE_MAX,size_t caller_bytes=0);
void DecodeBoundaryAtlas(const std::vector<char>&,SU2NativeGeometry::BoundaryCoverage&,SU2NativeGeometry::MobilityPolicy&,
                         size_t ceiling=SIZE_MAX,size_t caller_bytes=0);
SU2NativeGeometry::AtlasBudget BoundaryAtlasBudget(size_t encoded_bytes,size_t ceiling=SIZE_MAX,size_t caller_bytes=0);
struct BoundaryParameterEdit {
  BoundaryPoint point;
  uint64_t revision=0;
  bool insert=false;
  template<class S>void Fields(S& s){s(point,revision,insert);}
};
struct BoundaryFaceChange {
  Face nodes{};
  Id facet=0;
  bool insert=false;
  template<class S>void Fields(S& s){s(nodes,facet,insert);}
};
/*! Immutable point identities inside a publication epoch: movement replaces the identity.
 * Only boundary records are retained. Geometry/source values and volume nodes are separate. */
class BoundaryParameterState {
 public:
  struct Entry {
    BoundaryPoint point;
    uint64_t faces=0;
    template<class S>void Fields(S& s){s(point,faces);}
  };
  using Coordinate=std::array<double,3>;
  using Entries=std::map<Id,Entry>;
  using Support=std::tuple<unsigned,Id,double,double>;
  using FacetFaceIndex=std::set<std::pair<Id,Face>>;
  using FacetFaceRange=std::pair<FacetFaceIndex::const_iterator,FacetFaceIndex::const_iterator>;
  struct Publication {
    size_t ResidentBytes() const;
    Entries added;
    std::map<Coordinate,Id> coordinates;
    std::map<Support,Id> supports;
    std::set<Id> removed;
    std::map<Id,uint64_t> final_counts;
    std::map<Face,SurfaceFace> surface_added;
    std::set<Face> surface_removed;
    SU2NativeGeometry::BoundaryCoverage coverage_added;
    std::set<Face> coverage_removed;
    std::set<Edge> traces_removed;
    std::map<Edge,uint64_t> edge_counts;
    std::map<Edge,SurfaceFace> edge_incident;
    std::set<std::pair<Edge,Face>> edge_faces_added,edge_faces_removed;
    std::set<std::pair<Id,Face>> facet_faces_added,facet_faces_removed,vertex_faces_added,vertex_faces_removed;
    uint64_t before=0,after=0;
    bool valid=false;
   private:
    friend class BoundaryParameterState;
    const BoundaryParameterState* prepared_for=nullptr;
  };
  /*! policy_source (PREP1): a live authority whose recorded policy may stand for this authority's policy when all
   *  policy inputs of the two are bitwise equal (MappedFacetReference::SameMobilityInputs). */
  BoundaryParameterState(std::shared_ptr<const SU2NativeGeometry::MappedFacetReference> geometry,
                         const BoundaryPoints& points, const std::vector<SurfaceFace>& surface, uint64_t revision = 1,
                         size_t ceiling = SIZE_MAX, size_t caller_bytes = 0,
                         const SU2NativeGeometry::BoundaryCoverage& coverage = {},
                         const SU2NativeGeometry::MobilityPolicy& mobility = {},
                         SU2NativeGeometry::AtlasBudget* reservation = nullptr, double geometry_tolerance = 0,
                         const SU2NativeGeometry::MappedFacetReference* policy_source = nullptr);
  using EntityKey=std::tuple<Id,Id,int>;
  using Certificates = std::map<EntityKey, SU2NativeGeometry::MappedFacetReference::SurfaceUnionBounds>;
  bool EntityGeometry()const{return geometry_tolerance>0;}
  double GeometryTolerance()const{return geometry_tolerance;}
  EntityKey Entity(Id facet)const;
  bool ContainsEntityFace(Id facet,const std::array<BoundaryPoint,3>&)const;
  /*! With ranks (PREP1, collective over ranks), the trace and face checks are shared; the result is the same. */
  std::shared_ptr<BoundaryParameterState> WithEntityGeometry(double tolerance, SU2NativeGeometry::AtlasBudget&,
                                                             size_t ceiling = SIZE_MAX, size_t caller_bytes = 0,
                                                             const PreparationRanks* ranks = nullptr) const;
  /*! Rigorous whole-face mesh-to-model upper bound with current entity associations. */
  double EntityFaceError(Id facet,const std::array<SU2NativeGeometry::SurfaceBinding,3>&,
      const std::array<Point,3>&,SU2NativeGeometry::AtlasBudget*,SU2NativeGeometry::SurfaceQueryNeed need,double minimum_error=0)const;
  const Certificates&
      GeometryCertificates(SU2NativeGeometry::AtlasBudget&,bool complete=false,const std::vector<double>* reverse_bounds=nullptr,
                           Certificates* complete_proof=nullptr)const;
  bool ReverseProofComplete(const std::vector<double>& reverse_bounds) const;
  std::vector<ModelShareBound> ModelProofShare(SU2NativeGeometry::AtlasBudget&,
                                             const std::vector<double>& reverse_bounds,
                                             SU2NativeGeometry::ProofShare) const;
  const Certificates& AdoptModelProof(const std::vector<double>& reverse_bounds,
                                      const std::vector<ModelShareBound>& joined, Certificates* complete_proof = nullptr) const;
  /*! Mesh-to-model bounds for the given owned faces, in canonical entity-key order. */
  std::vector<double> OwnedFaceReverseBounds(const std::vector<SurfaceFace>&,SU2NativeGeometry::AtlasBudget&)const;
  const Entries& Records()const{return records;}
  const std::map<Face,SurfaceFace>& Surface()const{return surface;}
  const SU2NativeGeometry::BoundaryCoverage& Coverage()const{return coverage;}
  const SU2NativeGeometry::MobilityPolicy& Mobility()const{return mobility;}
  bool ResolveCoverage(const SurfaceFace&,SU2NativeGeometry::FaceCoverage&,SU2NativeGeometry::AtlasBudget&,std::string&)const;
  bool ResolveTrace(Edge,const SurfaceFace&,SU2NativeGeometry::EdgeTrace&,SU2NativeGeometry::AtlasBudget&,std::string&)const;
  const SurfaceFace* IncidentFace(Edge edge)const;
  std::array<const SurfaceFace*,2> IncidentFaces(Edge edge)const;
  /*! Borrowed views remain valid until Commit, assignment, replacement or destruction.
   * Component-mode facet queries conservatively return the complete canonical component. */
  FacetFaceRange FacesOnOriginalFacet(Id facet)const;
  /*! Borrowed until Commit, assignment, replacement or destruction. */
  FacetFaceRange FacesOnVertex(Id vertex)const;
  const BoundaryPoint* Find(Id id)const;
  const BoundaryPoint* Find(Point point)const;
  bool FrozenSeamPoint(Id id) const;
  bool FrozenSeamEdge(Edge edge) const;
  bool MixedSeamFaces(Id first, Id second) const;
  void CheckFrozenSeamPoint(Node staged) const;
  void CheckNewSeamCoordinates(Node staged, const Publication&) const;
  void CheckFrozenSeam(const BoundaryPoints& points, const std::vector<SurfaceFace>& faces,
                       const BoundaryPoints* split_overlay = nullptr) const;
  void CheckSeamSplit(Edge edge, const std::array<SurfaceFace, 2>& parents,
                      const std::array<SurfaceFace, 4>& children, const BoundaryPoints& points,
                      Id inserted) const;
  std::pair<size_t, size_t> FrozenSeamCounts() const;
  const SU2NativeGeometry::MappedFacetReference& Geometry()const{return *geometry;}
  uint64_t Revision()const{return revision;}
  std::shared_ptr<const SU2NativeGeometry::MappedFacetReference> Authority()const{return geometry;}
  /*! Metadata-only policy setup over this validated state; geometry, topology and revision stay unchanged. */
  /*! With decided (PREP1), the policy edge loop replays the gathered edge decisions; the result is the same. */
  std::shared_ptr<BoundaryParameterState> WithMobilityPolicy(
      double angle, const std::map<int, int>& roles, SU2NativeGeometry::AtlasBudget& reservation,
      size_t ceiling = SIZE_MAX, size_t caller_bytes = 0,
      const SU2NativeGeometry::MobilityEdgeDecisions* decided = nullptr) const;
  /*! Boundary-only transport, sharing already agreed immutable authority/indexes. */
  size_t PayloadBytes()const;
  std::vector<char> Payload()const;
  static std::shared_ptr<BoundaryParameterState> FromPayload(
      std::shared_ptr<const SU2NativeGeometry::MappedFacetReference> geometry,const std::vector<char>& bytes,
      size_t ceiling=SIZE_MAX,size_t caller_bytes=0);
  /*! Preserve forward parameters/coordinates; only current mesh identities change. */
  std::shared_ptr<BoundaryParameterState> Rebind(const std::map<Id,Id>& numbering,
      size_t ceiling=SIZE_MAX,size_t caller_bytes=0)const;
  size_t ResidentBytes()const;
  /*! Canonical declaration/record bytes for collective agreement and snapshots, not a new sidecar. */
  std::vector<char> Snapshot()const;
  size_t SnapshotBytes()const;
  /*! Global boundary-only deltas; caller transports/admit counts collectively before invoking.
   * Prepares changed map nodes only, never copies the entire accepted table per transaction.
   * Old/new ideal facet boundaries must agree, including exact feature subdivisions.
   * Covers may update retained faces; changing a retained trace requires all accepted incident faces together.
   * Actual tetrahedra, embedding, metric/height and full-star reservations remain caller duties. */
  Publication Prepare(const std::vector<BoundaryParameterEdit>& edits,const std::vector<BoundaryFaceChange>& faces,
      std::string& reason,size_t ceiling=SIZE_MAX,size_t caller_bytes=0,
      const SU2NativeGeometry::BoundaryCoverage& coverage_delta={},SU2NativeGeometry::AtlasBudget* reservation=nullptr)const;
  /*! Local noncommitting preflight for complete old/fresh stars with exported boundary data;
   * publication still requires the collective atomic check. */
  bool CheckReplacement(const Patch& old,const Patch& fresh,std::string& reason,size_t ceiling=SIZE_MAX,
      size_t caller_bytes=0,SU2NativeGeometry::AtlasBudget* reservation=nullptr)const;
  static std::vector<BoundaryParameterEdit> Changes(const Patch& old,const Patch& fresh,uint64_t revision);
  /*! Owned unpublished single-worker construction only; distributed state still publishes through Directory.
   * Refuses foreign/stale/unprepared receipts before the existing allocation-free commit. */
  void CommitPrivate(Publication&& publication);
 private:
  struct EntitySurface {
    std::vector<std::array<Point, 3>> faces;
    double reverse = 0;
    size_t roots = 0;
  };
  size_t CertificateLiveBytes(const SU2NativeGeometry::AtlasBudget&) const;
  std::map<EntityKey, EntitySurface> CertificateSurfaces(SU2NativeGeometry::AtlasBudget&, bool complete,
                                                       const std::vector<double>* reverse_bounds) const;
  void ValidateEntityFeatures(SU2NativeGeometry::AtlasBudget&)const;
  /*! The entity-geometry preparation of one rank alone (the serial body of WithEntityGeometry). */
  std::shared_ptr<BoundaryParameterState> MigrateEntityGeometry(double tolerance, SU2NativeGeometry::AtlasBudget&,
                                                                size_t ceiling, size_t caller_bytes) const;
  /*! PREP1: the same preparation with the trace and face checks shared over the ranks (collective). */
  std::shared_ptr<BoundaryParameterState> SharedEntityGeometry(double tolerance, SU2NativeGeometry::AtlasBudget&,
                                                               size_t ceiling, size_t caller_bytes,
                                                               const PreparationRanks& ranks) const;
  /*! PREP1: this rank's block of the shared entity preparation, as a record (empty when the block failed or its local
   *  record does not fit the window over live); decoded: the storage that decoding the record allocates. */
  std::optional<std::vector<char>> SharedEntityBlock(double tolerance, const SU2NativeGeometry::AtlasBudget& budget,
                                                     size_t live, size_t ceiling, const PreparationRanks& ranks,
                                                     size_t& decoded) const;
  friend class Directory;
  void Commit(Publication&& publication)noexcept;
  std::shared_ptr<const SU2NativeGeometry::MappedFacetReference> geometry;
  Entries records;
  std::map<Face,SurfaceFace> surface;
  std::map<Coordinate,Id> coordinates;
  std::map<Support,Id> supports;
  SU2NativeGeometry::BoundaryCoverage coverage;
  SU2NativeGeometry::MobilityPolicy mobility;
  std::map<Edge,uint64_t> edge_counts;
  std::map<Edge,SurfaceFace> edge_incident;
  std::set<std::pair<Edge,Face>> edge_faces;
  FacetFaceIndex facet_faces,vertex_faces;
  double geometry_tolerance=0;
  mutable uint64_t certificate_revision=0;
  mutable std::map<EntityKey,SU2NativeGeometry::MappedFacetReference::SurfaceUnionBounds> geometry_certificates;
  uint64_t revision;
};
} // namespace SU2Native3D
