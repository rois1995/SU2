/*!
 * \file CNativeLocalSurface3D.hpp
 * \brief Surface geometry and state publication for native local tetrahedral splits.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#pragma once

#include "CNativeLocalCore3D.hpp"
#include "CNativeBoundaryParameters3D.hpp"
#include "CNativeBoundary3D.hpp"
#include <memory>
#include <optional>
#include <stdexcept>

namespace SU2NativeCAD { class CADModel3D; }

namespace SU2NativeLocal3D {
using SU2Native3D::BoundaryPoint;
using SU2Native3D::BoundaryPoints;
using SU2Native3D::SurfaceFace;
using SurfaceEdge = SU2Native3D::Edge;
using SurfaceFaceKey = SU2Native3D::Face;
constexpr double SurfaceDistanceFactor = 0.7;

struct CADWallTargets {
  struct Sample {
    Point p;
    double tol;
  };
  const SU2NativeCAD::CADModel3D* model = nullptr;
  std::map<int, double> faces;
  std::map<SurfaceFaceKey, std::vector<Sample>> panels;
};

struct SurfaceSamples {
  std::array<double, 4> distances{};
  size_t unconverged = 0;
};

enum class SurfaceWalk { None, Tolerance, Far, NoStart, Exception };

struct SurfacePlacement {
  BoundaryPoint point;
  std::optional<SurfaceEdge> parent;
  std::map<SurfaceEdge, SU2NativeGeometry::EdgeTrace> children;
  SurfaceRefusal refusal = SurfaceRefusal::None;
  std::string reason;
  SurfaceWalk walk = SurfaceWalk::None;
  bool Accepted() const { return refusal == SurfaceRefusal::None; }
};

/*! While open, one patch's live bytes are part of every geometry query's baseline (ZR1 2.4, 2.7). */
class SurfacePatchScope {
 public:
  virtual ~SurfacePatchScope() = default;
};

class SurfaceGeometry {
 public:
  virtual ~SurfaceGeometry() = default;
  virtual double Tolerance() const = 0;
  virtual double Tolerance(Id) const { return Tolerance(); }
  double Limit() const { return SurfaceDistanceFactor * Tolerance(); }
  double Limit(const SurfaceFace& face) const { return SurfaceDistanceFactor * Tolerance(face.facet); }
  virtual bool Feature(const SurfaceEdge&) const = 0;
  virtual bool FrozenSeamPoint(Id) const { return false; }
  virtual bool FrozenSeamEdge(const SurfaceEdge&) const { return false; }
  virtual SurfaceSamples Samples(const SurfaceFace&) = 0;
  virtual std::optional<double> Chord(const std::array<Node, 2>&) = 0;
  virtual SurfacePlacement Place(const std::array<Node, 2>&, const std::array<SurfaceFace, 2>&, Id) = 0;
  virtual bool OnEntity(const SurfaceFace&, const BoundaryPoint& middle) = 0;
  virtual void Accept(SurfacePlacement&&) = 0;
  virtual unsigned Dimension(Id) const = 0;
  virtual void Remove(Id) = 0;
  virtual bool OnEntityFace(const SurfaceFace&) const = 0;
  virtual bool WithinTolerance(const SurfaceFace&) = 0;

  // Patch repair (ZR1 2.7). A geometry without patch support returns no parameter context, so every patch is
  // refused before its trial; its scope is a no-op and it never sees a trial.
  virtual const BoundaryPoint* Find(Id) const { return nullptr; }
  virtual const SU2NativeGeometry::EdgeTrace* FindTrace(const SurfaceEdge&) const { return nullptr; }
  virtual std::unique_ptr<SurfacePatchScope> OpenPatchScope(size_t /*live*/) { return nullptr; }
  virtual std::unique_ptr<SU2Native3D::PlanarReference> PatchParameters(const SU2Native3D::Patch&) { return nullptr; }
  /*! A trial journals each Accept so that EndTrial(false) undoes them without allocation; Remove is refused. */
  virtual void ReserveTrial(size_t) { throw std::logic_error("Native local surface trials are not supported."); }
  virtual void BeginTrial() { throw std::logic_error("Native local surface trials are not supported."); }
  virtual void EndTrial(bool) { throw std::logic_error("Native local surface trials are not supported."); }
  /*! Records a physical skin edit with no point edit, so the surface state is rebuilt (ZR1-12). */
  virtual void MarkSkinChanged() {}

  // CAD-5: optional CAD face/UV accessors for bounded local CAD UV patch reconstruction (default: unavailable).
  virtual bool HasCAD() const { return false; }
  virtual int CADFaceForFacet(Id /*facet*/) const { return -1; }
  virtual std::vector<int> CADPatchFaces(Id /*facet*/) const { return {}; }
  virtual double CADFaceNormalSign(int /*cad_face*/) const { return 0.0; }
  virtual bool CADProjectOnFace(Point /*query*/, int /*cad_face*/, Point& /*out_p*/, double& /*out_u*/,
                                double& /*out_v*/, double& /*out_dist*/, Point* /*out_normal*/,
                                bool& /*out_in_trim*/) const {
    return false;
  }
  virtual bool CADEvaluateFace(int /*cad_face*/, double /*u*/, double /*v*/, Point& /*out_p*/,
                               Point* /*out_normal*/, bool& /*out_in_trim*/) const {
    return false;
  }
  virtual bool CADFacePeriodicity(int /*cad_face*/, bool& /*u_periodic*/, double& /*u_period*/,
                                  bool& /*v_periodic*/, double& /*v_period*/) const {
    return false;
  }
  /*! CAD-6D: Retrieve persistent (u, v) on `cad_face` directly without calling OCCT inverse projection. */
  virtual bool CADVertexUV(Id /*vertex_id*/, int /*cad_face*/, double& /*out_u*/, double& /*out_v*/) const {
    return false;
  }
};

