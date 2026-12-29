/*!
 * \file CNativeLocalCore3DSurfaceFlips.inc
 * \brief SURF1A: the surface flip sweep of the closure pass (design SURF1 rev 1, section 3, rung B; the rungs A and C
 *        of the design are not part of this item). Included at the end of CNativeLocalCore3DSurface.cpp inside
 *        namespace SU2NativeLocal3D; it uses that file's local helpers (Sorted, Has, Ids, FaceEdges, ReportClock,
 *        Candidate, EdgeSet, EdgeUses, SurfaceLengthLimit).
 *
 *        Near the wing leading edge and the tip some surface edges stay long after the surface stage. Their end points
 *        are unresolved, and every volume operator of the closure pass stops at an unresolved point. The sweep removes
 *        such an edge e = a-b by the 2-2 flip of the surface: the two surface faces a-b-c and a-b-d become a-c-d and
 *        b-c-d, and the cells around e (its open ring c = r0 .. rn = d) are refilled by a fan triangulation of the rim
 *        polygon joined to a and to b. A flip adds no point. It is accepted only when every test holds:
 *        - the ring of e has at most SurfaceFlipRingLimit cells (its fan fits the patch replacement bound); the ring
 *          gather stops at that limit, before any rim is built;
 *        - e is no feature or frozen seam edge, its ring is local and its ends are local (quality swaps also admit one shared end on an exact planar quad);
 *        - progress: L(c-d) < L(e), so the multiset of long surface edge lengths falls (termination);
 *        - c-d and the fan diagonals do not exist yet; every kept physical face of the ring keeps its orientation
 *          (the fan cell lies on the same side of it); Prepare with the new physical faces and exact positive signs;
 *        - altitude: the new faces are not thinner than the rule-2 resolution, or (if an old face was thinner) thicker
 *          than the thinner old face;
 *        - far: the largest sampled distance over the face limit of the new faces is at most max(1, that of the old);
 *        - entity: both new faces lie on their surface entity;
 *        - no new bad cell: the fan has no more cells below BadMargin than the ring it replaces;
 *        - no contact: the screen of the patch rung (Mesh::FreshCellsTouch) finds no fresh cell that meets another
 *          fresh cell, a kept local cell or a remote physical-face owner;
 *        - with a remote set (more than one rank), no flip of another rank can meet this one (SURF1A plan 2.2a, rev 8):
 *          the wedge (a, b, c, d) between the old and the new skin keeps a drift of at most D from the skin of the pass
 *          start (`height`), and its box grown by D meets no remote physical face (`remote_gap`). D is agreed before
 *          the sweep, the same value on every rank: the largest marker tolerance G of the run, or, when larger, the
 *          largest wedge height of a long surface edge of the pass start on any rank (one MAX over the ranks). So every
 *          first flip passes `height`; a chained flip (a parent face made by an earlier flip) passes while its
 *          accumulated drift stays at most D.
 *        The order follows rule 1 of SurfaceLength: the longest surface edge first, an edge that is not the longest
 *        side of a parent face waits for the next sweep. Each edge is decided once per call. After the sweep, if a
 *        flip was made, the unresolved marks are recomputed (MarkUnresolved). The sweep returns the live cells that its
 *        flips made; on several ranks the worker sends them to the other ranks' remote sets before any later edit of
 *        the pass (plan 2.2b, Mesh::SurfaceFlipStage), so the patch screens of the pass read the flipped geometry.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

namespace {
// The names of SurfaceFlipRefusal in the row NATIVE3D_LOCAL_SURF1, in the order of the enum.
constexpr const char* SurfaceFlipRefusalNames[] = {
    "none",     "seed",    "oversize", "border",   "end_border", "ineligible", "feature", "degenerate", "progress",
    "new_border", "exists", "polygon", "memory", "flat", "diagonal", "physical", "invalid", "topology", "inexact",
    "entity", "samples", "thin", "far", "bad", "contact", "height", "remote_gap", "orientation"};
static_assert(sizeof(SurfaceFlipRefusalNames) / sizeof(SurfaceFlipRefusalNames[0]) == SurfaceFlipRefusalCount,
              "SURF1A: one name per flip refusal");

/*! The largest ring of a flipped edge: an open ring of m cells has a rim of m + 1 points and a fan of 2 (m - 1) cells,
 *  which must fit the patch replacement bound PatchMaximumCells. */
constexpr size_t SurfaceFlipRingLimit = PatchMaximumCells / 2 + 1;

/*! The most flip cells that one sweep records for the exchange (plan 2.4). The record (one slot) and the exported cell
 *  live together inside the part of the admitted patch reserve that a patch scope does not use (the reserve is unused
 *  until the patch step); a flip that would pass it is refused `memory`. */
size_t SurfaceFlipExportLimit() {
  const auto spare = Mesh::PatchReserveBytes() - Mesh::PatchScopeBytes();
  return spare / (sizeof(Slot) + sizeof(SU2Native3D::Cell));
}

/*! The distance between the segments p1-q1 and p2-q2 (closest points, Ericson 5.1.9). */
double SegmentDistance(Point p1, Point q1, Point p2, Point q2) {
  using Vector = std::array<double, 3>;
  const auto minus = [](Point u, Point v) { return Vector{u.x - v.x, u.y - v.y, u.z - v.z}; };
  const auto dot = [](const Vector& u, const Vector& v) { return u[0] * v[0] + u[1] * v[1] + u[2] * v[2]; };
  const auto clamp = [](double value) { return std::min(1.0, std::max(0.0, value)); };
  const auto d1 = minus(q1, p1), d2 = minus(q2, p2), r = minus(p1, p2);
  const double a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r);
  double s = 0, t = 0;
  if (a <= 0 && e <= 0) {
    // both segments are points
  } else if (a <= 0) {
    t = clamp(f / e);
  } else {
    const double c = dot(d1, r);
    if (e <= 0) {
      s = clamp(-c / a);
    } else {
      const double b = dot(d1, d2), denominator = a * e - b * b;
      s = denominator > 0 ? clamp((b * f - c * e) / denominator) : 0;
      t = (b * s + f) / e;
      if (t < 0) {
        t = 0;
        s = clamp(-c / a);
      } else if (t > 1) {
        t = 1;
        s = clamp((b - c) / a);
      }
    }
  }
  Vector gap{};
  for (unsigned i = 0; i < 3; ++i) gap[i] = r[i] + s * d1[i] - t * d2[i];
  return std::sqrt(dot(gap, gap));
}

/*! The wedge height of the flip of the surface edge a-b to c-d: the distance between the two segments, each given by
 *  its point ids in increasing order, so the dry bound of the stage and the trial compute the same double (plan 2.2a,
 *  rev 8). Every point of the wedge (a, b, c, d) lies within it of the two faces a-b-c and a-b-d. */
double WedgeHeight(const std::vector<PointRow>& points, Edge edge, Slot c, Slot d) {
  const auto ordered = [&points](Slot x, Slot y) {
    return points[x].node.id < points[y].node.id ? std::make_pair(x, y) : std::make_pair(y, x);
  };
  const auto [a, b] = ordered(edge[0], edge[1]);
  const auto [p, q] = ordered(c, d);
  return SegmentDistance(points[a].node.p, points[b].node.p, points[p].node.p, points[q].node.p);
}

/*! True when the oriented triangle y is a rotation of x (the same vertices in the same cyclic order). */
bool SameRotation(const Face& x, const Face& y) {
  for (unsigned shift = 0; shift < 3; ++shift)
    if (y[0] == x[shift] && y[1] == x[(shift + 1) % 3] && y[2] == x[(shift + 2) % 3]) return true;
  return false;
}

