/*!
 * \file CNativeNP1Probe3D.hpp
 * \brief NP1 print-only probe, geometry part (scratch; copied into Common/include/adaptation by N/NP1/apply_np1.py and
 *        removed by np1_chain.sh, never committed).
 *        Records only when SU2_NATIVE_NP1=1 AND a timer session is live on this thread (options.timings: the timer
 *        tree keeps current_frame null when timings are off). No decision reads any value of this header; it adds no
 *        timer operation and no field to a travelling row; all state is thread_local.
 *        Buckets: the context of the geometry query (collapse-bound WithinTolerance, patch WithinTolerance, final
 *        proof, other). Constructions (ADT tree, BuildPlanes, FinitePlaneReference, PlanarReference) made OUTSIDE a
 *        scope-witness build go to the bucket construct_outside_scope.
 */
#pragma once
#include "CNativeTimerTree3D.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_set>

namespace SU2NativeNP1 {
using Clock = std::chrono::steady_clock;

/*! The switch, read once per process (mpirun -x passes it to every rank). */
inline bool Switch() noexcept {
  static const bool on = [] {
    const char* value = std::getenv("SU2_NATIVE_NP1");
    return value != nullptr && std::strcmp(value, "1") == 0;
  }();
  return on;
}
/*! Recording needs the switch and a live timer session on this thread (options.timings). */
inline bool On() noexcept { return Switch() && SU2NativeTiming3D::current_frame != nullptr; }
inline double Since(Clock::time_point start) noexcept {
  return std::chrono::duration<double>(Clock::now() - start).count();
}
inline Clock::time_point Now() noexcept { return On() ? Clock::now() : Clock::time_point{}; }

enum Bucket : unsigned { Other, CollapseBound, PatchBound, Proof, OutsideScope, Buckets };
inline const char* const bucket_names[Buckets] = {"other", "collapse_bound", "patch_bound", "proof",
                                                  "construct_outside_scope"};

enum Part : unsigned {
  WtTotal, ProofFace, ScopeTotal, Close, UnionCtor, Tree, Planes, Fpr, Vpg, PrCtor, PrValidate, PrConvex, PrNonconvex,
  TraversalTotal, Upper, SeedUpper, SeedDistance, SeedOther, CandUpper, CandDistance, CandOther, PlaneBound,
  DistanceLB, Parts};
inline const char* const part_names[Parts] = {
  "wt", "proof_face", "scope_build", "close", "union_ctor", "tree", "build_planes", "fpr_ctor", "vpg", "pr_ctor",
  "pr_validate", "pr_convex", "pr_nonconvex", "traversal", "upper", "seed_upper", "seed_distance", "seed_other",
  "cand_upper", "cand_distance", "cand_other", "plane_bound", "distance_lb"};
enum Count : unsigned {
  WtCalls, ProofFaces, ScopeBuilds, CloseIn, CloseOut, UnionCtors, UnionTriangles, Trees, PlanesCalls, PlaneGroups,
  PlaneAccepted, PlaneInvalid, PlaneRefused, PlaneTrimmed, FprCalls, FprThrows, PrCalls, PrComponents, PrConvexWork,
  PrNonconvexRuns, PrNonconvexPairs, Traversals, Nodes, UpperCalls, SeedUpperCalls, SeedDistanceCalls, SeedOtherCalls,
  CandUpperCalls, CandDistanceCalls, CandOtherCalls, CandResults, PlaneBoundCalls, TdUpper, TdDistance, TdOther,
  MemoCalls, MemoDistinct, MemoOverflow, DistanceLBCalls, Counts};
inline const char* const count_names[Counts] = {
  "wt_calls", "proof_faces", "scope_builds", "close_in", "close_out", "union_ctors", "union_triangles", "trees",
  "build_planes_calls", "plane_groups", "plane_accepted", "plane_invalid", "plane_refused", "plane_trimmed",
  "fpr_calls", "fpr_throws", "pr_calls", "pr_components", "pr_convex_work", "pr_nonconvex_runs",
  "pr_nonconvex_pairs", "traversals", "nodes", "upper_calls", "seed_upper_calls", "seed_distance_calls",
  "seed_other_calls", "cand_upper_calls", "cand_distance_calls", "cand_other_calls", "cand_results",
  "plane_bound_calls", "tdist_upper", "tdist_distance", "tdist_other", "memo_calls", "memo_distinct", "memo_overflow",
  "distance_lb_calls"};

inline thread_local unsigned context = Other;
inline thread_local bool collapse_site = false, in_scope = false, in_planes = false, in_traversal = false,
                         in_upper = false;
inline thread_local std::array<std::array<double, Parts>, Buckets> seconds{};
inline thread_local std::array<std::array<uint64_t, Counts>, Buckets> counts{};
inline thread_local std::unordered_set<uint64_t> memo;
constexpr size_t memo_cap = size_t(1) << 22;

inline unsigned BucketOf(bool construction) noexcept { return construction && !in_scope ? OutsideScope : context; }
inline void Bump(Count count, uint64_t n = 1, bool construction = false) noexcept {
  if (On()) counts[BucketOf(construction)][count] += n;
}

/*! Restores a thread_local flag or value at scope exit. */
template <class T>
class Keep {
 public:
  Keep(T& slot, T value) noexcept : slot_(slot), saved_(slot) { slot_ = value; }
  ~Keep() { slot_ = saved_; }
  Keep(const Keep&) = delete;
  Keep& operator=(const Keep&) = delete;

