/*!
 * \file CNativeLocalCore3DSURF1P0.inc
 * \brief SURF1 probe P0 (SCRATCH, PRINT-ONLY, never committed; N/SURF1/SURF1_PLAN.md section 7). Included at the end of
 *        CNativeLocalCore3DSurface.cpp inside namespace SU2NativeLocal3D (it uses that file's local helpers Height,
 *        Mean, Replace, Has, Ids, Sorted and FaceEdges). It runs only with the report flag (options.timings) in the
 *        closure pass, right before Mesh::Port1Splits, which is the place where SURF1 would run.
 *
 *        It never changes the mesh. Every trial is evaluated on copies: vertex arrays of the would-be cells,
 *        Mesh::Prepare on them (a const call), exact orientation and metric lengths. The calls into shared state are
 *        SurfaceGeometry::Place (never accepted, as every refused SplitSurface), SurfaceGeometry::Samples and
 *        OnEntityFace (queries), and one temporary point row that is appended to points_ and removed again, only when
 *        the vector has spare capacity (no reallocation), to measure the margins of would-be split children (as
 *        Mesh::Split appends and removes its trial point).
 *
 *        For every long surface edge e = a-b (metric length above LongEdge) it evaluates the SURF1 ladder:
 *          A  the HEAD surface split (SplitSurface with progress_test = false; topology and entity not evaluated), with
 *             the metric-floor flag of the distance step and the SURF1 surface progress test (every new surface edge
 *             shorter than e);
 *          B  the 2-2 surface flip of e (its shell refilled by a fan, Mesh::Prepare with the new physical faces);
 *          C  when A fails rule 2: a flip of a side edge of each parent face whose child is too thin, then the split
 *             of e (one compound);
 *          D  (design 2) when A fails validity: one 2-3 swap of each inner face that makes a split child negative,
 *             then the split of e (one compound).
 *        Then it sets the unresolved marks as MarkUnresolved would after the accepted rungs, and it walks the
 *        longest-edge chain from the longest own long edge of every bad cell, to count the bad cells that a split
 *        chain can reach, before and after.
 *        Rows (stdout): NATIVE3D_SURF1_P0 (one per long surface edge, at most S1PRowCap per rank),
 *        NATIVE3D_SURF1_P0_SUM (one per call, not capped), NATIVE3D_SURF1_P0_ERROR (an exception, not capped).
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

namespace {
constexpr size_t S1PRowCap = 500;  // rows per rank
size_t s1p_printed = 0, s1p_dropped = 0, s1p_calls = 0;

void S1PEmit(const std::string& row) {
  if (s1p_printed >= S1PRowCap) {
    ++s1p_dropped;
    return;
  }
  ++s1p_printed;
  std::cout << row + '\n' << std::flush;  // one write per row (mpirun timestamps whole lines)
}

const char* S1PSurfaceName(SurfaceRefusal refusal) {
  static const char* const names[] = {"none", "border", "ineligible", "walk", "protected", "feature", "trace",
                                      "duplicate", "outward", "size", "validity", "topology", "memory", "entity",
                                      "near"};
  const auto k = static_cast<size_t>(refusal);
  return k < sizeof(names) / sizeof(names[0]) ? names[k] : "other";
}

// The slots of a face in ascending order (a map key that ignores the orientation).
Face S1PKey(Face face) {
  std::sort(face.begin(), face.end());
  return face;
}
}  // namespace

/*! SURF1 probe P0 (print-only). Mesh declares it a friend in the probe's header edit; it only reads the mesh. */
struct Surf1Probe {
  using FacePhysical = std::vector<std::pair<Face, FacetBinding>>;

  /*! One surface flip trial: the shell of an edge refilled by a fan, with the measures that decide it. */
  struct FlipTrial {
    std::string code = "none";  // "ok" when the fan is a valid replacement; else the first failed test
    std::vector<Slot> old;      // the shell of the flipped edge
    std::vector<Vertices> fresh;
    FacePhysical physical;      // the oriented physical faces of `fresh`
    std::array<Face, 2> added{};  // the two new surface faces (with c-d)
    Slot c = NoSlot, d = NoSlot;  // the new surface edge c-d
    double ratio = -1;            // L(c-d) / L(flipped edge)
    double new_alt = -1, old_alt = -1;  // smallest altitude of the new / old surface faces, in units of res
    double new_far = -1, old_far = -1;  // largest sampled distance of the new / old faces over the face limit
    int new_bad = -1, old_bad = -1;     // cells below BadMargin in the fan / in the shell
  };

  /*! One dry split of a surface edge at a given point, on a given ring (vertex arrays) and parent faces. */
  struct SplitTrial {
    std::string code = "none";  // pass / outward / near / validity (HEAD order)
    double child_alt = -1;      // smallest rule-2 child altitude, in units of res
    double halves = -1;         // the longer half over L(e)
    int negative = -1;          // children that are not positive
    int bad = -1;               // children below BadMargin (-1: not measured)
    bool floor = false;         // a ring point nearer than HandoverMetricEdge (the distance step's metric floor)
    bool progress = false;      // every new surface edge (halves, face spokes) shorter than e
    std::vector<Edge> long_edges;  // new long surface edges; NoSlot stands for the new point
  };

  /*! The ladder result of one long surface edge. */
  struct EdgeRecord {
    Edge e{};
    Slot seed = NoSlot;
    double length = 0;
    std::string a = "none", b = "none", c = "n/a", d = "n/a";
    char rung = '-';                 // the first accepted rung (A, B, C, D) or '-'
    bool full = false;               // the accepted rung adds no long surface edge
    bool floor = false;              // the HEAD split trips the distance step's metric floor
    std::vector<Edge> added_long;    // long surface edges that the accepted rung adds
  };