/*! The point of a face that is not an end of the edge (NoSlot when the face does not hold the edge). */
Slot ThirdPoint(const Face& face, Edge edge) {
  for (const auto vertex : face)
    if (vertex != edge[0] && vertex != edge[1]) return vertex;
  return NoSlot;
}

/*! 2D anisotropic metric quality Q_M in [0, 1] of a surface triangle (1 = metric-equilateral). */
double SurfaceTriangleMetricQuality(const std::vector<PointRow>& points, const Face& face) {
  const auto& p0 = points[face[0]].node.p;
  const auto& p1 = points[face[1]].node.p;
  const auto& p2 = points[face[2]].node.p;
  const auto& t0 = points[face[0]].tensor;
  const auto& t1 = points[face[1]].tensor;
  const auto& t2 = points[face[2]].tensor;
  const double mxx = (t0.xx + t1.xx + t2.xx) / 3.0;
  const double mxy = (t0.xy + t1.xy + t2.xy) / 3.0;
  const double mxz = (t0.xz + t1.xz + t2.xz) / 3.0;
  const double myy = (t0.yy + t1.yy + t2.yy) / 3.0;
  const double myz = (t0.yz + t1.yz + t2.yz) / 3.0;
  const double mzz = (t0.zz + t1.zz + t2.zz) / 3.0;
  const auto quad = [&](double ax, double ay, double az, double bx, double by, double bz) {
    return ax * (mxx * bx + mxy * by + mxz * bz) + ay * (mxy * bx + myy * by + myz * bz) +
           az * (mxz * bx + myz * by + mzz * bz);
  };
  const double ux = p1.x - p0.x, uy = p1.y - p0.y, uz = p1.z - p0.z;
  const double vx = p2.x - p0.x, vy = p2.y - p0.y, vz = p2.z - p0.z;
  const double wx = p2.x - p1.x, wy = p2.y - p1.y, wz = p2.z - p1.z;
  const double g11 = quad(ux, uy, uz, ux, uy, uz);
  const double g12 = quad(ux, uy, uz, vx, vy, vz);
  const double g22 = quad(vx, vy, vz, vx, vy, vz);
  const double lw2 = quad(wx, wy, wz, wx, wy, wz);
  const double denom = g11 + g22 + lw2;
  if (!(denom > 0.0)) return 0.0;
  const double det = std::max(0.0, g11 * g22 - g12 * g12);
  constexpr double kTwoSqrt3 = 3.4641016151377544;
  return std::min(1.0, kTwoSqrt3 * std::sqrt(det) / denom);
}

/*! Minimum interior angle cosine of a 3D triangle (smaller = more obtuse; cos(150 deg) = -0.866). */
double SurfaceTriangleMinCos(const std::vector<PointRow>& points, const Face& face) {
  const Point p[3] = {points[face[0]].node.p, points[face[1]].node.p, points[face[2]].node.p};
  double min_cos = 1.0;
  for (unsigned k = 0; k < 3; ++k) {
    const auto& a = p[k];
    const auto& b = p[(k + 1) % 3];
    const auto& c = p[(k + 2) % 3];
    const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
    const double vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    const double lu = std::sqrt(ux * ux + uy * uy + uz * uz);
    const double lv = std::sqrt(vx * vx + vy * vy + vz * vz);
    if (!(lu > 0.0 && lv > 0.0)) return -1.0;
    const double cs = std::max(-1.0, std::min(1.0, (ux * vx + uy * vy + uz * vz) / (lu * lv)));
    min_cos = std::min(min_cos, cs);
  }
  return min_cos;
}

/*! True when face traverses edge[0] -> edge[1] in its cyclic CCW order. */
bool FaceHasDirectedEdge(const Face& face, Edge edge) {
  for (unsigned k = 0; k < 3; ++k)
    if (face[k] == edge[0] && face[(k + 1) % 3] == edge[1]) return true;
  return false;
}

/*! Evaluates whether flipping interior surface diagonal (a,b) -> (c,d) between oriented faces f0, f1 is convex in the
 *  local tangent plane and strictly improves 2D anisotropic metric quality or relieves an obtuse (>145 deg) angle. */
bool SurfaceQuadQualityImproves(const std::vector<PointRow>& points, const Face& f0, const Face& f1, Edge edge, Slot c,
                                Slot d, double* score_out = nullptr) {
  const auto cross_vec = [&](const Face& f) {
    const auto& p0 = points[f[0]].node.p;
    const auto& p1 = points[f[1]].node.p;
    const auto& p2 = points[f[2]].node.p;
    const double ux = p1.x - p0.x, uy = p1.y - p0.y, uz = p1.z - p0.z;
    const double vx = p2.x - p0.x, vy = p2.y - p0.y, vz = p2.z - p0.z;
    return std::array<double, 3>{uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
  };
  const auto dot3 = [](const std::array<double, 3>& u, const std::array<double, 3>& v) {
    return u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
  };
  const auto unit3 = [&](const std::array<double, 3>& u, std::array<double, 3>& out) {
    const double n = std::sqrt(dot3(u, u));
    if (!(n > 0.0)) return false;
    out = {u[0] / n, u[1] / n, u[2] / n};
    return true;
  };
  std::array<double, 3> u0{}, u1{};
  if (!unit3(cross_vec(f0), u0) || !unit3(cross_vec(f1), u1)) return false;
  // Do not flip across sharp creases (> ~78 deg dihedral).
  if (!(dot3(u0, u1) > 0.2)) return false;
  const std::array<double, 3> navg{u0[0] + u1[0], u0[1] + u1[1], u0[2] + u1[2]};

  // Identify oriented CCW quad a -> d_ccw -> b -> c_ccw -> a so flipped faces (a, d_ccw, c_ccw) & (b, c_ccw, d_ccw)
  // have outward normals matching navg iff the quad is strictly convex in the tangent plane.
  Slot c_ccw = c, d_ccw = d;
  if (FaceHasDirectedEdge(f1, edge)) std::swap(c_ccw, d_ccw);
  const Face t0{edge[0], d_ccw, c_ccw};
  const Face t1{edge[1], c_ccw, d_ccw};
  const auto nt0 = cross_vec(t0);
  const auto nt1 = cross_vec(t1);
  if (!(dot3(nt0, navg) > 0.0 && dot3(nt1, navg) > 0.0)) return false;
  std::array<double, 3> ut0{}, ut1{};
  if (!unit3(nt0, ut0) || !unit3(nt1, ut1)) return false;
  if (!(dot3(ut0, ut1) > 0.2)) return false;

  const double q_old = std::min(SurfaceTriangleMetricQuality(points, f0), SurfaceTriangleMetricQuality(points, f1));
  const double q_new = std::min(SurfaceTriangleMetricQuality(points, t0), SurfaceTriangleMetricQuality(points, t1));
  const double cos_old = std::min(SurfaceTriangleMinCos(points, f0), SurfaceTriangleMinCos(points, f1));
  const double cos_new = std::min(SurfaceTriangleMinCos(points, t0), SurfaceTriangleMinCos(points, t1));

  constexpr double kCos145 = -0.8191520442889918;
  constexpr double kCos150 = -0.8660254037844386;
  const bool obtuse_relief = (cos_old < kCos145) && (cos_new > cos_old + 0.02) && (q_new >= q_old * 0.90);
  const bool metric_gain = (q_new > q_old * 1.05 + 1e-4) && (cos_new >= std::min(cos_old, kCos150));
  if (!obtuse_relief && !metric_gain) return false;
  if (score_out) *score_out = obtuse_relief ? (-10.0 + cos_old) : -(q_new - q_old);
  return true;
}

/*! Runs one geometry query of a flip trial with the exception classes of the patch step (CandidateCall in
 *  CNativeLocalCore3DPatch.cpp): an admission, work or deadline denial (std::length_error), an allocation failure and
 *  an exact std::logic_error end the pass; any other exception refuses this flip only (false). */
template <class Query>
bool FlipGeometryQuery(Query&& query) {
  try {
    query();
    return true;
  } catch (const std::bad_alloc&) {
    throw;
  } catch (const std::length_error&) {
    throw;
  } catch (const std::exception& error) {
    if (typeid(error) == typeid(std::logic_error)) throw;
    return false;
  }
}
}  // namespace