 private:
  T& slot_;
  T saved_;
};

/*! Times a scope as one part (and one count) in the bucket of its start. */
class Span {
 public:
  explicit Span(Part part, int count = -1, bool construction = false, bool planes_only = false) noexcept {
    if (!On() || (planes_only && !in_planes)) return;
    on_ = true;
    part_ = part;
    count_ = count;
    bucket_ = BucketOf(construction);
    exceptions_ = std::uncaught_exceptions();
    start_ = Clock::now();
  }
  ~Span() {
    if (!on_) return;
    seconds[bucket_][part_] += Since(start_);
    if (count_ >= 0) ++counts[bucket_][count_];
    if (part_ == Fpr && std::uncaught_exceptions() > exceptions_) ++counts[bucket_][FprThrows];
  }
  Span(const Span&) = delete;
  Span& operator=(const Span&) = delete;

 private:
  bool on_ = false;
  Part part_ = WtTotal;
  int count_ = -1, exceptions_ = 0;
  unsigned bucket_ = Other;
  Clock::time_point start_{};
};

/*! The collapse call site of WithinTolerance (CNativeLocalCore3DCollapse.cpp). */
class CollapseSite {
 public:
  CollapseSite() noexcept : keep_(collapse_site, true) {}

 private:
  Keep<bool> keep_;
};

/*! One StateSurfaceGeometry::WithinTolerance call: its context and its time. */
class BoundScope {
 public:
  BoundScope() noexcept : keep_(context, collapse_site ? unsigned(CollapseBound) : unsigned(PatchBound)),
                          span_(WtTotal, WtCalls) {}

 private:
  Keep<unsigned> keep_;
  Span span_;
};

/*! One scope-witness build (witness::Close, TriangleUnion with its tree and planes). */
class ScopeBuild {
 public:
  ScopeBuild() noexcept : keep_(in_scope, true), span_(ScopeTotal, ScopeBuilds) {}

 private:
  Keep<bool> keep_;
  Span span_;
};

/*! TriangleUnion::BuildPlanes. */
class PlanesScope {
 public:
  PlanesScope() noexcept : span_(Planes, PlanesCalls, true), keep_(in_planes, true) {}

 private:
  Span span_;
  Keep<bool> keep_;
};

/*! One traversal (the two directed bound searches of one union query at one resolution). */
class TraversalScope {
 public:
  TraversalScope() noexcept : keep_(in_traversal, true), span_(TraversalTotal, Traversals) {
    on_ = On();
    if (on_) Reset();
  }
  ~TraversalScope() {
    if (!on_) return;
    counts[context][MemoDistinct] += memo.size();
    Reset();
  }
  TraversalScope(const TraversalScope&) = delete;
  TraversalScope& operator=(const TraversalScope&) = delete;

 private:
  static void Reset() noexcept {
    if (memo.bucket_count() > (size_t(1) << 16)) std::unordered_set<uint64_t>().swap(memo);
    else memo.clear();
  }
  Keep<bool> keep_;
  Span span_;
  bool on_ = false;
};

/*! TriangleUnion::Upper (the witness upper bound of one domain hull). */
class UpperScope {
 public:
  UpperScope() noexcept : keep_(in_upper, true), span_(Upper, UpperCalls) {}

 private:
  Keep<bool> keep_;
  Span span_;
};

/*! TriangleUnion::Seed (one nearest-element tree query). */
class SeedScope {
 public:
  SeedScope() noexcept
      : span_(!in_traversal ? SeedOther : in_upper ? SeedUpper : SeedDistance,
              !in_traversal ? SeedOtherCalls : in_upper ? SeedUpperCalls : SeedDistanceCalls) {}

 private:
  Span span_;
};

/*! TriangleUnion::Candidates (one box tree query); adds the candidate count at exit. */
template <class Vector>
class CandScope {
 public:
  explicit CandScope(const Vector& found) noexcept
      : found_(found), span_(!in_traversal ? CandOther : in_upper ? CandUpper : CandDistance,
                             !in_traversal ? CandOtherCalls : in_upper ? CandUpperCalls : CandDistanceCalls) {}
  ~CandScope() {
    if (On()) counts[context][CandResults] += found_.size();
  }
  CandScope(const CandScope&) = delete;
  CandScope& operator=(const CandScope&) = delete;