  /*! The longest-edge chain from one long edge. */
  struct Walk {
    bool surface = false, border = false, interior_ok = false;
    SurfaceEdge terminal{};
    std::vector<std::vector<Slot>> rings;  // the rings of the non-surface edges of the path, terminal included
  };

  Mesh& m;
  SurfaceGeometry& geometry;
  IdSequence& ids;
  size_t cell_limit;
  double res;  // rule-2 resolution, SurfaceGeometry::Limit()

  // ---- Small helpers ------------------------------------------------------------------------------------------------

  const Point& P(Slot s) const { return m.points_[s].node.p; }
  Id IdOf(Slot s) const { return m.points_[s].node.id; }
  double Len(Slot a, Slot b) const { return Mesh::Length(m.points_[a], m.points_[b]); }
  double Alt(const Face& f) const { return Mesh::SmallestAltitude(P(f[0]), P(f[1]), P(f[2])) / res; }
  Face ParentFace(const Mesh::PhysicalFace& f) const { return OrientedFace(m.cells_[f.cell].vertices, f.face); }

  static Slot Third(const Face& f, Edge e) {
    for (auto v : f)
      if (v != e[0] && v != e[1]) return v;
    return NoSlot;
  }

  // Orients a would-be cell positively (exact sign); false for a flat cell.
  bool Orient(Vertices& v) const {
    const auto o = SU2Native3D::Orientation(P(v[0]), P(v[1]), P(v[2]), P(v[3]));
    if (o == 0) return false;
    if (o < 0) std::swap(v[2], v[3]);
    return true;
  }

  bool BadCell(const Vertices& v) const {
    try {
      return !(m.Margin(v) >= BadMargin);
    } catch (...) {
      return true;
    }
  }

  int Bad(const std::vector<Vertices>& cells) const {
    int n = 0;
    for (const auto& v : cells) n += BadCell(v);
    return n;
  }

  int BadSlots(const std::vector<Slot>& cells) const {
    int n = 0;
    for (auto c : cells) n += BadCell(m.cells_[c].vertices);
    return n;
  }

  SurfaceFace AsSurface(const Face& f, Id facet) const {
    SurfaceFace s;
    s.v = {IdOf(f[0]), IdOf(f[1]), IdOf(f[2])};
    s.facet = facet;
    return s;
  }

  // The largest sampled distance of a face (centroid and edge midpoints) over its limit, as SurfaceDistance's test.
  double Far(const Face& f, Id facet) {
    const auto face = AsSurface(f, facet);
    const auto samples = geometry.Samples(face);
    double worst = 0;
    for (double x : samples.distances) worst = std::max(worst, std::isfinite(x) ? x : INFINITY);
    return worst / geometry.Limit(face);
  }

  // The physical faces of a set of old cells with their bindings, keyed by their sorted slots.
  std::map<Face, FacetBinding> OldPhysical(const std::vector<Slot>& old) const {
    std::map<Face, FacetBinding> faces;
    for (auto cell : old) {
      const auto bindings = m.Bindings(cell);
      for (unsigned k = 0; k < 4; ++k)
        if (m.cells_[cell].neighbors[k] == Physical) faces[S1PKey(OrientedFace(m.cells_[cell].vertices, k))] = bindings[k];
    }
    return faces;
  }

  // Exact check of a replacement of `old` by `fresh` (Mesh::Prepare with the given physical faces, then the exact
  // signs). `wanted` maps every physical face of the result to its binding. Empty string: valid.
  std::string CheckReplacement(const std::vector<Slot>& old, const std::vector<Vertices>& fresh,
                               std::map<Face, FacetBinding> wanted, FacePhysical& physical) const {
    physical.clear();
    for (const auto& v : fresh)
      for (unsigned k = 0; k < 4; ++k) {
        const auto face = OrientedFace(v, k);
        const auto found = wanted.find(S1PKey(face));
        if (found == wanted.end()) continue;
        physical.push_back({face, found->second});
        wanted.erase(found);
      }
    if (!wanted.empty()) return "physical";
    const auto plan = m.Prepare(old, fresh, {}, &physical);
    if (!plan.Accepted()) return plan.refusal == Refusal::Validity ? "invalid" : "topology";
    if (!m.ExactlyPositive(plan)) return "inexact";
    return "";
  }