void PrintSurfaceFlipFields(std::ostream& out, const SurfaceFlipCounters& row) {
  out << " sweeps=" << row.sweeps << " tried=" << row.tried << " flipped=" << row.flipped << " refused=" << row.refused
      << " unresolved_before=" << row.unresolved_before << " unresolved_after=" << row.unresolved_after
      << " long_before=" << row.long_before << " long_after=" << row.long_after << " cells_before=" << row.cells_before
      << " cells_after=" << row.cells_after << " exchange=" << row.exchange << " exchange_sent=" << row.exchange_sent
      << " exchange_rows=" << row.exchange_rows << " exchange_contacts=" << row.exchange_contacts
      << " bound=" << row.bound << " wedge=" << row.wedge << " drift_max=" << row.drift_max
      << " orientation_fans=" << row.orientation_fans << " seconds=" << row.seconds << " refusals=";
  bool first = true;
  for (size_t k = 1; k < SurfaceFlipRefusalCount; ++k) {
    if (!row.refusals[k]) continue;
    out << (first ? "" : ",") << SurfaceFlipRefusalNames[k] << ':' << row.refusals[k];
    first = false;
  }
  if (first) out << '-';
}

/*! The surface flip sweep of one closure pass on one rank (a friend of Mesh). Rank-local: no collective. */
class SurfaceFlipSweep {
 public:
  /*! `wedge_bound`: the agreed largest wedge height of the pass start (Mesh::SurfaceFlipStage; 0 without one). */
  SurfaceFlipSweep(Mesh& mesh, SurfaceGeometry& geometry, size_t cell_limit, PassStats& stats, RemoteSurface* remote,
                   double wedge_bound, bool quality_mode = false)
      : mesh_(mesh),
        geometry_(geometry),
        cell_limit_(cell_limit),
        stats_(stats),
        row_(stats.surface_flips),
        remote_(remote),
        report_(stats.report),
        resolution_(geometry.Limit()),
        gap_bound_(std::max(GapBound(geometry), wedge_bound)),
        export_limit_((remote && !quality_mode) ? SurfaceFlipExportLimit() : SIZE_MAX),
        quality_mode_(quality_mode) {}

  /*! Runs the sweep; returns the live cells that the flips made (sorted by slot). */
  std::vector<SU2Native3D::Cell> Run();
  /*! Runs quality-driven 2D surface edge-swaps; returns number of flips committed. */
  size_t RunQuality();

 private:
  using FacePhysical = std::vector<std::pair<Face, FacetBinding>>;
  /*! A physical face that the fan must hold: its binding and, for a kept face of the ring, its oriented old face. */
  struct WantedFace {
    FacetBinding binding;
    Face kept{};
    bool is_kept = false;
  };
  using FaceBindings = std::map<Face, WantedFace>;  // keyed by the sorted slots of a face

  /*! The ring of a long surface edge e = a-b with its two surface faces a-b-c and a-b-d. */
  struct Shell {
    Edge edge{};
    Mesh::Ring ring;
    std::vector<Mesh::PhysicalFace> parents;
    std::array<Face, 2> faces{};
    Slot c = NoSlot, d = NoSlot;
  };

  /*! A prepared flip, not committed: the fan cells, the replacement plan and its physical faces; with a remote set the
   *  drift of the new surface faces and the sorted parent faces that they replace. */
  struct Trial {
    SurfaceFlipRefusal refusal = SurfaceFlipRefusal::Seed;
    std::vector<Vertices> fresh;
    Mesh::Plan plan;
    FacePhysical physical;
    double drift = 0;
    Edge new_edge{NoSlot, NoSlot};
    std::array<Face, 2> replaced{}, created{};
    size_t orientation_fans = 0;  // print-only: fans skipped by the orientation test before the one that passed
  };

  /*! What the sweep does with a candidate now: defer it to the next sweep, try it, or refuse it as oversize. */
  enum class Readiness { Defer, Try, Oversize };

  /*! The surface measures that decide the altitude and far tests (rule-2 resolutions and face limits). */
  struct SurfaceMeasures {
    double old_altitude = 0, new_altitude = INFINITY, old_far = 0, new_far = 0;
    unsigned new_faces = 0;
  };

  // The sweep.
  std::vector<Candidate> Candidates(const EdgeSet& refused) const;
  std::vector<Candidate> QualityCandidates(const EdgeSet& refused, const EdgeSet& created) const;
  Readiness Ready(const Candidate& candidate, const EdgeSet& refused) const;
  Trial Try(Edge edge, Slot seed);
  void Install(const Trial& trial);
  // The tests of one flip, in their order.
  SurfaceFlipRefusal CheckShell(Edge edge, Slot seed, Shell& shell) const;
  std::vector<Slot> OpenRim(const Shell& shell) const;
  FaceBindings NewPhysicalFaces(const Shell& shell) const;
  SurfaceFlipRefusal PrepareFans(const Shell& shell, const std::vector<Slot>& rim, const FaceBindings& wanted,
                                 Trial& trial) const;
  SurfaceFlipRefusal PrepareFan(const Shell& shell, const std::vector<Slot>& rim, unsigned fan,
                                const FaceBindings& wanted, Trial& trial) const;
  SurfaceFlipRefusal CheckSurface(const Shell& shell, const Trial& trial);
  SurfaceFlipRefusal MeasureSurface(const Shell& shell, const Trial& trial, SurfaceMeasures& measures);
  bool Touches(const Shell& shell, const Trial& trial);
  SurfaceFlipRefusal CheckRemoteGap(const Shell& shell, Trial& trial) const;
  double Drift(const Face& face) const;
  static double GapBound(const SurfaceGeometry& geometry);
  // Measures.
  bool Bad(const Vertices& vertices) const;
  size_t BadCells(const std::vector<Slot>& cells) const;
  size_t BadCells(const Mesh::Plan& plan) const;
  double WorstMargin(const std::vector<Slot>& cells) const;
  double WorstMargin(const Mesh::Plan& plan) const;
  double Altitude(const Face& face) const;
  double Far(const Face& face, Id facet);
  SurfaceFace AsSurface(const Face& face, Id facet) const;
  bool Orient(Vertices& vertices) const;
  void Record(const std::vector<Slot>& slots);
  std::vector<SU2Native3D::Cell> MadeCells() const;
  // Print-only (report).
  size_t CountUnresolved() const;
  size_t CountLong() const;

  Mesh& mesh_;
  SurfaceGeometry& geometry_;
  const size_t cell_limit_;
  PassStats& stats_;
  SurfaceFlipCounters& row_;
  RemoteSurface* const remote_;
  const bool report_;
  const double resolution_;  // the rule-2 resolution, SurfaceGeometry::Limit()
  // The local contact index of the patch rung, built at the first contact screen of the sweep (with outward_collapses,
  // as the patch step builds it) and kept current by every flip.
  std::optional<LocalContactIndex> index_;
  // With a remote set: D (max(G, the agreed wedge bound), plan 2.2a rev 8), and the drift of each live physical face
  // made by this sweep (sorted slots; a face of the pass start has drift 0). At most one entry per live physical face.
  const double gap_bound_;
  std::map<Face, double> drift_;
  // With a remote set: the cell slots that the flips committed, sorted and unique (a slot of a replaced flip cell can
  // be reused by a later flip; Run keeps the live ones), at most export_limit_ of them.
  std::vector<Slot> made_;
  size_t export_limit_;
  bool quality_mode_ = false;
};

