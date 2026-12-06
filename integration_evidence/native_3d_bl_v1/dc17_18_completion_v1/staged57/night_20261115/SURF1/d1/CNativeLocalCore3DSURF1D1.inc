/*!
 * \file CNativeLocalCore3DSURF1D1.inc
 * \brief SURF1 Design 1 lab prototype (SCRATCH, never committed; N/SURF1/SURF1_PLAN.md section 3, coordinator order
 *        2026-12-06). Included at the end of CNativeLocalCore3DSurface.cpp inside namespace SU2NativeLocal3D (it uses
 *        that file's local helpers Ids, FaceEdges, Has, Candidate, EdgeSet, EdgeUses, SurfaceLengthLimit).
 *
 *        SU2_NATIVE_SURF1 = 1: in the closure pass (options.port1_split), before Port1Splits, one surface sweep tries a
 *        ladder of local operations on every long surface edge e = a-b (metric length > LongEdge, a physical face holds
 *        it). The first rung that passes all its tests is committed through the existing core paths:
 *          A  the HEAD surface split (Mesh::SplitSurface: Place, outward, rule 2, Prepare, exact signs, entity; Commit,
 *             geometry.Accept, frozen row) with two added tests: the surface progress test (both halves and the two
 *             face spokes p-c, p-d shorter than e) and the no-new-bad-cell rule (children below BadMargin <= ring cells
 *             below BadMargin). Rule 1 of SurfaceLength decides as in HEAD: Split -> A, B, C; Wait -> later sweep;
 *             Locked (a longer side of a parent face was refused) -> B only (a flip cuts no face).
 *          B  the 2-2 flip of e (the shell refilled by a fan as PatchRepair::ProposeFlip; a-c-d takes the binding of
 *             a-b-c, b-c-d that of a-b-d). Tests: e is no feature or frozen seam edge, its ends are no rank-border
 *             points, its ring is local; c-d and the fan diagonals do not exist; Mesh::Prepare with the new physical
 *             faces and the exact signs; progress L(c-d) < L(e); altitude: the new faces >= res, or above the smaller
 *             old face altitude when that one is below res; far: the largest sampled distance over the face limit of
 *             the new faces <= max(1, the same value of the old faces); both new faces on their entity; no-new-bad-cell.
 *             Commit with the sweep stamp, then geometry.MarkSkinChanged() (the closure branch rebuilds the surface
 *             state on skin edits, BuildSurfaceState with patch_enabled).
 *          C  only after A failed rule 2: for each parent face whose split child is thinner than res (model point of
 *             Place), the flip of one of its two other sides (the longer first) with the tests of B, the progress test
 *             replaced by L(new edge) < L(e), and a dry rule-2 check of the new parent with the same model point; then
 *             the split of e by rung A (Place again on the new faces). A side flip that is installed stays when the
 *             split then fails (it passed the flip rules on its own; counter c_split_failed).
 *        An edge that no rung resolves joins the refused set of this call (decided once). After the sweep, if any edit
 *        was committed: Mesh::MarkUnresolved() (the border points keep their marks, as everywhere).
 *        Termination: every committed rung removes e and adds only surface edges shorter than e, except a kept side
 *        flip (bounded: two per edge, each edge once per call); SurfaceLengthLimit bounds the sweeps.
 *        Print-only row (R11, report flag): NATIVE3D_LOCAL_SURF1 (Mesh counters in PassStats::port1.s1).
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

namespace {
// SURF1 D1 PROTOTYPE (scratch): SU2_NATIVE_SURF1=1 selects Design 1; unset, 0 or any other value is HEAD.
bool Surf1PrototypeMode() {
  static const bool on = [] {
    const char* value = std::getenv("SU2_NATIVE_SURF1");
    return value && std::strcmp(value, "1") == 0;
  }();
  return on;
}

Face Surf1Key(Face face) {
  std::sort(face.begin(), face.end());
  return face;
}
}  // namespace

/*! The SURF1 Design 1 sweep and its rungs (a friend of Mesh). */
struct Surf1Lab {
  using FacePhysical = std::vector<std::pair<Face, FacetBinding>>;

  /*! A flip trial: the shell of an edge refilled by a fan, prepared but not committed. */
  struct FlipTrial {
    unsigned code = Surf1FlipSeed;  // Surf1FlipDone when the plan passes every test
    Mesh::Plan plan;
    Slot c = NoSlot, d = NoSlot;    // the new surface edge c-d
  };