  // The rim of the open ring of a surface edge e, as r0 .. rn with every ring cell positive as (e0, e1, ri, ri+1).
  // Empty when the ring cells are not one open chain.
  std::vector<Slot> OpenRim(Edge e, const std::vector<Slot>& cells) const {
    std::map<Slot, Slot> next;
    std::set<Slot> targets;
    for (auto cell : cells) {
      const auto& v = m.cells_[cell].vertices;
      Edge rim{NoSlot, NoSlot};
      unsigned n = 0;
      for (auto p : v)
        if (p != e[0] && p != e[1] && n < 2) rim[n++] = p;
      if (n != 2) return {};
      if (!EvenOrder(v, {e[0], e[1], rim[0], rim[1]})) std::swap(rim[0], rim[1]);
      if (!next.emplace(rim[0], rim[1]).second || !targets.insert(rim[1]).second) return {};
    }
    Slot start = NoSlot;
    for (const auto& entry : next)
      if (!targets.count(entry.first)) {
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

  // ---- Rung B (and the side flips of rung C): the 2-2 surface flip of an edge ----------------------------------------

  FlipTrial Flip(Edge e, Slot seed) {
    FlipTrial t;
    const auto ring = m.EdgeRing(e, seed);
    if (ring.cells.empty()) return t.code = "seed", t;
    if (ring.border || ring.oversize) return t.code = "border", t;
    const auto parents = m.SurfaceParents(e, ring);
    if (parents.size() != 2) return t.code = "ineligible", t;
    const auto key = Ids(m.points_, e);
    if (geometry.Feature(key) || geometry.FrozenSeamEdge(key)) return t.code = "feature", t;
    const std::array<Face, 2> faces{ParentFace(parents[0]), ParentFace(parents[1])};
    t.c = Third(faces[0], e);
    t.d = Third(faces[1], e);
    if (t.c == NoSlot || t.d == NoSlot || t.c == t.d) return t.code = "degenerate", t;
    const auto guard = m.FlipEdgeRefusal(t.c, t.d, PatchMaximumCells);
    if (guard != Mesh::FlipNewEdge::Free) return t.code = guard == Mesh::FlipNewEdge::Border ? "border_edge" : "exists", t;
    const auto rim = OpenRim(e, ring.cells);
    if (rim.empty() || !((rim.front() == t.c && rim.back() == t.d) || (rim.front() == t.d && rim.back() == t.c)))
      return t.code = "polygon", t;
    const size_t n = rim.size();
    if (2 * (n - 2) > PatchMaximumCells || !m.Fits(ring.cells.size(), 2 * (n - 2), cell_limit))
      return t.code = "memory", t;
    // The physical faces after the flip: a-c-d takes the binding of a-b-c, b-c-d that of a-b-d (as ProposeFlip); every
    // other physical face of the shell keeps its own.
    auto wanted = OldPhysical(ring.cells);
    wanted.erase(S1PKey(faces[0]));
    wanted.erase(S1PKey(faces[1]));
    wanted[S1PKey(Face{e[0], t.c, t.d})] = m.Bindings(parents[0].cell)[parents[0].face];
    wanted[S1PKey(Face{e[1], t.c, t.d})] = m.Bindings(parents[1].cell)[parents[1].face];
    std::string furthest = "flat";
    for (unsigned fan = 0; fan < std::min<size_t>(SurfaceFlipFans, n); ++fan) {
      // The fan from rim[fan]: triangles (rim[fan], rim[fan+i], rim[fan+i+1]), each joined to both ends of e.
      std::vector<Vertices> fresh;
      bool flat = false;
      for (size_t i = 1; i + 1 < n && !flat; ++i)
        for (const Slot apex : {e[0], e[1]}) {
          Vertices v{apex, rim[fan], rim[(fan + i) % n], rim[(fan + i + 1) % n]};
          if (!Orient(v)) {
            flat = true;
            break;
          }
          fresh.push_back(v);
        }
      if (flat) continue;
      // The fan's interior diagonals (rim chords that are not polygon sides) must not exist yet.
      bool exists = false;
      for (size_t j = 2; j + 1 < n && !exists; ++j)
        exists = m.FlipEdgeRefusal(rim[fan], rim[(fan + j) % n], PatchMaximumCells) != Mesh::FlipNewEdge::Free;
      if (exists) {
        furthest = "diagonal";
        continue;
      }
      FacePhysical physical;
      const auto refusal = CheckReplacement(ring.cells, fresh, wanted, physical);
      if (!refusal.empty()) {
        furthest = refusal;
        continue;
      }
      t.old = ring.cells;
      t.fresh = std::move(fresh);
      t.physical = std::move(physical);
      t.code = "ok";
      break;
    }
    if (t.code != "ok") return t.code = furthest, t;

    // Measures of the accepted fan.
    t.ratio = Len(t.c, t.d) / m.Length(e);
    t.old_alt = std::min(Alt(faces[0]), Alt(faces[1]));
    t.new_alt = INFINITY;
    t.new_far = 0;
    unsigned added = 0;
    try {
      for (const auto& [face, binding] : t.physical) {
        const auto sorted = S1PKey(face);
        if (sorted != S1PKey(Face{e[0], t.c, t.d}) && sorted != S1PKey(Face{e[1], t.c, t.d})) continue;
        if (added < 2) t.added[added] = face;
        ++added;
        t.new_alt = std::min(t.new_alt, Alt(face));
        if (!geometry.OnEntityFace(AsSurface(face, binding.facet))) return t.code = "entity", t;
        t.new_far = std::max(t.new_far, Far(face, binding.facet));
      }
      t.old_far = std::max(Far(faces[0], m.SurfaceFaceAt(parents[0]).facet), Far(faces[1], m.SurfaceFaceAt(parents[1]).facet));
    } catch (...) {
      return t.code = "samples", t;
    }
    if (added != 2) return t.code = "added", t;
    t.old_bad = BadSlots(t.old);
    t.new_bad = Bad(t.fresh);
    return t;
  }

  // The SURF1 decision of a valid flip: progress (rung B only), no thin new face, no new far face, no new bad cell.
  static std::string FlipDecision(const FlipTrial& t, bool progress) {
    if (t.code != "ok") return t.code;
    if (progress && !(t.ratio < 1)) return "progress";
    if (!(t.new_alt >= 1 || (t.old_alt < 1 && t.new_alt > t.old_alt))) return "thin";
    if (!(t.new_far <= std::max(1.0, t.old_far))) return "far";
    if (t.new_bad < 0 || t.old_bad < 0 || t.new_bad > t.old_bad) return "bad";
    return "ok";
  }

  // ---- Rung A (and the split of the compounds C and D): the dry surface split ----------------------------------------

  // Children of the ring below BadMargin, with the would-be point in a temporary row; -1 when the row cannot be added
  // without a reallocation.
  int ChildrenBad(Edge e, const std::vector<Vertices>& ring, const PointRow& middle) {
    auto& points = m.points_;
    if (points.size() >= points.capacity() || points.size() >= NoSlot - 1) return -1;
    points.push_back(middle);
    struct Pop {
      std::vector<PointRow>& points;
      ~Pop() { points.pop_back(); }
    } pop{points};
    const Slot slot = static_cast<Slot>(points.size() - 1);
    int bad = 0;
    for (const auto& v : ring)
      for (const auto end : e) bad += BadCell(Replace(v, end, slot));
    return bad;
  }

  SplitTrial DrySplit(Edge e, const std::vector<Vertices>& ring, const std::array<Face, 2>& parents, Point p) {
    SplitTrial s;
    const auto& a = m.points_[e[0]];
    const auto& b = m.points_[e[1]];
    bool nonfinite = false, outward = false;
    for (const auto& face : parents) {
      const double h = Height(P(face[0]), P(face[1]), P(face[2]), p);
      if (!std::isfinite(h)) nonfinite = true;
      else if (h < -geometry.Tolerance()) outward = true;
    }
    s.child_alt = INFINITY;
    for (const auto& face : parents) {
      const Point c = P(Third(face, e));
      s.child_alt = std::min({s.child_alt, Mesh::SmallestAltitude(a.node.p, p, c) / res,
                              Mesh::SmallestAltitude(p, b.node.p, c) / res});
    }
    PointRow middle{{ids.Peek(), p}, Mean(a.tensor, b.tensor)};
    middle.surface = true;
    const double length = Mesh::Length(a, b);
    try {
      const double half_a = Mesh::Length(a, middle), half_b = Mesh::Length(middle, b);
      s.halves = std::max(half_a, half_b) / length;
      double worst = std::max(half_a, half_b);
      if (half_a > LongEdge) s.long_edges.push_back({e[0], NoSlot});
      if (half_b > LongEdge) s.long_edges.push_back({NoSlot, e[1]});
      for (const auto& face : parents) {
        const Slot c = Third(face, e);
        const double spoke = Mesh::Length(middle, m.points_[c]);
        worst = std::max(worst, spoke);
        if (spoke > LongEdge) s.long_edges.push_back({NoSlot, c});
      }
      s.progress = worst < length * (1 - 1e-12);
      std::set<Slot> vertices;
      for (const auto& v : ring) vertices.insert(v.begin(), v.end());
      for (auto v : vertices)
        if (!(Mesh::Length(middle, m.points_[v]) >= HandoverMetricEdge)) s.floor = true;
    } catch (...) {
      nonfinite = true;
    }
    s.negative = 0;
    for (const auto& v : ring)
      for (unsigned k = 0; k < 4; ++k) {
        if (v[k] != e[0] && v[k] != e[1]) continue;
        std::array<Point, 4> corner;
        for (unsigned j = 0; j < 4; ++j) corner[j] = j == k ? p : P(v[j]);
        if (!(SU2Native3D::Orientation(corner[0], corner[1], corner[2], corner[3]) > 0)) ++s.negative;
      }
    s.bad = ChildrenBad(e, ring, middle);
    s.code = nonfinite ? "validity" : outward ? "outward" : s.child_alt < 1 ? "near" : s.negative ? "validity" : "pass";
    return s;
  }

  // ---- Rung C: side flips of the thin parents, then the split ------------------------------------------------------

  std::string SideRung(EdgeRecord& r, const std::vector<Slot>& ring_cells, const std::vector<Mesh::PhysicalFace>& parents,
                       const std::array<Face, 2>& faces, Point p) {
    const Edge e = r.e;
    std::array<std::optional<FlipTrial>, 2> chosen;
    std::vector<Edge> added_long;
    for (unsigned i = 0; i < 2; ++i) {
      const Slot c = Third(faces[i], e);
      const double alt = std::min(Mesh::SmallestAltitude(P(e[0]), p, P(c)), Mesh::SmallestAltitude(p, P(e[1]), P(c)));
      if (alt / res >= 1) continue;  // this parent passes rule 2
      std::array<Edge, 2> sides{Edge{e[0], c}, Edge{e[1], c}};
      if (Len(sides[1][0], sides[1][1]) > Len(sides[0][0], sides[0][1])) std::swap(sides[0], sides[1]);
      std::string last = "no_side";
      for (const auto side : sides) {
        auto trial = Flip(m.ById(side), parents[i].cell);
        const Slot v = side[0] == e[0] ? e[1] : e[0];  // the end of e that is not on the side
        if (trial.code == "ok" && trial.c != v && trial.d != v) trial.code = "mismatch";
        auto code = FlipDecision(trial, false);
        const Slot fresh_end = trial.c == v ? trial.d : trial.c;
        if (code == "ok" && !(Len(v, fresh_end) < r.length)) code = "long";
        if (code == "ok") {
          if (Len(v, fresh_end) > LongEdge) added_long.push_back({v, fresh_end});
          chosen[i] = std::move(trial);
          break;
        }
        last = "side_" + code;
      }
      if (!chosen[i]) return last;
    }
    if (!chosen[0] && !chosen[1]) return "no_thin_parent";
    // The ring of e after the side flips: the cells outside the flipped shells, and the fan cells that hold e.
    std::set<Slot> removed;
    for (const auto& trial : chosen)
      if (trial)
        for (auto cell : trial->old)
          if (!removed.insert(cell).second) return "overlap";
    std::vector<Vertices> ring, outside;
    for (auto cell : ring_cells)
      if (!removed.count(cell)) ring.push_back(m.cells_[cell].vertices);
    auto new_faces = faces;
    for (unsigned i = 0; i < 2; ++i) {
      if (!chosen[i]) continue;
      for (const auto& v : chosen[i]->fresh) (Has(v, e[0]) && Has(v, e[1]) ? ring : outside).push_back(v);
      bool found = false;
      for (const auto& face : chosen[i]->added)
        if (Has(face, e[0]) && Has(face, e[1])) {
          new_faces[i] = face;
          found = true;
        }
      if (!found) return "parent";
    }
    const auto split = DrySplit(e, ring, new_faces, p);
    if (split.code != "pass") return "after_" + split.code;
    if (!split.progress) return "after_progress";
    // One compound: no more bad cells than the cells it replaces (the flipped shells and the ring of e).
    std::vector<Slot> old(removed.begin(), removed.end());
    for (auto cell : ring_cells)
      if (!removed.count(cell)) old.push_back(cell);
    if (split.bad < 0) return "bad_unmeasured";
    if (Bad(outside) + split.bad > BadSlots(old)) return "bad";
    r.added_long = added_long;
    r.added_long.insert(r.added_long.end(), split.long_edges.begin(), split.long_edges.end());
    return "ok";
  }

  // ---- Rung D (design 2): 2-3 swaps of the blocking inner faces, then the split ------------------------------------

  std::string SwapRung(EdgeRecord& r, const std::vector<Slot>& ring_cells, const std::array<Face, 2>& faces, Point p) {
    const Edge e = r.e;
    std::map<Slot, std::vector<Vertices>> replaced;  // ring cell -> its three swap cells
    std::vector<Slot> partners;
    std::set<Slot> used(ring_cells.begin(), ring_cells.end());
    for (const auto x : ring_cells) {
      const auto& v = m.cells_[x].vertices;
      std::vector<unsigned> blocking;
      for (unsigned k = 0; k < 4; ++k) {
        if (v[k] != e[0] && v[k] != e[1]) continue;
        std::array<Point, 4> corner;
        for (unsigned j = 0; j < 4; ++j) corner[j] = j == k ? p : P(v[j]);
        if (!(SU2Native3D::Orientation(corner[0], corner[1], corner[2], corner[3]) > 0)) blocking.push_back(k);
      }
      if (blocking.empty()) continue;
      if (blocking.size() > 1) return "two_faces";
      const unsigned k = blocking[0];
      const auto neighbor = m.cells_[x].neighbors[k];
      if (neighbor < 0) return neighbor == Physical ? "physical" : "border";
      const Slot z = static_cast<Slot>(neighbor);
      if (!used.insert(z).second) return "overlap";
      const Slot u = v[k];
      Slot q = NoSlot;
      for (auto w : m.cells_[z].vertices)
        if (!Has(v, w)) q = w;
      if (q == NoSlot) return "degenerate";
      if (!(Len(u, q) <= LongEdge)) return "long";
      if (m.FlipEdgeRefusal(u, q, PatchMaximumCells) != Mesh::FlipNewEdge::Free) return "exists";
      std::array<Slot, 3> rim{};
      for (unsigned j = 0, n = 0; j < 4; ++j)
        if (j != k) rim[n++] = v[j];
      std::vector<Vertices> fresh;
      for (unsigned j = 0; j < 3; ++j) {
        Vertices w{q, u, rim[j], rim[(j + 1) % 3]};
        if (!Orient(w)) return "flat";
        fresh.push_back(w);
      }
      FacePhysical physical;
      const std::vector<Slot> swap_cells{x, z};
      const auto refusal = CheckReplacement(swap_cells, fresh, OldPhysical(swap_cells), physical);
      if (!refusal.empty()) return refusal;
      replaced[x] = std::move(fresh);
      partners.push_back(z);
    }
    if (replaced.empty()) return "no_block";
    std::vector<Vertices> ring, outside;
    for (auto cell : ring_cells) {
      const auto found = replaced.find(cell);
      if (found == replaced.end()) {
        ring.push_back(m.cells_[cell].vertices);
        continue;
      }
      for (const auto& v : found->second) (Has(v, e[0]) && Has(v, e[1]) ? ring : outside).push_back(v);
    }
    const auto split = DrySplit(e, ring, faces, p);
    if (split.code != "pass") return "after_" + split.code;
    if (!split.progress) return "after_progress";
    std::vector<Slot> old(ring_cells);
    old.insert(old.end(), partners.begin(), partners.end());
    if (split.bad < 0) return "bad_unmeasured";
    if (Bad(outside) + split.bad > BadSlots(old)) return "bad";
    r.added_long = split.long_edges;
    return "ok";
  }

  // ---- The ladder of one long surface edge ---------------------------------------------------------------------------

  void Ladder(EdgeRecord& r) {
    const Edge e = r.e;
    const auto ring = m.EdgeRing(e, r.seed);
    std::ostringstream row;
    row << std::setprecision(5) << "NATIVE3D_SURF1_P0 call=" << s1p_calls << " a=" << IdOf(e[0]) << " b=" << IdOf(e[1])
        << " L=" << r.length << " ring=" << ring.cells.size() << " border=" << ring.border
        << " unres=" << (m.points_[e[0]].unresolved || m.points_[e[1]].unresolved);
    // Rung A: the HEAD split (border, ineligible, memory, Place, then the dry split).
    std::vector<Mesh::PhysicalFace> parents;
    std::array<Face, 2> faces{};
    bool placed = false;
    Point p{};
    if (ring.border || ring.oversize) {
      r.a = "border";
    } else {
      parents = m.SurfaceParents(e, ring);
      if (parents.size() != 2) {
        r.a = "ineligible";
      } else if (!m.Fits(ring.cells.size(), 2 * ring.cells.size(), cell_limit)) {
        r.a = "memory";
      } else {
        faces = {ParentFace(parents[0]), ParentFace(parents[1])};
        const std::array<Node, 2> ends{m.points_[e[0]].node, m.points_[e[1]].node};
        const std::array<SurfaceFace, 2> old_faces{m.SurfaceFaceAt(parents[0]), m.SurfaceFaceAt(parents[1])};
        SurfacePlacement placement;
        bool thrown = false;
        try {
          placement = geometry.Place(ends, old_faces, ids.Peek());
        } catch (...) {
          thrown = true;
        }
        if (thrown) r.a = "place_exception";
        else if (!placement.Accepted()) r.a = std::string("place_") + S1PSurfaceName(placement.refusal);
        else {
          placed = true;
          p = placement.point.node.p;
        }
      }
    }
    std::vector<Vertices> head_ring;
    for (auto cell : ring.cells) head_ring.push_back(m.cells_[cell].vertices);
    SplitTrial head;
    if (placed) {
      head = DrySplit(e, head_ring, faces, p);
      r.a = head.code;
      const Point mid{0.5 * (P(e[0]).x + P(e[1]).x), 0.5 * (P(e[0]).y + P(e[1]).y), 0.5 * (P(e[0]).z + P(e[1]).z)};
      row << " sag=" << std::hypot(p.x - mid.x, p.y - mid.y, p.z - mid.z) / res;
      // The parents' shapes (the sliver question): own smallest altitude, the projection parameter of the third point
      // on e, the shortest side (Euclidean, res units) and the metric length of the longest other side.
      for (unsigned i = 0; i < 2; ++i) {
        const auto& f = faces[i];
        const Slot c = Third(f, e);
        const Point ab{P(e[1]).x - P(e[0]).x, P(e[1]).y - P(e[0]).y, P(e[1]).z - P(e[0]).z};
        const Point ac{P(c).x - P(e[0]).x, P(c).y - P(e[0]).y, P(c).z - P(e[0]).z};
        const double t = (ab.x * ac.x + ab.y * ac.y + ab.z * ac.z) / (ab.x * ab.x + ab.y * ab.y + ab.z * ab.z);
        const double shortest = std::min({std::hypot(ab.x, ab.y, ab.z), std::hypot(ac.x, ac.y, ac.z),
                                          std::hypot(P(c).x - P(e[1]).x, P(c).y - P(e[1]).y, P(c).z - P(e[1]).z)});
        const double child = std::min(Mesh::SmallestAltitude(P(e[0]), p, P(c)), Mesh::SmallestAltitude(p, P(e[1]), P(c)));
        row << " p" << i << "_alt=" << Alt(f) << " p" << i << "_child=" << child / res << " p" << i << "_t=" << t
            << " p" << i << "_short=" << shortest / res << " p" << i << "_side=" << std::max(Len(e[0], c), Len(e[1], c))
            << " p" << i << "_c=" << IdOf(c) << " p" << i << "_c_surf=" << m.points_[c].surface;
      }
      r.floor = head.floor;
      row << " A_neg=" << head.negative << " A_bad=" << head.bad << " A_halves=" << head.halves
          << " A_floor=" << head.floor << " A_progress=" << head.progress;
      if (head.code == "pass" && head.progress) {
        r.rung = 'A';
        r.added_long = head.long_edges;
      }
    }
    row << " A=" << r.a;
    // Rung B: the flip of e.
    const auto flip = Flip(e, r.seed);
    r.b = FlipDecision(flip, true);
    row << " B=" << r.b << " B_ratio=" << flip.ratio << " B_alt=" << flip.new_alt << " B_old_alt=" << flip.old_alt
        << " B_far=" << flip.new_far << " B_old_far=" << flip.old_far << " B_bad=" << flip.new_bad
        << " B_old_bad=" << flip.old_bad << " B_shell=" << flip.old.size();
    if (r.rung == '-' && r.b == "ok") {
      r.rung = 'B';
      r.added_long.clear();
      if (flip.ratio * r.length > LongEdge) r.added_long.push_back({flip.c, flip.d});
    }
    // Rungs C and D need the model point and the matching HEAD refusal.
    EdgeRecord trial = r;
    if (!placed) {
      r.c = r.d = "no_place";
    } else {
      if (head.code == "near") r.c = SideRung(trial, ring.cells, parents, faces, p);
      if (r.rung == '-' && r.c == "ok") {
        r.rung = 'C';
        r.added_long = trial.added_long;
      }
      trial = r;
      if (head.code == "validity") r.d = SwapRung(trial, ring.cells, faces, p);
      if (r.rung == '-' && r.d == "ok") {
        r.rung = 'D';
        r.added_long = trial.added_long;
      }
    }
    r.full = r.rung != '-' && r.added_long.empty();
    row << " C=" << r.c << " D=" << r.d << " rung=" << r.rung << " full=" << r.full;
    S1PEmit(row.str());
  }

  // ---- Chains: the longest-edge walk from a long edge -------------------------------------------------------------

  // HEAD Mesh::Split without the block: closed ring, Euclidean midpoint with the average tensor, spoke rule, positivity.
  bool SplittableVolume(Edge x, const Mesh::Ring& ring) const {
    if (!ring.Closed()) return false;
    const auto& a = m.points_[x[0]];
    const auto& b = m.points_[x[1]];
    const Point mid{0.5 * (a.node.p.x + b.node.p.x), 0.5 * (a.node.p.y + b.node.p.y), 0.5 * (a.node.p.z + b.node.p.z)};
    const PointRow middle{{ids.Peek(), mid}, Mean(a.tensor, b.tensor)};
    const double limit = m.Length(x) * (1 - 1e-12);
    if (!Mesh::TrialEdgeShorter(a, middle, limit) || !Mesh::TrialEdgeShorter(middle, b, limit)) return false;
    for (auto cell : ring.cells) {
      const auto& v = m.cells_[cell].vertices;
      for (unsigned k = 0; k < 4; ++k) {
        if (v[k] != x[0] && v[k] != x[1]) {
          if (!Mesh::TrialEdgeShorter(middle, m.points_[v[k]], limit)) return false;
          continue;
        }
        std::array<Point, 4> corner;
        for (unsigned j = 0; j < 4; ++j) corner[j] = j == k ? mid : P(v[j]);
        if (!(SU2Native3D::Orientation(corner[0], corner[1], corner[2], corner[3]) > 0)) return false;
      }
    }
    return true;
  }

  // The chain of longer spoke-set edges from e (LEPP1 plan 3.1, without its surface-shell step): the metric length
  // rises strictly at each step, so the walk ends; the guard only bounds a fault.
  const Walk& WalkFrom(Edge e, Slot seed, std::map<SurfaceEdge, Walk>& memo) {
    const auto key = Ids(m.points_, e);
    const auto known = memo.find(key);
    if (known != memo.end()) return known->second;
    Walk w;
    Edge x = e;
    Slot s = seed;
    for (size_t guard = 0; guard < 4096; ++guard) {
      const auto ring = m.EdgeRing(x, s);
      if (ring.surface) {
        w.surface = true;
        w.terminal = Ids(m.points_, x);
        break;
      }
      if (ring.border || ring.oversize || ring.cells.empty()) {
        w.border = true;
        break;
      }
      w.rings.push_back(ring.cells);
      const double length = m.Length(x);
      Edge next{NoSlot, NoSlot};
      Slot next_seed = NoSlot;
      double next_length = 0;
      SurfaceEdge next_key{};
      for (auto cell : ring.cells)
        for (auto rim : m.cells_[cell].vertices) {
          if (rim == x[0] || rim == x[1]) continue;
          for (auto end : x) {
            const Edge spoke{end, rim};
            const double l = m.Length(spoke);
            if (!(l > length)) continue;
            const auto k = Ids(m.points_, spoke);
            if (next[0] == NoSlot || l > next_length || (l == next_length && k > next_key)) {
              next = spoke;
              next_seed = cell;
              next_length = l;
              next_key = k;
            }
          }
        }
      if (next[0] == NoSlot) {
        w.interior_ok = SplittableVolume(x, ring);
        w.terminal = Ids(m.points_, x);
        break;
      }
      x = m.ById(next);
      s = next_seed;
    }
    return memo.emplace(key, std::move(w)).first->second;
  }

  // ---- The census ---------------------------------------------------------------------------------------------------

  void Run() {
    const double start = SU2_MPI::Wtime();
    // 1. The long surface edges (as SurfaceLength: the edges of physical faces), each with its ladder.
    std::map<SurfaceEdge, EdgeUse> uses;
    for (const auto face : m.PhysicalFaces())
      for (const auto edge : FaceEdges(OrientedFace(m.cells_[face.cell].vertices, face.face)))
        uses.try_emplace(Ids(m.points_, edge), EdgeUse{m.ById(edge), face.cell});
    std::vector<EdgeRecord> records;
    for (const auto& entry : uses) {
      const auto& use = entry.second;
      const double length = m.Length(use.edge);
      if (!(length > LongEdge)) continue;
      EdgeRecord r;
      r.e = use.edge;
      r.seed = use.cell;
      r.length = length;
      Ladder(r);
      records.push_back(std::move(r));
    }
    std::map<SurfaceEdge, const EdgeRecord*> by_ids;
    for (const auto& r : records) by_ids[Ids(m.points_, r.e)] = &r;

    // 2. Unresolved marks as MarkUnresolved would set them after the accepted rungs. Variants: d1 = rungs A-C (design
    //    1), all = rungs A-D; opt = a new long surface edge is resolved by a later sweep; cons = it keeps its ends
    //    unresolved. Border points keep their marks (MarkUnresolved does not reset them).
    const size_t n = m.points_.size();
    std::vector<char> before(n, 0), d1(n, 0), all(n, 0), cons(n, 0);
    for (Slot s = 0; s < n; ++s) {
      before[s] = m.points_[s].unresolved;
      if (m.points_[s].border) d1[s] = all[s] = cons[s] = before[s];
    }
    for (const auto& r : records) {
      const bool design1 = r.rung == 'A' || r.rung == 'B' || r.rung == 'C';
      for (auto end : r.e) {
        if (!design1) d1[end] = 1;
        if (r.rung == '-') all[end] = cons[end] = 1;
      }
      for (const auto& edge : r.added_long)
        for (auto end : edge)
          if (end != NoSlot) cons[end] = 1;
    }
    size_t unres[4] = {0, 0, 0, 0};
    for (Slot s = 0; s < n; ++s) {
      if (m.points_[s].removed) continue;
      unres[0] += before[s] != 0;
      unres[1] += d1[s] != 0;
      unres[2] += all[s] != 0;
      unres[3] += cons[s] != 0;
    }

    // 3. Bad cells: the chain from the longest own long edge; reached when no cell of the chain's rings holds an
    //    unresolved point and the terminal splits (interior: HEAD spoke rule and positivity; surface: accepted rung).
    const auto blocked = [&](const std::vector<Slot>& cells, const std::vector<char>& flags) {
      for (auto c : cells)
        for (auto v : m.cells_[c].vertices)
          if (flags[v]) return true;
      return false;
    };
    std::map<SurfaceEdge, Walk> memo;
    size_t bad = 0, bad_nolong = 0, blocked_before = 0, walk_surface = 0, walk_interior_ok = 0, walk_border = 0;
    size_t reach[4] = {0, 0, 0, 0};
    for (Slot cell = 0; cell < m.cells_.size(); ++cell) {
      const auto& row = m.cells_[cell];
      if (!row.live || !BadCell(row.vertices)) continue;
      ++bad;
      blocked_before += blocked({cell}, before);
      Edge longest{NoSlot, NoSlot};
      double best = 0;
      SurfaceEdge best_key{};
      for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = i + 1; j < 4; ++j) {
          const Edge edge{row.vertices[i], row.vertices[j]};
          const double l = m.Length(edge);
          if (!(l > LongEdge)) continue;
          const auto k = Ids(m.points_, edge);
          if (longest[0] == NoSlot || l > best || (l == best && k > best_key)) {
            longest = edge;
            best = l;
            best_key = k;
          }
        }
      if (longest[0] == NoSlot) {
        ++bad_nolong;
        continue;
      }
      const auto& walk = WalkFrom(m.ById(longest), cell, memo);
      walk_surface += walk.surface;
      walk_border += walk.border;
      walk_interior_ok += !walk.surface && !walk.border && walk.interior_ok;
      const EdgeRecord* terminal = nullptr;
      if (walk.surface) {
        const auto found = by_ids.find(walk.terminal);
        if (found != by_ids.end()) terminal = found->second;
      }
      const std::vector<char>* flags[4] = {&before, &d1, &all, &cons};
      for (unsigned variant = 0; variant < 4; ++variant) {
        bool ok;
        if (walk.border) ok = false;
        else if (!walk.surface) ok = walk.interior_ok;
        else if (variant == 0 || !terminal) ok = false;
        else if (variant == 1) ok = terminal->rung == 'A' || terminal->rung == 'B' || terminal->rung == 'C';
        else if (variant == 2) ok = terminal->rung != '-';
        else ok = terminal->rung != '-' && terminal->full;
        if (ok && blocked({cell}, *flags[variant])) ok = false;
        for (const auto& cells : walk.rings)
          if (ok && blocked(cells, *flags[variant])) ok = false;
        reach[variant] += ok;
      }
    }

    // 4. The summary row (not capped).
    size_t a_codes[5] = {0, 0, 0, 0, 0}, rungs[5] = {0, 0, 0, 0, 0}, full = 0, floor_flags = 0, b_ok = 0, c_ok = 0,
           d_ok = 0;
    for (const auto& r : records) {
      a_codes[r.a == "pass" ? 0 : r.a == "near" ? 1 : r.a == "validity" ? 2 : r.a == "outward" ? 3 : 4]++;
      rungs[r.rung == 'A' ? 0 : r.rung == 'B' ? 1 : r.rung == 'C' ? 2 : r.rung == 'D' ? 3 : 4]++;
      full += r.full;
      floor_flags += r.floor;
      b_ok += r.b == "ok";
      c_ok += r.c == "ok";
      d_ok += r.d == "ok";
    }
    std::ostringstream sum;
    sum << "NATIVE3D_SURF1_P0_SUM call=" << s1p_calls << " error=0 long_surface=" << records.size()
        << " a_pass=" << a_codes[0] << " a_near=" << a_codes[1] << " a_validity=" << a_codes[2]
        << " a_outward=" << a_codes[3] << " a_other=" << a_codes[4] << " b_ok=" << b_ok << " c_ok=" << c_ok
        << " d_ok=" << d_ok << " rung_A=" << rungs[0] << " rung_B=" << rungs[1] << " rung_C=" << rungs[2]
        << " rung_D=" << rungs[3] << " rung_none=" << rungs[4] << " full=" << full << " floor=" << floor_flags
        << " unres_before=" << unres[0] << " unres_d1=" << unres[1] << " unres_all=" << unres[2]
        << " unres_cons=" << unres[3] << " bad=" << bad << " bad_nolong=" << bad_nolong
        << " blocked_before=" << blocked_before << " reach_before=" << reach[0] << " reach_d1=" << reach[1]
        << " reach_all=" << reach[2] << " reach_cons=" << reach[3] << " walks=" << memo.size()
        << " walk_surface=" << walk_surface << " walk_interior_ok=" << walk_interior_ok
        << " walk_border=" << walk_border << " printed=" << s1p_printed << " dropped=" << s1p_dropped
        << " seconds=" << SU2_MPI::Wtime() - start << '\n';
    std::cout << sum.str() << std::flush;
  }
};

// The census entry (Mesh::RunPass, closure pass, before Port1Splits, report flag only). An exception is printed and
// swallowed: the probe must never change the pass.
void Mesh::S1PCensus(SurfaceGeometry* geometry, IdSequence& point_ids, size_t cell_limit) {
  ++s1p_calls;
  const auto failed = [&](const char* what) {
    try {
      std::ostringstream out;
      out << "NATIVE3D_SURF1_P0_ERROR call=" << s1p_calls << " what=" << std::quoted(what) << '\n'
          << "NATIVE3D_SURF1_P0_SUM call=" << s1p_calls << " error=1\n";
      std::cout << out.str() << std::flush;
    } catch (...) {
    }
  };
  if (!geometry) return failed("no surface geometry");
  try {
    Surf1Probe probe{*this, *geometry, point_ids, cell_limit, geometry->Limit()};
    probe.Run();
  } catch (const std::exception& e) {
    failed(e.what());
  } catch (...) {
    failed("unknown exception");
  }
}