// ---- The sweep ---------------------------------------------------------------------------------------------------

std::vector<SU2Native3D::Cell> SurfaceFlipSweep::Run() {
  const double start = ReportClock(report_);
  if (report_) {
    if (remote_) row_.bound = gap_bound_;
    row_.cells_before = mesh_.live_cells_;
    row_.unresolved_before = CountUnresolved();
    row_.long_before = CountLong();
  }
  EdgeSet refused;  // the long edges that no flip resolved; each edge is decided once per call
  bool changed = false;
  for (unsigned sweep = 0; sweep < SurfaceLengthLimit; ++sweep) {
    ++mesh_.sweep_;
    const auto candidates = Candidates(refused);
    if (candidates.empty()) break;
    if (report_) ++row_.sweeps;
    size_t flipped = 0;
    for (const auto& candidate : candidates) {
      const auto readiness = Ready(candidate, refused);
      if (readiness == Readiness::Defer) continue;
      if (report_) ++row_.tried;
      Trial trial;
      if (readiness == Readiness::Oversize)
        trial.refusal = SurfaceFlipRefusal::Oversize;
      else
        trial = Try(candidate.use.edge, candidate.use.cell);
      if (trial.refusal == SurfaceFlipRefusal::None) {
        Install(trial);
        ++flipped;
        if (report_) {
          ++row_.flipped;
          row_.drift_max = std::max(row_.drift_max, trial.drift);
          row_.orientation_fans += trial.orientation_fans;
        }
        continue;
      }
      if (report_) ++row_.refusals[static_cast<size_t>(trial.refusal)];
      refused.insert(candidate.ids);
    }
    changed |= flipped > 0;
    if (!flipped) break;
  }
  if (changed) mesh_.MarkUnresolved();
  if (report_) {
    row_.refused = refused.size();
    row_.cells_after = mesh_.live_cells_;
    row_.unresolved_after = CountUnresolved();
    row_.long_after = CountLong();
    row_.seconds = ReportClock(true) - start;
  }
  return MadeCells();
}

void SurfaceFlipSweep::Record(const std::vector<Slot>& slots) {
  // Sorted insertion keeps one entry per slot, so the record never exceeds the export limit that Try checked.
  if (made_.capacity() < export_limit_) made_.reserve(export_limit_);
  for (const auto slot : slots) {
    const auto at = std::lower_bound(made_.begin(), made_.end(), slot);
    if (at == made_.end() || *at != slot) made_.insert(at, slot);
  }
}

std::vector<SU2Native3D::Cell> SurfaceFlipSweep::MadeCells() const {
  // The live cells among the committed slots (a slot of a replaced flip cell is dead or holds a later flip cell),
  // with the point rows of the core, for the remote sets of the other ranks (plan 2.2b).
  std::vector<SU2Native3D::Cell> cells;
  cells.reserve(made_.size());
  for (const auto slot : made_) {
    const auto& row = mesh_.cells_[slot];
    if (!row.live) continue;
    SU2Native3D::Cell cell;
    for (unsigned k = 0; k < 4; ++k) cell.v[k] = mesh_.points_[row.vertices[k]].node;
    cells.push_back(cell);
  }
  return cells;
}

std::vector<Candidate> SurfaceFlipSweep::Candidates(const EdgeSet& refused) const {
  // As SurfaceLength: every long edge of a physical face whose ring holds a physical face, the longest first.
  EdgeUses physical;
  for (const auto face : mesh_.PhysicalFaces())
    for (const auto edge : FaceEdges(OrientedFace(mesh_.cells_[face.cell].vertices, face.face)))
      physical.try_emplace(Ids(mesh_.points_, edge), EdgeUse{mesh_.ById(edge), face.cell});
  std::vector<Candidate> candidates;
  for (const auto& [ids, use] : physical) {
    if (refused.count(ids)) continue;
    const double length = mesh_.Length(use.edge);
    // The seed holds the physical face of the edge, so the bounded ring is marked as a surface ring from its seed.
    if (length > LongEdge && mesh_.EdgeRing(use.edge, use.cell, SurfaceFlipRingLimit).surface)
      candidates.push_back({use, ids, -length});
  }
  std::sort(candidates.begin(), candidates.end());
  return candidates;
}

SurfaceFlipSweep::Readiness SurfaceFlipSweep::Ready(const Candidate& candidate, const EdgeSet& refused) const {
  // A cell edited in this sweep defers the edge to the next sweep. Rule 1 (ChooseLengthEdge, the refused set as the
  // lock): an edge that is not the longest side of a parent face waits; a locked edge is still flipped, because a flip
  // cuts no face. Every ring gather is bounded: a ring of the edge or of a longer neighbour that reaches
  // SurfaceFlipRingLimit refuses the edge (oversize).
  const auto& [edge, seed] = candidate.use;
  const auto& cell = mesh_.cells_[seed];
  if (!cell.live || cell.stamp == mesh_.sweep_ || !Has(cell.vertices, edge[0]) || !Has(cell.vertices, edge[1]))
    return Readiness::Defer;
  const auto ring = mesh_.EdgeRing(edge, seed, SurfaceFlipRingLimit);
  if (ring.oversize) return Readiness::Oversize;
  const auto edited = [this](Slot c) { return mesh_.cells_[c].stamp == mesh_.sweep_; };
  if (std::any_of(ring.cells.begin(), ring.cells.end(), edited)) return Readiness::Defer;
  const EdgeSet none;
  bool truncated = false;
  const auto choice = mesh_.ChooseLengthEdge(edge, ring, refused, none, none, SurfaceFlipRingLimit, &truncated);
  if (truncated) return Readiness::Oversize;
  return choice == Mesh::LengthChoice::Wait ? Readiness::Defer : Readiness::Try;
}

SurfaceFlipSweep::Trial SurfaceFlipSweep::Try(Edge edge, Slot seed) {
  // The tests in their order; the first refusal ends the trial (nothing is committed here).
  Trial trial;
  Shell shell;
  trial.refusal = CheckShell(mesh_.ById(edge), seed, shell);
  if (trial.refusal != SurfaceFlipRefusal::None) return trial;
  const auto rim = OpenRim(shell);
  const bool spans = !rim.empty() && ((rim.front() == shell.c && rim.back() == shell.d) ||
                                      (rim.front() == shell.d && rim.back() == shell.c));
  if (!spans) {
    trial.refusal = SurfaceFlipRefusal::Polygon;
    return trial;
  }
  // The fan of an n-point rim has 2 (n - 2) cells: within the patch replacement bound (SurfaceFlipRingLimit) and the
  // pass cell limit.
  const size_t fresh = 2 * (rim.size() - 2);
  if (fresh > PatchMaximumCells || made_.size() + fresh > export_limit_ ||
      !mesh_.Fits(shell.ring.cells.size(), fresh, cell_limit_)) {
    trial.refusal = SurfaceFlipRefusal::Memory;
    return trial;
  }
  trial.refusal = PrepareFans(shell, rim, NewPhysicalFaces(shell), trial);
  if (trial.refusal == SurfaceFlipRefusal::None) trial.refusal = CheckSurface(shell, trial);
  if (trial.refusal == SurfaceFlipRefusal::None && BadCells(trial.plan) > BadCells(shell.ring.cells))
    trial.refusal = SurfaceFlipRefusal::Bad;
  if (trial.refusal == SurfaceFlipRefusal::None && quality_mode_) {
    const double worst_old = WorstMargin(shell.ring.cells);
    const double worst_new = WorstMargin(trial.plan);
    if (worst_new < std::min(worst_old * 0.95, BadMargin)) trial.refusal = SurfaceFlipRefusal::Bad;
  }
  if (trial.refusal == SurfaceFlipRefusal::None && Touches(shell, trial)) trial.refusal = SurfaceFlipRefusal::Contact;
  if (trial.refusal == SurfaceFlipRefusal::None && remote_) trial.refusal = CheckRemoteGap(shell, trial);
  if (trial.refusal == SurfaceFlipRefusal::None) trial.new_edge = {shell.c, shell.d};
  return trial;
}