  /*! What a flip must satisfy beyond the common tests. */
  struct FlipRule {
    double bound = 0;     // L(c-d) < bound
    Slot end = NoSlot;    // if set: c or d must be this point (a side flip of a parent of e)
  };

  Mesh& m;
  SurfaceGeometry& geometry;
  IdSequence& point_ids;
  size_t cell_limit;
  Surf1Counters& row;
  double res;  // rule-2 resolution, SurfaceGeometry::Limit()

  // ---- Small helpers ----------------------------------------------------------------------------------------------

  const Point& P(Slot s) const { return m.points_[s].node.p; }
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

  size_t BadFresh(const Mesh::Plan& plan) const {
    size_t n = 0;
    for (const auto& fresh : plan.fresh) n += m.Surf1BadCell(fresh.vertices);
    return n;
  }

  size_t BadOld(const std::vector<Slot>& cells) const {
    size_t n = 0;
    for (auto c : cells) n += m.Surf1BadCell(m.cells_[c].vertices);
    return n;
  }

  SurfaceFace AsSurface(const Face& f, Id facet) const {
    SurfaceFace s;
    s.v = {m.points_[f[0]].node.id, m.points_[f[1]].node.id, m.points_[f[2]].node.id};
    s.facet = facet;
    return s;
  }

  // The largest sampled distance of a face (centroid and edge midpoints) over its face limit.
  double Far(const Face& f, Id facet) {
    const auto face = AsSurface(f, facet);
    const auto samples = geometry.Samples(face);
    double worst = 0;
    for (double x : samples.distances) worst = std::max(worst, std::isfinite(x) ? x : INFINITY);
    return worst / geometry.Limit(face);
  }

  // The physical faces of a set of cells with their bindings, keyed by their sorted slots.
  std::map<Face, FacetBinding> OldPhysical(const std::vector<Slot>& old) const {
    std::map<Face, FacetBinding> faces;
    for (auto cell : old) {
      const auto bindings = m.Bindings(cell);
      for (unsigned k = 0; k < 4; ++k)
        if (m.cells_[cell].neighbors[k] == Physical)
          faces[Surf1Key(OrientedFace(m.cells_[cell].vertices, k))] = bindings[k];
    }
    return faces;
  }

  // The rim of the open ring of a surface edge e, r0 .. rn, every ring cell positive as (e0, e1, ri, ri+1). Empty when
  // the ring cells are not one open chain.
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

  // ---- The flip (rung B and the side flips of rung C) ------------------------------------------------------------

