/*!
 * \file CNativeLocalCore3DLEPP1P1.inc
 * \brief LEPP1 probe P1 (SCRATCH, PRINT-ONLY, never committed; N/LEPP1/LEPP1_PLAN.md section 9). Included at the end of
 *        CNativeLocalCore3DSurface.cpp inside namespace SU2NativeLocal3D (it uses that file's local helpers Height,
 *        Mean and Replace). It runs only with the report flag (options.timings) in the closure-pass split step
 *        (Mesh::Port1Splits and the census right after it). It never changes the mesh: every placement is evaluated
 *        on copies (exact orientation of the would-be children, metric lengths of the would-be edges); the only call
 *        into shared state is SurfaceGeometry::Place for the dry surface trial, whose placement is never accepted.
 *
 *        Rows (stdout, at most P1RowCap per process = per rank; census rows first, then the Split refusal rows):
 *          NATIVE3D_LEPP1_P1 call kind reason a b L cls ... placements H / M / G ... worst rim point
 *            kind=split    a spoke (Size) or positivity (Validity) refusal of Mesh::Split during the closure-pass
 *                          sweeps (first refusal of each edge only);
 *            kind=left     every long non-surface edge left after the sweeps (HEAD reason refused / blocked / border);
 *            kind=surface  every long surface edge, with a dry SplitSurface trial (progress test on) and its reason.
 *          Placements: H = the HEAD point (volume: Euclidean midpoint; surface: the model point of Place, or the chord
 *          midpoint when Place refuses) with the component average; M = the metric midpoint (the parameter where the
 *          two half-lengths are equal, tensor = the linear interpolation there; the core has no FrozenField, so this
 *          is the same rule as FrozenField::BalancedSplitPoint on the core's linear nodal field); G = the H point with
 *          the affine-invariant geometric mean A#B. For each: max new edge / L, spoke pass, exact positivity.
 *          NATIVE3D_LEPP1_P1_SUM call left surface split printed dropped (one per census, not capped).
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

namespace {
constexpr size_t P1RowCap = 2000;  // rows per rank (coordinator order)
size_t p1_printed = 0, p1_dropped = 0, p1_calls = 0;

void P1Emit(const std::string& row) {
  if (p1_printed >= P1RowCap) {
    ++p1_dropped;
    return;
  }
  ++p1_printed;
  std::cout << row + '\n' << std::flush;  // one write per row (mpirun timestamps whole lines)
}

// ---- Symmetric 3x3 helpers for A#B (deterministic cyclic Jacobi, fixed pair order) ----------------------------------
struct P1Matrix {
  double a[3][3];
};

P1Matrix P1Of(const Tensor& t) { return {{{t.xx, t.xy, t.xz}, {t.xy, t.yy, t.yz}, {t.xz, t.yz, t.zz}}}; }

Tensor P1TensorOf(const P1Matrix& m) {
  return {m.a[0][0], 0.5 * (m.a[0][1] + m.a[1][0]), 0.5 * (m.a[0][2] + m.a[2][0]),
          m.a[1][1], 0.5 * (m.a[1][2] + m.a[2][1]), m.a[2][2]};
}

P1Matrix P1Product(const P1Matrix& x, const P1Matrix& y) {
  P1Matrix r{};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      for (int k = 0; k < 3; ++k) r.a[i][j] += x.a[i][k] * y.a[k][j];
  return r;
}

// Eigenvalues w and eigenvectors (columns of v) of a symmetric matrix.
void P1Eigen(P1Matrix s, double w[3], P1Matrix& v) {
  v = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  constexpr int pairs[3][2] = {{0, 1}, {0, 2}, {1, 2}};
  for (int sweep = 0; sweep < 64; ++sweep) {
    const double off = s.a[0][1] * s.a[0][1] + s.a[0][2] * s.a[0][2] + s.a[1][2] * s.a[1][2];
    const double diag = s.a[0][0] * s.a[0][0] + s.a[1][1] * s.a[1][1] + s.a[2][2] * s.a[2][2];
    if (!(off > 1e-32 * diag)) break;
    for (const auto& pq : pairs) {
      const int p = pq[0], q = pq[1];
      if (s.a[p][q] == 0) continue;
      const double theta = (s.a[q][q] - s.a[p][p]) / (2 * s.a[p][q]);
      const double t = (theta >= 0 ? 1.0 : -1.0) / (std::abs(theta) + std::sqrt(theta * theta + 1));
      const double c = 1 / std::sqrt(t * t + 1), sn = t * c;
      for (int k = 0; k < 3; ++k) {
        const double kp = s.a[k][p], kq = s.a[k][q];
        s.a[k][p] = c * kp - sn * kq;
        s.a[k][q] = sn * kp + c * kq;
      }
      for (int k = 0; k < 3; ++k) {
        const double pk = s.a[p][k], qk = s.a[q][k];
        s.a[p][k] = c * pk - sn * qk;
        s.a[q][k] = sn * pk + c * qk;
      }
      for (int k = 0; k < 3; ++k) {
        const double kp = v.a[k][p], kq = v.a[k][q];
        v.a[k][p] = c * kp - sn * kq;
        v.a[k][q] = sn * kp + c * kq;
      }
    }
  }
  for (int i = 0; i < 3; ++i) w[i] = s.a[i][i];
}

// V f(w) V^T; false when an eigenvalue is not positive or a value is not finite.
bool P1Function(const P1Matrix& m, double exponent, P1Matrix& out) {
  double w[3];
  P1Matrix v;
  P1Eigen(m, w, v);
  out = {};
  for (int k = 0; k < 3; ++k) {
    if (!(w[k] > 0) || !std::isfinite(w[k])) return false;
    const double f = std::pow(w[k], exponent);
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) out.a[i][j] += v.a[i][k] * f * v.a[j][k];
  }
  return true;
}

// A#B = A^(1/2) (A^(-1/2) B A^(-1/2))^(1/2) A^(1/2).
bool P1GeometricMean(const Tensor& a, const Tensor& b, Tensor& mean) {
  P1Matrix half, inverse_half, root;
  if (!P1Function(P1Of(a), 0.5, half) || !P1Function(P1Of(a), -0.5, inverse_half)) return false;
  const auto inner = P1Of(P1TensorOf(P1Product(P1Product(inverse_half, P1Of(b)), inverse_half)));
  if (!P1Function(inner, 0.5, root)) return false;
  mean = P1TensorOf(P1Product(P1Product(half, root), half));
  const double values[6] = {mean.xx, mean.xy, mean.xz, mean.yy, mean.yz, mean.zz};
  return std::all_of(values, values + 6, [](double x) { return std::isfinite(x); });
}

Tensor P1Lerp(const Tensor& a, const Tensor& b, double t) {
  const double s = 1 - t;
  return {s * a.xx + t * b.xx, s * a.xy + t * b.xy, s * a.xz + t * b.xz,
          s * a.yy + t * b.yy, s * a.yz + t * b.yz, s * a.zz + t * b.zz};
}

Point P1Along(Point a, Point b, double t) {
  return {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z)};
}

const char* P1SurfaceName(SurfaceRefusal refusal) {
  static const char* const names[] = {"none", "border", "ineligible", "walk", "protected", "feature", "trace",
                                      "duplicate", "outward", "size", "validity", "topology", "memory", "entity",
                                      "near"};
  const auto k = static_cast<size_t>(refusal);
  return k < sizeof(names) / sizeof(names[0]) ? names[k] : "other";
}
}  // namespace

// Start / end of the closure-pass split step (Mesh::Port1Splits): the Split hook is active only in between.
void Mesh::P1Begin(bool on) {
  p1_active_ = on;
  if (on) ++p1_calls;
}

// One placement: the largest new edge / L (halves and all rim spokes) and the exact sign of every child.
void Mesh::P1Evaluate(Edge edge, const Ring& ring, Point p, const Tensor& tensor, double length,
                      P1Placement& out) const {
  PointRow middle;
  middle.node.p = p;
  middle.tensor = tensor;
  out.ratio = std::max(TrialLength(points_[edge[0]], middle), TrialLength(middle, points_[edge[1]])) / length;
  out.worst = NoSlot;
  out.positive = true;
  for (const auto cell : ring.cells) {
    const auto& v = cells_[cell].vertices;
    for (const auto rim : v) {
      if (rim == edge[0] || rim == edge[1]) continue;
      const double ratio = TrialLength(middle, points_[rim]) / length;
      if (!(ratio <= out.ratio)) {
        out.ratio = ratio;
        out.worst = rim;
      }
    }
    for (const auto end : edge) {
      std::array<Point, 4> corner;
      for (unsigned k = 0; k < 4; ++k) corner[k] = v[k] == end ? p : points_[v[k]].node.p;
      if (!(SU2Native3D::Orientation(corner[0], corner[1], corner[2], corner[3]) > 0)) out.positive = false;
    }
  }
  out.spoke = out.ratio < 1 - 1e-12;
}

// The three placements of one edge and its row text.
std::string Mesh::P1Row(const char* kind, const char* reason, Edge edge, const Ring& ring, const Point* head) const {
  const auto& a = points_[edge[0]];
  const auto& b = points_[edge[1]];
  const double length = TrialLength(a, b);
  // Terminal flags: no edge a-r / b-r longer than L (spoke set), and no ring edge at all longer than L.
  bool term_spoke = true, term_ring = true, unresolved = a.unresolved || b.unresolved, rim_border = false;
  for (const auto cell : ring.cells) {
    const auto& v = cells_[cell].vertices;
    for (unsigned i = 0; i < 4; ++i) {
      if (v[i] != edge[0] && v[i] != edge[1]) {
        unresolved = unresolved || points_[v[i]].unresolved;
        rim_border = rim_border || points_[v[i]].border;
      }
      for (unsigned j = i + 1; j < 4; ++j) {
        const bool own = (v[i] == edge[0] || v[i] == edge[1]) && (v[j] == edge[0] || v[j] == edge[1]);
        if (own || !(TrialLength(points_[v[i]], points_[v[j]]) > length)) continue;
        term_ring = false;
        if (v[i] == edge[0] || v[i] == edge[1] || v[j] == edge[0] || v[j] == edge[1]) term_spoke = false;
      }
    }
  }
  const Point mid{0.5 * (a.node.p.x + b.node.p.x), 0.5 * (a.node.p.y + b.node.p.y), 0.5 * (a.node.p.z + b.node.p.z)};
  const Point h_point = head ? *head : mid;
  P1Placement h, m, g;
  P1Evaluate(edge, ring, h_point, Mean(a.tensor, b.tensor), length, h);
  // Metric midpoint: bisection on the difference of the two half-lengths along the linear nodal tensor.
  double lo = 0, hi = 1;
  for (int k = 0; k < 64; ++k) {
    const double t = 0.5 * (lo + hi);
    PointRow at;
    at.node.p = P1Along(a.node.p, b.node.p, t);
    at.tensor = P1Lerp(a.tensor, b.tensor, t);
    (TrialLength(a, at) < TrialLength(at, b) ? lo : hi) = t;
  }
  const double t = 0.5 * (lo + hi);
  P1Evaluate(edge, ring, P1Along(a.node.p, b.node.p, t), P1Lerp(a.tensor, b.tensor, t), length, m);
  Tensor mean;
  const bool g_ok = P1GeometricMean(a.tensor, b.tensor, mean);
  if (g_ok) P1Evaluate(edge, ring, h_point, mean, length, g);
  const bool surface_edge = std::string(kind) == "surface";
  const char* cls = surface_edge ? "surface" : (a.surface || b.surface) ? "wall" : "interior";
  std::ostringstream out;
  out << std::setprecision(6) << "NATIVE3D_LEPP1_P1 call=" << p1_calls << " kind=" << kind << " reason=" << reason
      << " a=" << a.node.id << " b=" << b.node.id << " L=" << length << " cls=" << cls << " a_surf=" << a.surface
      << " b_surf=" << b.surface << " ring=" << ring.cells.size() << " closed=" << ring.Closed()
      << " term_spoke=" << term_spoke << " term_ring=" << term_ring << " unres=" << unresolved
      << " rim_border=" << rim_border << " H_ratio=" << h.ratio << " H_spoke=" << h.spoke << " H_pos=" << h.positive
      << " M_t=" << t << " M_ratio=" << m.ratio << " M_spoke=" << m.spoke << " M_pos=" << m.positive
      << " G_ok=" << g_ok << " G_ratio=" << (g_ok ? g.ratio : -1) << " G_spoke=" << (g_ok && g.spoke)
      << " G_pos=" << (g_ok && g.positive);
  if (h.worst != NoSlot) {
    const auto& w = points_[h.worst];
    out << " worst=" << w.node.id << " worst_surf=" << w.surface << " worst_unres=" << w.unresolved
        << " worst_border=" << w.border;
  } else {
    out << " worst=half";
  }
  return out.str();
}

// Mesh::Split hook (closure-pass sweeps only): the first spoke or positivity refusal of each edge, kept for the census.
void Mesh::P1SplitRefused(Edge edge, const Ring& ring, const char* reason) {
  const std::array<Id, 2> ids{std::min(points_[edge[0]].node.id, points_[edge[1]].node.id),
                              std::max(points_[edge[0]].node.id, points_[edge[1]].node.id)};
  if (!p1_split_seen_.insert(ids).second) return;
  p1_split_rows_.push_back(P1Row("split", reason, edge, ring, nullptr));
}

// Dry SplitSurface (the HEAD order of its tests up to the exact validity; topology and entity are not evaluated).
const char* Mesh::P1SurfaceTrial(Edge edge, const Ring& ring, SurfaceGeometry* geometry, IdSequence& point_ids,
                                 size_t cell_limit, Point& head, bool& placed) {
  placed = false;
  if (!geometry) return "no_geometry";
  if (ring.border) return "border";
  const auto parents = SurfaceParents(edge, ring);
  if (parents.size() != 2) return "ineligible";
  if (!Fits(ring.cells.size(), 2 * ring.cells.size(), cell_limit)) return "memory";
  const auto& a = points_[edge[0]];
  const auto& b = points_[edge[1]];
  const std::array<Node, 2> ends{a.node, b.node};
  const std::array<SurfaceFace, 2> old_faces{SurfaceFaceAt(parents[0]), SurfaceFaceAt(parents[1])};
  SurfacePlacement placement;
  try {
    placement = geometry->Place(ends, old_faces, point_ids.Peek());
  } catch (...) {
    return "place_exception";
  }
  if (!placement.Accepted()) return P1SurfaceName(placement.refusal);
  head = placement.point.node.p;
  placed = true;
  for (const auto& parent : parents) {
    const auto face = OrientedFace(cells_[parent.cell].vertices, parent.face);
    const double h = Height(points_[face[0]].node.p, points_[face[1]].node.p, points_[face[2]].node.p, head);
    if (!std::isfinite(h)) return "validity";
    if (h < -geometry->Tolerance()) return "outward";
  }
  for (const auto& parent : parents) {
    const auto face = OrientedFace(cells_[parent.cell].vertices, parent.face);
    const auto third = std::find_if(face.begin(), face.end(), [&](Slot x) { return x != edge[0] && x != edge[1]; });
    const Point c = points_[*third].node.p;
    const double first = SmallestAltitude(a.node.p, head, c), second = SmallestAltitude(head, b.node.p, c);
    if (!std::isfinite(first) || !std::isfinite(second) || first < geometry->Limit() || second < geometry->Limit())
      return "near";
  }
  P1Placement h;
  P1Evaluate(edge, ring, head, Mean(a.tensor, b.tensor), TrialLength(a, b), h);
  if (!h.spoke) return "size";
  if (!h.positive) return "validity";
  return "pass_to_validity";
}

// The census after the closure-pass sweeps: every long edge left, then the buffered Split refusal rows.
void Mesh::P1Census(SurfaceGeometry* geometry, IdSequence& point_ids, size_t cell_limit) {
  size_t left = 0, surface = 0;
  for (const auto& use : Edges()) {
    if (!(Length(use.edge) > LongEdge)) continue;
    const auto ring = EdgeRing(use.edge, use.cell);
    if (ring.surface) {
      Point head{};
      bool placed = false;
      const char* reason = P1SurfaceTrial(use.edge, ring, geometry, point_ids, cell_limit, head, placed);
      P1Emit(P1Row("surface", reason, use.edge, ring, placed ? &head : nullptr));
      ++surface;
      continue;
    }
    const char* reason = ring.border ? "border" : Blocked(ring.cells) ? "blocked" : "refused";
    P1Emit(P1Row("left", reason, use.edge, ring, nullptr));
    ++left;
  }
  for (const auto& row : p1_split_rows_) P1Emit(row);
  std::ostringstream sum;
  sum << "NATIVE3D_LEPP1_P1_SUM call=" << p1_calls << " left=" << left << " surface=" << surface
      << " split=" << p1_split_rows_.size() << " printed=" << p1_printed << " dropped=" << p1_dropped << '\n';
  std::cout << sum.str() << std::flush;
  p1_split_rows_.clear();
  p1_split_seen_.clear();
}