void SurfaceFlipSweep::Install(const Trial& trial) {
  // The core commit path with the sweep stamp; the skin changed without a point edit, so the surface state of the
  // closure branch is rebuilt after the core (BuildSurfaceState with the patch step's skin-edit reduction).
  mesh_.RememberWorkPoints(trial.plan);
  const auto slots = mesh_.Commit(trial.plan, mesh_.sweep_);
  if (remote_ && !quality_mode_) Record(slots);
  geometry_.MarkSkinChanged();
  if (index_) index_->Committed(slots, stats_.surface, report_);
  if (remote_) {
    for (const auto& face : trial.replaced) drift_.erase(face);
    for (const auto& face : trial.created) drift_[face] = trial.drift;
  }
}

// ---- The tests of one flip ---------------------------------------------------------------------------------------

SurfaceFlipRefusal SurfaceFlipSweep::CheckShell(Edge edge, Slot seed, Shell& shell) const {
  // The topology of the flip: a local open ring with two surface faces, an edge free to move, a shorter new edge c-d
  // that does not exist yet.
  shell.edge = edge;
  shell.ring = mesh_.EdgeRing(edge, seed, SurfaceFlipRingLimit);
  if (shell.ring.cells.empty()) return SurfaceFlipRefusal::Seed;
  if (shell.ring.oversize) return SurfaceFlipRefusal::Oversize;
  if (shell.ring.border) return SurfaceFlipRefusal::Border;
  const bool shared = mesh_.points_[edge[0]].border || mesh_.points_[edge[1]].border;
  if (shared && (!quality_mode_ || (mesh_.points_[edge[0]].border && mesh_.points_[edge[1]].border)))
    return SurfaceFlipRefusal::EndBorder;
  shell.parents = mesh_.SurfaceParents(edge, shell.ring);
  if (shell.parents.size() != 2) return SurfaceFlipRefusal::Ineligible;
  const auto key = Ids(mesh_.points_, edge);
  if (geometry_.Feature(key) || geometry_.FrozenSeamEdge(key)) return SurfaceFlipRefusal::Feature;
  for (unsigned k = 0; k < 2; ++k)
    shell.faces[k] = OrientedFace(mesh_.cells_[shell.parents[k].cell].vertices, shell.parents[k].face);
  shell.c = ThirdPoint(shell.faces[0], edge);
  shell.d = ThirdPoint(shell.faces[1], edge);
  if (shell.c == NoSlot || shell.d == NoSlot || shell.c == shell.d) return SurfaceFlipRefusal::Degenerate;
  if (quality_mode_) {
    if (shared) {
      // The unshared endpoint owns a complete star. Prove that the two diagonals cross in one plane
      // so replacing the triangles cannot change the domain next to the frozen partition faces.
      const auto& parent = shell.parents[0];
      const auto apex = mesh_.cells_[parent.cell].vertices[parent.face];
      const auto point = [&](Slot v) { return mesh_.points_[v].node.p; };
      const auto separates = [&](Slot i, Slot j, Slot u, Slot v) {
        const auto first = SU2Native3D::Orientation(point(i), point(j), point(u), point(apex));
        const auto last = SU2Native3D::Orientation(point(i), point(j), point(v), point(apex));
        return (first < 0 && last > 0) || (first > 0 && last < 0);
      };
      if (SU2Native3D::Orientation(point(edge[0]), point(edge[1]), point(shell.c), point(shell.d)) != 0 ||
          !separates(edge[0], edge[1], shell.c, shell.d) || !separates(shell.c, shell.d, edge[0], edge[1]))
        return SurfaceFlipRefusal::EndBorder;
    }
    if (!SurfaceQuadQualityImproves(mesh_.points_, shell.faces[0], shell.faces[1], edge, shell.c, shell.d))
      return SurfaceFlipRefusal::Progress;
    // Aspect-ratio-invariant normal-fidelity guard for surface swaps on curved geometry:
    // prevent swaps from creating obtuse slivers that fold > 45 deg away from the local surface normal.
    auto unit_n = [&](Slot i0, Slot i1, Slot i2) -> std::array<double, 3> {
      const Point a = mesh_.points_[i0].node.p, b = mesh_.points_[i1].node.p, c = mesh_.points_[i2].node.p;
      const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
      const double vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
      const double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
      const double nl = std::sqrt(nx * nx + ny * ny + nz * nz);
      return (nl > 1e-30) ? std::array<double, 3>{nx / nl, ny / nl, nz / nl} : std::array<double, 3>{0.0, 0.0, 0.0};
    };
    const auto n0 = unit_n(shell.faces[0][0], shell.faces[0][1], shell.faces[0][2]);
    const auto n1 = unit_n(shell.faces[1][0], shell.faces[1][1], shell.faces[1][2]);
    double ax = n0[0] + n1[0], ay = n0[1] + n1[1], az = n0[2] + n1[2];
    const double al = std::sqrt(ax * ax + ay * ay + az * az);
    if (al > 1e-12) {
      ax /= al; ay /= al; az /= al;
      const auto m0 = unit_n(edge[0], shell.d, shell.c);
      const auto m1 = unit_n(edge[1], shell.c, shell.d);
      const double d0 = std::abs(m0[0] * ax + m0[1] * ay + m0[2] * az);
      const double d1 = std::abs(m1[0] * ax + m1[1] * ay + m1[2] * az);
      const double old_cos = n0[0] * n1[0] + n0[1] * n1[1] + n0[2] * n1[2];
      const double new_cos = std::abs(m0[0] * m1[0] + m0[1] * m1[1] + m0[2] * m1[2]);
      if (std::min(d0, d1) < 0.7071067811865475 || new_cos < std::min(old_cos, 0.7071067811865475))
        return SurfaceFlipRefusal::Progress;
    }
  } else {
    if (!(Mesh::Length(mesh_.points_[shell.c], mesh_.points_[shell.d]) < mesh_.Length(edge)))
      return SurfaceFlipRefusal::Progress;
  }
  const auto guard = mesh_.FlipEdgeRefusal(shell.c, shell.d, PatchMaximumCells);
  if (guard == Mesh::FlipNewEdge::Border) return SurfaceFlipRefusal::NewBorder;
  if (guard == Mesh::FlipNewEdge::Exists) return SurfaceFlipRefusal::Exists;
  return SurfaceFlipRefusal::None;
}

