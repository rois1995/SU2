/*!
 * \file CNativeLocalContact3D.hpp
 * \brief Contact checks for native local tetrahedral adaptation.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
#pragma once

#include "CNativeLocalCore3D.hpp"
#include <memory>

class CADTElemClass;
namespace SU2NativeGeometry { class MappedFacetReference; }

namespace SU2NativeLocal3D {
using ContactBox = std::array<double, 6>;
constexpr double ContactMargin = 3.0;
constexpr size_t ContactFreshLimit = 4096;

/*! Only an unchanged original vertex can share its contact with the reference skin. */
bool SweptTetHitsReference(const std::shared_ptr<const SU2NativeGeometry::MappedFacetReference>& authority,
                           const SU2Native3D::Tetrahedron& tet, const std::array<std::optional<Id>, 4>& originals,
                           const ContactBox& box, const std::array<Id, 2>& replaced);

class LocalContactIndex {
 public:
  explicit LocalContactIndex(const Mesh&, size_t rebuild_limit = ContactFreshLimit,
                             SurfaceCounters* counters = nullptr);
  ~LocalContactIndex();
  size_t FreshSize() const { return fresh_.size(); }
  std::vector<Slot> Candidates(const ContactBox&);
  bool NewCellsDisjoint(const std::vector<Vertices>&, SurfaceCounters&, bool report) const;
  bool KeptCellsDisjoint(const std::vector<Vertices>&, const std::vector<Slot>& old,
                         SurfaceCounters&, bool report);
  void Rebuild(SurfaceCounters&, bool report);
  void Committed(const std::vector<Slot>&, SurfaceCounters&, bool report);
  ContactBox Bounds(Vertices) const;
  static size_t EntryBytes(size_t cells);

 private:
  struct Entry {
    Slot slot;
    Vertices vertices;
    ContactBox box;
  };

  SU2Native3D::Cell CellAt(Vertices) const;
  Entry At(Slot) const;
  bool Current(const Entry&) const;
  void TreeCandidates(const ContactBox&, std::vector<Slot>&);
  const Mesh& mesh_;
  size_t rebuild_limit_;
  std::vector<Entry> entries_, fresh_;
  std::unique_ptr<CADTElemClass> tree_;
  std::vector<unsigned long> hits_;
  std::vector<Slot> fresh_hits_, candidates_;
};

class RemoteSurface {
 public:
  RemoteSurface();
  ~RemoteSurface();
  RemoteSurface(RemoteSurface&&) noexcept;
  RemoteSurface& operator=(RemoteSurface&&) noexcept;
  size_t Bytes() const;
  bool Near(const ContactBox&);
  // ZR1 step 14b: exact disjointness of a fresh cell from every remote physical-face owner whose grown cell box
  // meets it (only for a set gathered with full_cells; the pass-end verifier stays the authority).
  bool Disjoint(const SU2Native3D::Cell&);
  // SURF1A (plan 2.2b), print-only attribution: as Disjoint; when the cell meets only rows added by the flip exchange
  // (ExtendRemoteSurface) and no pass-start row, *exchange_only is set. Same result as Disjoint(cell).
  bool Disjoint(const SU2Native3D::Cell&, bool* exchange_only);
  // Fixtures (SURF1A): the full-cell set of the given physical faces (cell, local face index) of another rank, built
  // as GatherRemoteSurface builds it from the rows it receives (no admission, no collective).
  static RemoteSurface FromFaces(const std::vector<std::pair<SU2Native3D::Cell, unsigned>>& faces, double margin);

 private:
  friend RemoteSurface GatherRemoteSurface(World&, const Owned&, double, MemoryBudget&, size_t, bool, bool);
  friend size_t ExtendRemoteSurface(World&, RemoteSurface&, std::vector<SU2Native3D::Cell>, double, MemoryBudget&,
                                    size_t, bool);
  friend void PrintRemoteSurfaceFields(std::ostream&, const RemoteSurface&);
  struct Data;
  // The sorted rows, their grown boxes and the box tree, from the rows in data_ (the gather's build step).
  void Index(double margin, bool full_cells, size_t rows_boxes);
  std::unique_ptr<Data> data_;
  size_t peak_bytes_ = 0;
  double seconds_gather_ = 0;
};

struct ContactContext {
  LocalContactIndex& index;
  RemoteSurface* remote = nullptr;
};

struct ContactPassAdmission {
  size_t cell_limit, peak_bytes, contact_bytes;
};
ContactPassAdmission AdmittedContactPass(size_t ceiling, size_t fixed, size_t bytes_per_cell);
// The modeled peak of a contact pass with `cells` live cells (the function that AdmittedContactPass bounds).
size_t ContactPassPeak(size_t fixed, size_t cells, size_t bytes_per_cell);
double SurfaceContactMargin(double tolerance);

struct PassContactCheck {
  size_t owner_rows = 0, owner_bytes = 0, peak_bytes = 0;
  size_t verify_cells = 0, verify_candidates = 0, verify_calls = 0;
  double seconds_gather = 0, seconds_verify = 0;
};
// full_cells (ZR1): also keep the grown full-cell box of each row and index those, for RemoteSurface::Disjoint.
RemoteSurface GatherRemoteSurface(World&, const Owned&, double margin, MemoryBudget&, size_t caller, bool report,
                                  bool full_cells = false);
// SURF1A (plan 2.2b), collective: every rank sends the cells that its closure-pass surface flips made and adds the
// cells of the other ranks to its full-cell remote set (as rows with the whole cell as their face box), so the later
// patch screens of the pass read the flipped geometry. Admitted as the gather is (`caller` = the bytes held).
// Returns the number of rows received.
size_t ExtendRemoteSurface(World&, RemoteSurface&, std::vector<SU2Native3D::Cell> made, double margin, MemoryBudget&,
                           size_t caller, bool report);

/*! SURF1A: the two collectives of the closure-pass surface flips, the wedge bound before the sweep (rev 8, plan 2.2a)
 *  and the decision after it (plan 2.2b). Every rank of the closure pass meets each exactly once and in this order:
 *  from its flip stage (Bound, then Decide), or, when the rank failed before that stage, from Settle after the pass
 *  (as "failed"). So a failure on one rank before its flips cannot leave the others in an unmatched collective. */
class FlipDecision {
 public:
  enum : int { NoFlip = 0, Flipped = 1, Failed = 2 };
  FlipDecision(World& world, bool armed) : world_(world), bound_pending_(armed), pending_(armed) {}
  /*! The MAX over the ranks of `wedge` (0 from a failed rank); the same value on every rank. Before Decide. */
  double Bound(bool failed, double wedge);
  /*! The MAX over the ranks of (failed ? Failed : made ? Flipped : NoFlip); the same value on every rank. */
  int Decide(bool failed, bool made);
  /*! A rank that did not reach Bound or Decide joins the missing collectives in order, as failed; a no-op after
   *  Decide or when not armed. */
  void Settle();

 private:
  World& world_;
  bool bound_pending_;
  bool pending_;
};
PassContactCheck VerifyPassContact(World&, const Owned&, MemoryBudget&, size_t caller, bool report);
void PrintRemoteSurfaceFields(std::ostream&, const RemoteSurface&);
void PrintPassContactFields(std::ostream&, const PassContactCheck&);
}  // namespace SU2NativeLocal3D