class SurfaceQueryScratch {
 public:
  explicit SurfaceQueryScratch(size_t* maximum);
  ~SurfaceQueryScratch();
  SurfaceQueryScratch(const SurfaceQueryScratch&) = delete;
  SurfaceQueryScratch& operator=(const SurfaceQueryScratch&) = delete;

 private:
  size_t* previous_;
};

struct SurfaceEdits {
  BoundaryPoints points;
  std::vector<SurfaceFace> faces;
  SU2NativeGeometry::BoundaryCoverage coverage;
};

struct SurfaceStateResult {
  std::shared_ptr<SU2Native3D::BoundaryParameterState> state;
  size_t splits = 0, removals = 0, modeled_peak = 0;
  double seconds_gather = 0, seconds_build = 0, seconds_check = 0;
};

class StateSurfaceGeometry final : public SurfaceGeometry {
 public:
  StateSurfaceGeometry(std::shared_ptr<const SU2Native3D::PlanarReference>, SU2NativeGeometry::AtlasBudget);
  ~StateSurfaceGeometry() override;

  double Tolerance() const override;
  double Tolerance(Id facet) const override;
  bool Feature(const SurfaceEdge&) const override;
  bool FrozenSeamPoint(Id) const override;
  bool FrozenSeamEdge(const SurfaceEdge&) const override;
  SurfaceSamples Samples(const SurfaceFace&) override;
  std::optional<double> Chord(const std::array<Node, 2>&) override;
  SurfacePlacement Place(const std::array<Node, 2>&, const std::array<SurfaceFace, 2>&, Id) override;
  SurfacePlacement PlaceOnChord(const std::array<Node, 2>&, const std::array<SurfaceFace, 2>&, Id, double);
  bool OnEntity(const SurfaceFace&, const BoundaryPoint&) override;
  void Accept(SurfacePlacement&&) override;
  unsigned Dimension(Id) const override;
  void Remove(Id) override;
  bool OnEntityFace(const SurfaceFace&) const override;
  bool WithinTolerance(const SurfaceFace&) override;
  const BoundaryPoint* Find(Id) const override;
  const SU2NativeGeometry::EdgeTrace* FindTrace(const SurfaceEdge&) const override;
  std::unique_ptr<SurfacePatchScope> OpenPatchScope(size_t live) override;
  std::unique_ptr<SU2Native3D::PlanarReference> PatchParameters(const SU2Native3D::Patch&) override;
  void ReserveTrial(size_t points) override;
  void BeginTrial() override;
  void EndTrial(bool keep) override;
  void MarkSkinChanged() override;
  bool HasCAD() const override;
  int CADFaceForFacet(Id facet) const override;
  std::vector<int> CADPatchFaces(Id facet) const override;
  double CADWallDistance(Id facet, Point query, size_t* projections) const;
  double CADRimDistance(int face, Point query, double limit) const;
  double CADFaceNormalSign(int cad_face) const override;
  bool CADProjectOnFace(Point query, int cad_face, Point& out_p, double& out_u, double& out_v, double& out_dist,
                        Point* out_normal, bool& out_in_trim) const override;
  bool CADEvaluateFace(int cad_face, double u, double v, Point& out_p, Point* out_normal,
                       bool& out_in_trim) const override;
  bool CADFacePeriodicity(int cad_face, bool& u_periodic, double& u_period, bool& v_periodic,
                          double& v_period) const override;
  bool CADVertexUV(Id vertex_id, int cad_face, double& out_u, double& out_v) const override;
  size_t SkinEdits() const;
  /*! Sizes of the pending rows the next Exchange sends: points, removals, traces, erased traces (observation only). */
  std::array<size_t, 4> PendingCounts() const;
  size_t ResidentBytes() const;
  size_t PeakBytes() const;
  void SetCallerBytes(size_t);
  size_t Splits() const;
  size_t Removals() const;
  void Exchange(World&, MemoryBudget&, size_t caller);
  void CheckSeam(const SurfaceEdits&) const;
  const SU2Native3D::BoundaryParameterState& State() const;
  SurfaceEdits GatherEdits(const std::vector<SurfaceFace>&) const;

 private:
  struct Impl;
  class PatchScope;
  std::unique_ptr<Impl> impl_;
};

/*! Gather the endpoint stars of obstructed chords without collecting the entire coarse wall. */
bool FocusCADChords(World& world, Owned& owned, MemoryBudget& budget, const std::vector<SurfaceEdge>& border,
                    ShiftStats& stats, bool report);

/*! Gather the stars of bad wall diagonals on a common worker. All ranks return the same decision. */
bool FocusCADPatches(World& world, Owned& owned, MemoryBudget& budget, SurfaceGeometry& geometry, ShiftStats& stats,
                     bool report);

size_t SurfaceAtlasIntegerBits();
SurfaceStateResult BuildSurfaceState(const StateSurfaceGeometry&, const SurfaceEdits&, size_t ceiling, size_t caller,
                                     bool report = true);
// skin_edits_reduced: the rank-agreed patch step ran (ZR1), so face-only skin edits also ask for a rebuild.
SurfaceStateResult BuildSurfaceState(World&, const Owned&, const StateSurfaceGeometry&, MemoryBudget&, size_t caller,
                                     bool report = true, bool skin_edits_reduced = false);
}  // namespace SU2NativeLocal3D