std::vector<Slot> SurfaceFlipSweep::OpenRim(const Shell& shell) const {
  // The rim r0 .. rn of the open ring: every ring cell is positive as (a, b, ri, ri+1). Empty when the ring cells are
  // not one open chain.
  const auto& edge = shell.edge;
  const auto& cells = shell.ring.cells;
  std::map<Slot, Slot> next;
  std::set<Slot> targets;
  for (const auto cell : cells) {
    const auto& vertices = mesh_.cells_[cell].vertices;
    Edge rim{NoSlot, NoSlot};
    unsigned n = 0;
    for (const auto p : vertices)
      if (p != edge[0] && p != edge[1] && n < 2) rim[n++] = p;
    if (n != 2) return {};
    if (!EvenOrder(vertices, {edge[0], edge[1], rim[0], rim[1]})) std::swap(rim[0], rim[1]);
    if (!next.emplace(rim[0], rim[1]).second || !targets.insert(rim[1]).second) return {};
  }
  Slot start = NoSlot;  // the only rim point that no cell reaches
  for (const auto& entry : next) {
    if (targets.count(entry.first)) continue;
    if (start != NoSlot) return {};
    start = entry.first;
  }
  if (start == NoSlot) return {};
  std::vector<Slot> rim{start};
  while (rim.size() <= cells.size()) {
    const auto found = next.find(rim.back());
    if (found == next.end()) break;
    rim.push_back(found->second);
  }
  return rim.size() == cells.size() + 1 ? rim : std::vector<Slot>{};
}

SurfaceFlipSweep::FaceBindings SurfaceFlipSweep::NewPhysicalFaces(const Shell& shell) const {
  // The physical faces after the flip: a-c-d takes the binding of a-b-c, b-c-d that of a-b-d (as the QC1 flip rung);
  // every other physical face of the ring keeps its own.
  FaceBindings wanted;
  for (const auto cell : shell.ring.cells) {
    const auto bindings = mesh_.Bindings(cell);
    for (unsigned k = 0; k < 4; ++k)
      if (mesh_.cells_[cell].neighbors[k] == Physical) {
        const auto face = OrientedFace(mesh_.cells_[cell].vertices, k);
        wanted[Sorted(face)] = WantedFace{bindings[k], face, true};
      }
  }
  wanted.erase(Sorted(shell.faces[0]));
  wanted.erase(Sorted(shell.faces[1]));
  for (unsigned k = 0; k < 2; ++k) {
    const auto binding = mesh_.Bindings(shell.parents[k].cell)[shell.parents[k].face];
    wanted[Sorted(Face{shell.edge[k], shell.c, shell.d})] = WantedFace{binding, Face{}, false};
  }
  return wanted;
}

SurfaceFlipRefusal SurfaceFlipSweep::PrepareFans(const Shell& shell, const std::vector<Slot>& rim,
                                                const FaceBindings& wanted, Trial& trial) const {
  // The fans from the first SurfaceFlipFans rim points; the first fan that passes Prepare and the exact signs is the
  // trial. The refusal is that of the last fan that was not flat.
  auto refusal = SurfaceFlipRefusal::Flat;
  for (unsigned fan = 0; fan < std::min<size_t>(SurfaceFlipFans, rim.size()); ++fan) {
    const auto result = PrepareFan(shell, rim, fan, wanted, trial);
    if (result == SurfaceFlipRefusal::None) return result;
    if (result != SurfaceFlipRefusal::Flat) refusal = result;
    trial.orientation_fans += result == SurfaceFlipRefusal::Orientation;  // print-only (rev 8)
  }
  return refusal;
}

SurfaceFlipRefusal SurfaceFlipSweep::PrepareFan(const Shell& shell, const std::vector<Slot>& rim, unsigned fan,
                                                const FaceBindings& wanted, Trial& trial) const {
  // The rim, closed by the new edge c-d, is a polygon; its fan from rim[fan] has the triangles (rim[fan], rim[fan+i],
  // rim[fan+i+1]), each joined to both ends of e.
  const size_t n = rim.size();
  std::vector<Vertices> fresh;
  for (size_t i = 1; i + 1 < n; ++i)
    for (const Slot apex : shell.edge) {
      Vertices cell{apex, rim[fan], rim[(fan + i) % n], rim[(fan + i + 1) % n]};
      if (!Orient(cell)) return SurfaceFlipRefusal::Flat;
      fresh.push_back(cell);
    }
  // The fan's interior diagonals (rim chords that are not polygon sides) must not exist yet.
  for (size_t j = 2; j + 1 < n; ++j)
    if (mesh_.FlipEdgeRefusal(rim[fan], rim[(fan + j) % n], PatchMaximumCells) != Mesh::FlipNewEdge::Free)
      return SurfaceFlipRefusal::Diagonal;
  // Every wanted physical face must be a face of the fan, and a kept face must keep its orientation: the fan cell
  // that holds it lies on the side of the old ring cell (rev 4; else the fan would turn the skin inside out).
  FacePhysical physical;
  auto remaining = wanted;
  for (const auto& cell : fresh)
    for (unsigned k = 0; k < 4; ++k) {
      const auto face = OrientedFace(cell, k);
      const auto found = remaining.find(Sorted(face));
      if (found == remaining.end()) continue;
      if (found->second.is_kept && !SameRotation(found->second.kept, face)) return SurfaceFlipRefusal::Orientation;
      physical.push_back({face, found->second.binding});
      remaining.erase(found);
    }
  if (!remaining.empty()) return SurfaceFlipRefusal::Physical;
  auto plan = mesh_.Prepare(shell.ring.cells, fresh, {}, &physical);
  if (!plan.Accepted())
    return plan.refusal == Refusal::Validity ? SurfaceFlipRefusal::Invalid : SurfaceFlipRefusal::Topology;
  if (!mesh_.ExactlyPositive(plan)) return SurfaceFlipRefusal::Inexact;
  trial.fresh = std::move(fresh);
  trial.plan = std::move(plan);
  trial.physical = std::move(physical);
  return SurfaceFlipRefusal::None;
}

SurfaceFlipRefusal SurfaceFlipSweep::CheckSurface(const Shell& shell, const Trial& trial) {
  // The geometry of the two new surface faces against the two old ones: entity, altitude and far rules.
  SurfaceMeasures measures;
  auto refusal = SurfaceFlipRefusal::None;
  if (!FlipGeometryQuery([&] { refusal = MeasureSurface(shell, trial, measures); })) return SurfaceFlipRefusal::Samples;
  if (refusal != SurfaceFlipRefusal::None) return refusal;
  if (measures.new_faces != 2) return SurfaceFlipRefusal::Physical;
  const bool thick = measures.new_altitude >= 1 ||
                     (measures.old_altitude < 1 && measures.new_altitude > measures.old_altitude);
  if (!thick) return SurfaceFlipRefusal::Thin;
  if (!(measures.new_far <= std::max(1.0, measures.old_far))) return SurfaceFlipRefusal::Far;
  return SurfaceFlipRefusal::None;
}

SurfaceFlipRefusal SurfaceFlipSweep::MeasureSurface(const Shell& shell, const Trial& trial, SurfaceMeasures& measures) {
  measures.old_altitude = std::min(Altitude(shell.faces[0]), Altitude(shell.faces[1]));
  for (const auto& [face, binding] : trial.physical) {
    if (!Has(face, shell.c) || !Has(face, shell.d)) continue;  // a kept physical face of the ring
    ++measures.new_faces;
    measures.new_altitude = std::min(measures.new_altitude, Altitude(face));
    if (!geometry_.OnEntityFace(AsSurface(face, binding.facet))) return SurfaceFlipRefusal::Entity;
    measures.new_far = std::max(measures.new_far, Far(face, binding.facet));
  }
  for (unsigned k = 0; k < 2; ++k)
    measures.old_far = std::max(measures.old_far, Far(shell.faces[k], mesh_.SurfaceFaceAt(shell.parents[k]).facet));
  return SurfaceFlipRefusal::None;
}