  // Prepares the 2-2 flip of e and runs every test; nothing is committed.
  FlipTrial TryFlip(Edge e, Slot seed, const FlipRule& rule) {
    FlipTrial t;
    e = m.ById(e);
    const auto ring = m.EdgeRing(e, seed);
    if (ring.cells.empty()) return t.code = Surf1FlipSeed, t;
    if (ring.border || ring.oversize) return t.code = Surf1FlipBorder, t;
    if (m.points_[e[0]].border || m.points_[e[1]].border) return t.code = Surf1FlipEndBorder, t;
    const auto parents = m.SurfaceParents(e, ring);
    if (parents.size() != 2) return t.code = Surf1FlipIneligible, t;
    const auto key = Ids(m.points_, e);
    if (geometry.Feature(key) || geometry.FrozenSeamEdge(key)) return t.code = Surf1FlipFeature, t;
    const std::array<Face, 2> faces{ParentFace(parents[0]), ParentFace(parents[1])};
    t.c = Third(faces[0], e);
    t.d = Third(faces[1], e);
    if (t.c == NoSlot || t.d == NoSlot || t.c == t.d) return t.code = Surf1FlipDegenerate, t;
    if (rule.end != NoSlot && t.c != rule.end && t.d != rule.end) return t.code = Surf1FlipMismatch, t;
    if (!(Len(t.c, t.d) < rule.bound)) return t.code = Surf1FlipProgress, t;
    const auto guard = m.FlipEdgeRefusal(t.c, t.d, PatchMaximumCells);
    if (guard != Mesh::FlipNewEdge::Free)
      return t.code = guard == Mesh::FlipNewEdge::Border ? Surf1FlipNewBorder : Surf1FlipExists, t;
    const auto rim = OpenRim(e, ring.cells);
    if (rim.empty() || !((rim.front() == t.c && rim.back() == t.d) || (rim.front() == t.d && rim.back() == t.c)))
      return t.code = Surf1FlipPolygon, t;
    const size_t n = rim.size();
    if (2 * (n - 2) > PatchMaximumCells || !m.Fits(ring.cells.size(), 2 * (n - 2), cell_limit))
      return t.code = Surf1FlipMemory, t;
    // The physical faces after the flip: a-c-d takes the binding of a-b-c, b-c-d that of a-b-d (as ProposeFlip); every
    // other physical face of the shell keeps its own.
    auto wanted = OldPhysical(ring.cells);
    wanted.erase(Surf1Key(faces[0]));
    wanted.erase(Surf1Key(faces[1]));
    // c is the third point of the first parent, so a-c-d takes the first parent's binding and b-c-d the second's.
    wanted[Surf1Key(Face{e[0], t.c, t.d})] = m.Bindings(parents[0].cell)[parents[0].face];
    wanted[Surf1Key(Face{e[1], t.c, t.d})] = m.Bindings(parents[1].cell)[parents[1].face];
    FacePhysical new_faces;
    unsigned furthest = Surf1FlipFlat;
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
        furthest = Surf1FlipDiagonal;
        continue;
      }
      FacePhysical physical;
      auto remaining = wanted;
      for (const auto& v : fresh)
        for (unsigned k = 0; k < 4; ++k) {
          const auto face = OrientedFace(v, k);
          const auto found = remaining.find(Surf1Key(face));
          if (found == remaining.end()) continue;
          physical.push_back({face, found->second});
          remaining.erase(found);
        }
      if (!remaining.empty()) {
        furthest = Surf1FlipPhysical;
        continue;
      }
      auto plan = m.Prepare(ring.cells, fresh, {}, &physical);
      if (!plan.Accepted()) {
        furthest = plan.refusal == Refusal::Validity ? Surf1FlipInvalid : Surf1FlipTopology;
        continue;
      }
      if (!m.ExactlyPositive(plan)) {
        furthest = Surf1FlipInexact;
        continue;
      }
      t.plan = std::move(plan);
      new_faces = std::move(physical);
      furthest = Surf1FlipDone;
      break;
    }
    if (furthest != Surf1FlipDone) return t.code = furthest, t;

    // The two new surface faces (with c-d): altitude, entity and far rules against the two old faces.
    const double old_alt = std::min(Alt(faces[0]), Alt(faces[1]));
    double new_alt = INFINITY, new_far = 0, old_far = 0;
    unsigned added = 0;
    try {
      for (const auto& [face, binding] : new_faces) {
        if (!Has(face, t.c) || !Has(face, t.d)) continue;
        ++added;
        new_alt = std::min(new_alt, Alt(face));
        if (!geometry.OnEntityFace(AsSurface(face, binding.facet))) return t.code = Surf1FlipEntity, t;
        new_far = std::max(new_far, Far(face, binding.facet));
      }
      old_far = std::max(Far(faces[0], m.SurfaceFaceAt(parents[0]).facet), Far(faces[1], m.SurfaceFaceAt(parents[1]).facet));
    } catch (...) {
      return t.code = Surf1FlipSamples, t;
    }
    if (added != 2) return t.code = Surf1FlipPhysical, t;
    if (!(new_alt >= 1 || (old_alt < 1 && new_alt > old_alt))) return t.code = Surf1FlipThin, t;
    if (!(new_far <= std::max(1.0, old_far))) return t.code = Surf1FlipFar, t;
    if (BadFresh(t.plan) > BadOld(ring.cells)) return t.code = Surf1FlipBad, t;
    t.code = Surf1FlipDone;
    return t;
  }

  // Commits a flip trial through the core path; returns the fresh cell slots.
  std::vector<Slot> Install(const FlipTrial& t) {
    m.RememberWorkPoints(t.plan);
    auto slots = m.Commit(t.plan, m.sweep_);
    geometry.MarkSkinChanged();
    return slots;
  }

  // ---- Rung A: the HEAD split with the SURF1 tests -----------------------------------------------------------------

  // Returns the SurfaceRefusal index, or Surf1ReasonProgress / Surf1ReasonBad for the two added tests.
  unsigned Split(Edge e, Slot seed) {
    SurfaceCounters scratch;  // the HEAD counters of this pass stay untouched (report = false)
    m.surf1_checks_ = true;
    m.surf1_refusal_ = 0;
    struct Off {
      Mesh& m;
      ~Off() { m.surf1_checks_ = false; }
    } off{m};
    const auto result = m.SplitSurface(e, seed, geometry, point_ids, m.sweep_, cell_limit, scratch, false, false);
    if (result == SurfaceRefusal::None) return 0;
    return m.surf1_refusal_ ? m.surf1_refusal_ : static_cast<unsigned>(result);
  }

  // ---- Rung C: side flips of the thin parents, then the split --------------------------------------------------------

  // Returns 0 when e was split; else a Surf1Side* code (side_flips counts the installed flips).
  unsigned Side(Edge e, Slot seed, size_t& side_flips) {
    e = m.ById(e);
    auto ring = m.EdgeRing(e, seed);
    auto parents = m.SurfaceParents(e, ring);
    if (parents.size() != 2) return Surf1SideIneligible;
    const std::array<Node, 2> ends{m.points_[e[0]].node, m.points_[e[1]].node};
    SurfacePlacement placement;
    try {
      placement = geometry.Place(ends, {m.SurfaceFaceAt(parents[0]), m.SurfaceFaceAt(parents[1])}, point_ids.Peek());
    } catch (...) {
      return Surf1SideNoPlace;
    }
    if (!placement.Accepted()) return Surf1SideNoPlace;
    const Point p = placement.point.node.p;
    const double length = m.Length(e);
    const auto thin = [&](Slot c) {
      const double alt = std::min(Mesh::SmallestAltitude(P(e[0]), p, P(c)), Mesh::SmallestAltitude(p, P(e[1]), P(c)));
      return !(alt >= res);
    };
    // The thin parents, by their third point (the parent slots change after each installed flip).
    std::vector<Slot> thirds;
    for (const auto& parent : parents) {
      const Slot c = Third(ParentFace(parent), e);
      if (thin(c)) thirds.push_back(c);
    }
    if (thirds.empty()) return Surf1SideNotThin;
    // Dry pass: every thin parent needs an acceptable side flip on the present mesh before anything is installed.
    const auto choose = [&](Slot c, Slot cell) -> std::optional<FlipTrial> {
      std::array<Edge, 2> sides{Edge{e[0], c}, Edge{e[1], c}};
      if (Len(sides[1][0], sides[1][1]) > Len(sides[0][0], sides[0][1])) std::swap(sides[0], sides[1]);
      for (const auto side : sides) {
        const Slot v = side[0] == e[0] ? e[1] : e[0];  // the end of e that is not on the side
        auto trial = TryFlip(side, cell, FlipRule{length, v});
        if (trial.code != Surf1FlipDone) {
          ++row.side_codes[trial.code];
          continue;
        }
        const Slot x = trial.c == v ? trial.d : trial.c;  // the new third point of e's parent
        if (thin(x)) {
          ++row.side_codes[Surf1FlipThin];
          continue;
        }
        return trial;
      }
      return std::nullopt;
    };
    const auto cell_of = [&](Slot c) {
      for (const auto& parent : parents)
        if (Third(ParentFace(parent), e) == c) return parent.cell;
      return NoSlot;
    };
    for (auto c : thirds)
      if (!choose(c, cell_of(c))) return Surf1SideNone;
    // Install: one thin parent at a time, each trial prepared again on the present mesh.
    Slot next_seed = seed;
    for (auto c : thirds) {
      ring = m.EdgeRing(e, next_seed);
      parents = m.SurfaceParents(e, ring);
      if (parents.size() != 2) return side_flips ? Surf1SideSplitFailed : Surf1SideIneligible;
      const auto cell = cell_of(c);
      if (cell == NoSlot) continue;  // this parent changed with the first flip
      auto trial = choose(c, cell);
      if (!trial) return side_flips ? Surf1SideSplitFailed : Surf1SideNone;
      const auto slots = Install(*trial);
      ++side_flips;
      for (auto slot : slots)
        if (Has(m.cells_[slot].vertices, e[0]) && Has(m.cells_[slot].vertices, e[1])) next_seed = slot;
    }
    const auto split = Split(e, next_seed);
    if (split == 0) return 0;
    ++row.c_split_reasons[std::min<unsigned>(split, Surf1ReasonCount - 1)];
    return Surf1SideSplitFailed;
  }

  // ---- The sweep ------------------------------------------------------------------------------------------------------

  size_t CountUnresolved() const {
    size_t n = 0;
    for (const auto& point : m.points_) n += !point.removed && point.unresolved;
    return n;
  }

  size_t CountLong() const {
    EdgeSet long_edges;
    for (const auto face : m.PhysicalFaces())
      for (const auto edge : FaceEdges(OrientedFace(m.cells_[face.cell].vertices, face.face)))
        if (m.Length(edge) > LongEdge) long_edges.insert(Ids(m.points_, edge));
    return long_edges.size();
  }

  void Run(bool report) {
    const double start = report ? SU2_MPI::Wtime() : 0.;
    if (report) {
      row.cells_before = m.live_cells_;
      row.unresolved_before = CountUnresolved();
      row.long_before = CountLong();
    }
    EdgeSet refused, border, none;  // none: HEAD's neighbour-locked set is the refused set here
    bool changed = false;
    for (unsigned sweep = 0; sweep < SurfaceLengthLimit; ++sweep) {
      ++m.sweep_;
      EdgeUses physical;
      for (const auto face : m.PhysicalFaces())
        for (const auto edge : FaceEdges(OrientedFace(m.cells_[face.cell].vertices, face.face)))
          physical.try_emplace(Ids(m.points_, edge), EdgeUse{m.ById(edge), face.cell});
      std::vector<Candidate> candidates;
      for (const auto& [ids, use] : physical) {
        if (refused.count(ids) || border.count(ids)) continue;
        const double length = m.Length(use.edge);
        if (length > LongEdge && m.EdgeRing(use.edge, use.cell).surface) candidates.push_back({use, ids, -length});
      }
      if (candidates.empty()) break;
      ++row.sweeps;
      std::sort(candidates.begin(), candidates.end());
      size_t accepted = 0;
      for (const auto& candidate : candidates) {
        const auto& [edge, seed] = candidate.use;
        const auto& cell = m.cells_[seed];
        if (!cell.live || cell.stamp == m.sweep_ || !Has(cell.vertices, edge[0]) || !Has(cell.vertices, edge[1]))
          continue;  // changed in this sweep: the next sweep sees it again
        const auto ring = m.EdgeRing(edge, seed);
        if (std::any_of(ring.cells.begin(), ring.cells.end(), [this](Slot c) { return m.cells_[c].stamp == m.sweep_; }))
          continue;
        // Rule 1 with the refused set as the lock (the edges locked by an earlier refusal get the flip only).
        const auto choice = m.ChooseLengthEdge(edge, ring, refused, border, none);
        if (choice == Mesh::LengthChoice::Wait) continue;
        ++row.tried;
        unsigned split = Surf1ReasonLocked;
        if (choice == Mesh::LengthChoice::Split) {
          split = Split(edge, seed);
          if (split == 0) {
            ++row.rung_a;
            ++accepted;
            continue;
          }
          if (split == static_cast<unsigned>(SurfaceRefusal::Border)) {
            ++row.a_codes[split];
            border.insert(candidate.ids);
            continue;
          }
        }
        ++row.a_codes[std::min<unsigned>(split, Surf1ReasonCount - 1)];
        const auto flip = TryFlip(edge, seed, FlipRule{m.Length(edge), NoSlot});
        if (flip.code == Surf1FlipDone) {
          Install(flip);
          ++row.rung_b;
          ++accepted;
          continue;
        }
        ++row.b_codes[flip.code];
        if (split == static_cast<unsigned>(SurfaceRefusal::Near)) {
          size_t side_flips = 0;
          const auto side = Side(edge, seed, side_flips);
          row.side_flips += side_flips;
          accepted += side_flips;
          if (side == 0) {
            ++row.rung_c;
            ++accepted;
            continue;
          }
          ++row.c_codes[side];
        }
        refused.insert(candidate.ids);
      }
      changed |= accepted > 0;
      if (!accepted) break;
    }
    if (changed) m.MarkUnresolved();
    if (report) {
      row.refused = refused.size();
      row.border = border.size();
      row.cells_after = m.live_cells_;
      row.unresolved_after = CountUnresolved();
      row.long_after = CountLong();
      row.seconds = SU2_MPI::Wtime() - start;
    }
  }
};

bool Mesh::Surf1BadCell(const Vertices& vertices) const {
  try {
    return !(Margin(vertices) >= BadMargin);
  } catch (...) {
    return true;
  }
}

void Mesh::Surf1Sweep(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
  if (!Surf1PrototypeMode()) return;
  auto& row = stats.port1.s1;
  row.on = true;
  Surf1Lab lab{*this, geometry, point_ids, cell_limit, row, geometry.Limit()};
  lab.Run(stats.report);
}