 private:
  const Vector& found_;
  Span span_;
};

inline uint64_t Mix(uint64_t hash, uint64_t word) noexcept {
  uint64_t z = hash ^ (word + 0x9E3779B97F4A7C15ULL + (hash << 6) + (hash >> 2));
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}
/*! The 80 significant bits of an x87 long double (the padding bytes are not part of the value). */
inline uint64_t MixLong(uint64_t hash, long double value) noexcept {
  static_assert(sizeof(long double) >= 10, "x87 extended long double expected");
  unsigned char bytes[16] = {};
  std::memcpy(bytes, &value, 10);
  uint64_t low = 0, high = 0;
  std::memcpy(&low, bytes, 8);
  std::memcpy(&high, bytes + 8, 2);
  return Mix(Mix(hash, low), high);
}

/*! One TriangleDistance call: its count by caller and, inside a traversal, its (point bits, triangle) pair. */
template <class Box>
void OnTriangleDistance(const Box& point, const void* triangle) noexcept {
  if (!On()) return;
  auto& row = counts[context];
  if (!in_traversal) {
    ++row[TdOther];
    return;
  }
  ++row[in_upper ? TdUpper : TdDistance];
  ++row[MemoCalls];
  if (memo.size() >= memo_cap) {
    ++row[MemoOverflow];
    return;
  }
  uint64_t hash = Mix(0x243F6A8885A308D3ULL, reinterpret_cast<uintptr_t>(triangle));
  for (const auto& range : point) hash = MixLong(MixLong(hash, range.lo), range.hi);
  try {
    memo.insert(hash);
  } catch (...) {
    ++row[MemoOverflow];
  }
}

inline void AddPart(Part part, Clock::time_point start, bool construction = false, bool planes_only = false) noexcept {
  if (!On() || (planes_only && !in_planes)) return;
  seconds[BucketOf(construction)][part] += Since(start);
}
inline void OnClose(Clock::time_point start, size_t input, size_t output) noexcept {
  if (!On()) return;
  AddPart(Close, start, true);
  Bump(CloseIn, input, true);
  Bump(CloseOut, output, true);
}
inline void OnUnionCtor(Clock::time_point start, size_t triangles) noexcept {
  if (!On()) return;
  AddPart(UnionCtor, start, true);
  Bump(UnionCtors, 1, true);
  Bump(UnionTriangles, triangles, true);
}
inline void OnPlanes(size_t groups, size_t accepted, size_t invalid, size_t refused, size_t trimmed) noexcept {
  if (!On()) return;
  Bump(PlaneGroups, groups, true);
  Bump(PlaneAccepted, accepted, true);
  Bump(PlaneInvalid, invalid, true);
  Bump(PlaneRefused, refused, true);
  Bump(PlaneTrimmed, trimmed, true);
}
/*! PlanarReference constructor segments (recorded only inside BuildPlanes). */
inline void OnValidate(Clock::time_point start) noexcept { AddPart(PrValidate, start, true, true); }
inline void OnConvex(Clock::time_point start, size_t border, size_t vertices) noexcept {
  if (!On() || !in_planes) return;
  AddPart(PrConvex, start, true, true);
  Bump(PrComponents, 1, true);
  Bump(PrConvexWork, uint64_t(border) * vertices, true);
}
inline void OnNonconvex(Clock::time_point start, bool ran, size_t border) noexcept {
  if (!On() || !in_planes) return;
  AddPart(PrNonconvex, start, true, true);
  if (!ran) return;
  Bump(PrNonconvexRuns, 1, true);
  Bump(PrNonconvexPairs, uint64_t(border) * (border > 0 ? border - 1 : 0) / 2, true);
}

/*! One NATIVE3D_NP1_GEOM row per bucket with every part and count (cumulative from the process start). */
inline void PrintGeometry(int rank, const char* at) noexcept {
  if (!On()) return;
  try {
    std::ostringstream out;
    out.precision(9);
    for (unsigned b = 0; b < Buckets; ++b) {
      out << "NATIVE3D_NP1_GEOM rank=" << rank << " at=" << at << " bucket=" << bucket_names[b];
      for (unsigned p = 0; p < Parts; ++p) out << ' ' << part_names[p] << "_s=" << seconds[b][p];
      for (unsigned c = 0; c < Counts; ++c) out << ' ' << count_names[c] << '=' << counts[b][c];
      out << '\n';
    }
    std::cout << out.str() << std::flush;
  } catch (...) {}
}
}  // namespace SU2NativeNP1