bool SurfaceFlipSweep::Touches(const Shell& shell, const Trial& trial) {
  // The contact screen of the patch rung, against the kept local cells and the remote physical-face owners.
  if (mesh_.options_.outward_collapses && !index_)
    index_.emplace(mesh_, ContactFreshLimit, report_ ? &stats_.surface : nullptr);
  return mesh_.FreshCellsTouch(trial.fresh, shell.ring.cells, index_ ? &*index_ : nullptr, remote_, stats_.surface,
                               report_);
}

SurfaceFlipRefusal SurfaceFlipSweep::CheckRemoteGap(const Shell& shell, Trial& trial) const {
  // Plan 2.2a (rev 8). Every point of the wedge (a, b, c, d) lies within WedgeHeight of the parent faces, and every
  // point of a parent face within its drift of the skin of the pass start, so the wedge keeps the drift below. A flip
  // of another rank whose wedge meets this one would then lie within D of a physical face of this rank's pass-start
  // skin, which its own remote set holds: its box test, grown by the same D, refuses it. This rank's test is the same
  // for the other side. D is one value on every rank and at least every first wedge (Mesh::SurfaceFlipWedge).
  const auto& [a, b] = shell.edge;
  trial.drift = WedgeHeight(mesh_.points_, shell.edge, shell.c, shell.d) +
                std::max(Drift(Sorted(shell.faces[0])), Drift(Sorted(shell.faces[1])));
  if (!(trial.drift <= gap_bound_)) return SurfaceFlipRefusal::Height;
  ContactBox box{INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
  for (const Slot slot : {a, b, shell.c, shell.d}) {
    const auto& p = mesh_.points_[slot].node.p;
    const std::array<double, 3> xyz{p.x, p.y, p.z};
    for (unsigned i = 0; i < 3; ++i) {
      box[i] = std::min(box[i], xyz[i]);
      box[i + 3] = std::max(box[i + 3], xyz[i]);
    }
  }
  // The growth covers the rounding of the drift (relative 1e-9 above the bound).
  const double grow = gap_bound_ * (1 + 1e-9);
  for (unsigned i = 0; i < 3; ++i) {
    box[i] = std::nextafter(box[i] - grow, -INFINITY);
    box[i + 3] = std::nextafter(box[i + 3] + grow, INFINITY);
  }
  if (remote_->Near(box)) return SurfaceFlipRefusal::RemoteGap;
  trial.replaced = {Sorted(shell.faces[0]), Sorted(shell.faces[1])};
  trial.created = {Sorted(Face{a, shell.c, shell.d}), Sorted(Face{b, shell.c, shell.d})};
  return SurfaceFlipRefusal::None;
}

double SurfaceFlipSweep::Drift(const Face& face) const {
  const auto found = drift_.find(face);
  return found == drift_.end() ? 0 : found->second;
}

double SurfaceFlipSweep::GapBound(const SurfaceGeometry& geometry) {
  // The largest marker tolerance of the run (the scalar tolerance without a marker list): every rank has the same.
  const auto* table = SU2Native3D::active_marker_tolerance;
  return table ? table->Loosest() : geometry.Tolerance();
}

// ---- Measures ----------------------------------------------------------------------------------------------------

bool SurfaceFlipSweep::Bad(const Vertices& vertices) const {
  // Below BadMargin, as the bad-cell census of the pass; an unrepresentable metric shape counts as bad.
  try {
    return !(mesh_.Margin(vertices) >= BadMargin);
  } catch (const std::runtime_error&) {
    return true;
  }
}

size_t SurfaceFlipSweep::BadCells(const std::vector<Slot>& cells) const {
  return std::count_if(cells.begin(), cells.end(), [this](Slot cell) { return Bad(mesh_.cells_[cell].vertices); });
}

size_t SurfaceFlipSweep::BadCells(const Mesh::Plan& plan) const {
  return std::count_if(plan.fresh.begin(), plan.fresh.end(), [this](const auto& cell) { return Bad(cell.vertices); });
}

double SurfaceFlipSweep::WorstMargin(const std::vector<Slot>& cells) const {
  double worst = INFINITY;
  for (const auto cell : cells) {
    try {
      worst = std::min(worst, mesh_.Margin(mesh_.cells_[cell].vertices));
    } catch (const std::runtime_error&) {
      return 0.0;
    }
  }
  return worst;
}

double SurfaceFlipSweep::WorstMargin(const Mesh::Plan& plan) const {
  double worst = INFINITY;
  for (const auto& cell : plan.fresh) {
    try {
      worst = std::min(worst, mesh_.Margin(cell.vertices));
    } catch (const std::runtime_error&) {
      return 0.0;
    }
  }
  return worst;
}

std::vector<Candidate> SurfaceFlipSweep::QualityCandidates(const EdgeSet& refused, const EdgeSet& created) const {
  struct PairInfo {
    Edge edge{};
    Slot seed = NoSlot;
    Face faces[2]{};
    unsigned count = 0;
  };
  std::map<SurfaceEdge, PairInfo> map;
  for (const auto face : mesh_.PhysicalFaces()) {
    const auto f = OrientedFace(mesh_.cells_[face.cell].vertices, face.face);
    for (const auto edge : FaceEdges(f)) {
      const auto ids = Ids(mesh_.points_, edge);
      if (refused.count(ids) || created.count(ids)) continue;
      if (mesh_.points_[edge[0]].border && mesh_.points_[edge[1]].border) continue;
      if (geometry_.Feature(ids) || geometry_.FrozenSeamEdge(ids)) continue;
      auto& info = map[ids];
      if (info.count == 0) {
        info.edge = mesh_.ById(edge);
        info.seed = face.cell;
        info.faces[0] = f;
        info.count = 1;
      } else if (info.count == 1) {
        info.faces[1] = f;
        info.count = 2;
      } else {
        info.count = 3;
      }
    }
  }
  std::vector<Candidate> candidates;
  for (const auto& [ids, info] : map) {
    if (info.count != 2) continue;
    const Slot c = ThirdPoint(info.faces[0], info.edge);
    const Slot d = ThirdPoint(info.faces[1], info.edge);
    if (c == NoSlot || d == NoSlot || c == d) continue;
    double score = 0.0;
    if (!SurfaceQuadQualityImproves(mesh_.points_, info.faces[0], info.faces[1], info.edge, c, d, &score)) continue;
    candidates.push_back({EdgeUse{info.edge, info.seed}, ids, score});
  }
  std::sort(candidates.begin(), candidates.end());
  return candidates;
}

size_t SurfaceFlipSweep::RunQuality() {
  constexpr unsigned kQualitySweeps = 4;
  EdgeSet refused;
  EdgeSet created;
  size_t total_flipped = 0;
  for (unsigned sweep = 0; sweep < kQualitySweeps; ++sweep) {
    ++mesh_.sweep_;
    const auto candidates = QualityCandidates(refused, created);
    if (candidates.empty()) break;
    size_t flipped = 0;
    for (const auto& candidate : candidates) {
      const auto& [edge, seed] = candidate.use;
      const auto& cell = mesh_.cells_[seed];
      if (!cell.live || cell.stamp == mesh_.sweep_ || !Has(cell.vertices, edge[0]) || !Has(cell.vertices, edge[1]))
        continue;
      const auto ring = mesh_.EdgeRing(edge, seed, SurfaceFlipRingLimit);
      if (ring.oversize) {
        refused.insert(candidate.ids);
        continue;
      }
      const auto edited = [this](Slot c) { return mesh_.cells_[c].stamp == mesh_.sweep_; };
      if (std::any_of(ring.cells.begin(), ring.cells.end(), edited)) continue;
      Trial trial = Try(edge, seed);
      if (trial.refusal == SurfaceFlipRefusal::None) {
        Install(trial);
        if (trial.new_edge[0] != NoSlot && trial.new_edge[1] != NoSlot)
          created.insert(Ids(mesh_.points_, trial.new_edge));
        ++flipped;
        ++total_flipped;
      } else {
        refused.insert(candidate.ids);
      }
    }
    if (!flipped) break;
  }
  if (total_flipped > 0) mesh_.MarkUnresolved();
  return total_flipped;
}

double SurfaceFlipSweep::Altitude(const Face& face) const {
  // The smallest altitude of the face in units of the rule-2 resolution.
  const auto& p = mesh_.points_;
  return Mesh::SmallestAltitude(p[face[0]].node.p, p[face[1]].node.p, p[face[2]].node.p) / resolution_;
}

double SurfaceFlipSweep::Far(const Face& face, Id facet) {
  // The largest sampled distance of the face (centroid and edge midpoints) over its face limit.
  const auto surface = AsSurface(face, facet);
  const auto samples = geometry_.Samples(surface);
  const double base_allowed = geometry_.Limit(surface);
  const double geom_angle = mesh_.options_.surface_geom_angle_deg;
  if (geom_angle <= 0.0) {
    double worst = 0;
    for (const double distance : samples.distances)
      worst = std::max(worst, std::isfinite(distance) ? distance : INFINITY);
    return worst / base_allowed;
  }
  const double tan_quarter = 0.5 * std::tan(0.25 * std::min(geom_angle, 89.0) * 3.14159265358979323846 / 180.0);
  const auto& p = mesh_.points_;
  double min_len = std::numeric_limits<double>::infinity();
  double worst_ratio = 0.0;
  for (size_t k = 0; k < 3; ++k) {
    const double len = Distance(p, Edge{face[k], face[(k + 1) % 3]});
    min_len = std::min(min_len, len);
    const double allowed = std::max(base_allowed, len * tan_quarter);
    const double d = samples.distances[k + 1];
    worst_ratio = std::max(worst_ratio, std::isfinite(d) ? (d / allowed) : INFINITY);
  }
  const double centroid_allowed = std::max(base_allowed, min_len * tan_quarter);
  const double d0 = samples.distances[0];
  worst_ratio = std::max(worst_ratio, std::isfinite(d0) ? (d0 / centroid_allowed) : INFINITY);
  return worst_ratio;
}

SurfaceFace SurfaceFlipSweep::AsSurface(const Face& face, Id facet) const {
  const auto& p = mesh_.points_;
  SurfaceFace surface;
  surface.v = {p[face[0]].node.id, p[face[1]].node.id, p[face[2]].node.id};
  surface.facet = facet;
  return surface;
}

bool SurfaceFlipSweep::Orient(Vertices& vertices) const {
  // A positive order of a new cell by the exact sign; false for a flat cell.
  const auto& p = mesh_.points_;
  const auto sign = SU2Native3D::Orientation(p[vertices[0]].node.p, p[vertices[1]].node.p, p[vertices[2]].node.p,
                                             p[vertices[3]].node.p);
  if (sign == 0) return false;
  if (sign < 0) std::swap(vertices[2], vertices[3]);
  return true;
}

// ---- Print-only counts (report) ----------------------------------------------------------------------------------

size_t SurfaceFlipSweep::CountUnresolved() const {
  return std::count_if(mesh_.points_.begin(), mesh_.points_.end(),
                       [](const PointRow& point) { return !point.removed && point.unresolved; });
}

size_t SurfaceFlipSweep::CountLong() const {
  EdgeSet long_edges;
  for (const auto face : mesh_.PhysicalFaces())
    for (const auto edge : FaceEdges(OrientedFace(mesh_.cells_[face.cell].vertices, face.face)))
      if (mesh_.Length(edge) > LongEdge) long_edges.insert(Ids(mesh_.points_, edge));
  return long_edges.size();
}

// ---- Entry -------------------------------------------------------------------------------------------------------

std::vector<SU2Native3D::Cell> Mesh::SurfaceFlips(SurfaceGeometry& geometry, size_t cell_limit, PassStats& stats,
                                                  RemoteSurface* remote, double wedge_bound) {
  return SurfaceFlipSweep(*this, geometry, cell_limit, stats, remote, wedge_bound).Run();
}

size_t Mesh::SurfaceQualitySwaps(SurfaceGeometry& geometry, size_t cell_limit, PassStats& stats,
                                 RemoteSurface* remote) {
  return SurfaceFlipSweep(*this, geometry, cell_limit, stats, remote, /*wedge_bound=*/0.0, /*quality_mode=*/true)
      .RunQuality();
}

double Mesh::SurfaceFlipWedge() const {
  // Plan 2.2a (rev 8): the largest wedge height over the long surface edges of this rank that two physical faces hold,
  // a superset of the first flip candidates of the sweep (Candidates: a long edge of a physical face; CheckShell: two
  // surface parents, whose third points are c and d). The same function as the trial, on the same points.
  std::map<SurfaceEdge, std::pair<Edge, std::vector<Slot>>> holders;  // edge ids -> edge, third points
  for (const auto face : PhysicalFaces()) {
    const auto vertices = OrientedFace(cells_[face.cell].vertices, face.face);
    for (const auto edge : FaceEdges(vertices)) {
      if (!(Length(edge) > LongEdge)) continue;
      auto& entry = holders[Ids(points_, edge)];
      entry.first = edge;
      entry.second.push_back(ThirdPoint(vertices, edge));
    }
  }
  double largest = 0;
  for (const auto& [ids, entry] : holders) {
    const auto& thirds = entry.second;
    if (thirds.size() == 2 && thirds[0] != NoSlot && thirds[1] != NoSlot && thirds[0] != thirds[1])
      largest = std::max(largest, WedgeHeight(points_, entry.first, thirds[0], thirds[1]));
  }
  return largest;
}

size_t Mesh::SurfaceFlipStage(SurfaceGeometry& geometry, size_t cell_limit, PassStats& stats, RemoteSurface* remote,
                              const FlipExchange* exchange) {
  // Without an exchange (one rank, the fixtures) the bound is this rank's own wedge and the sweep is all. With one,
  // every rank calls both collectives exactly once and in the same order (the bound, then the exchange), also when its
  // own wedge or sweep threw, so that they are matched; the local failure is rethrown after them. Returns the cell
  // limit for the rest of the pass.
  std::exception_ptr failure;
  double wedge = 0;
  try {
    if (remote) wedge = SurfaceFlipWedge();
  } catch (...) {
    failure = std::current_exception();
  }
  const double bound = exchange ? exchange->bound(failure != nullptr, wedge) : wedge;
  if (stats.report && remote) stats.surface_flips.wedge = wedge;
  if (!exchange) {
    if (failure) std::rethrow_exception(failure);
    SurfaceFlips(geometry, cell_limit, stats, remote, bound);
    return cell_limit;
  }
  std::vector<SU2Native3D::Cell> made;
  if (!failure) {
    try {
      made = SurfaceFlips(geometry, cell_limit, stats, remote, bound);
    } catch (...) {
      failure = std::current_exception();
    }
  }
  const size_t sent = made.size();
  const auto result = exchange->exchange(std::move(made), failure != nullptr, live_cells_);
  if (failure) std::rethrow_exception(failure);
  if (stats.report) {
    auto& row = stats.surface_flips;
    row.exchange = static_cast<size_t>(result.decision);
    row.exchange_sent = result.decision == FlipDecision::Flipped ? sent : 0;
    row.exchange_rows = result.received;
  }
  return std::min(cell_limit, result.cell_limit);
}
