"""GB2 lab probe (coordinator order 2026-12-07, after N/SURF1A/gb1/COLLAPSE_BOUND_STUDY.txt; plan: GB2_PLAN.txt).
SCRATCH, never committed. Print-only: the probe records and writes only with options.timings AND SU2_NATIVE_GB2=1; no
decision reads any value it records; it adds no collective, no field to a travelling row and no timer operation.
Written against HEAD production = the build-698 source (the later HEAD commits change no Common / SU2_CFD / UnitTests
file).

Scope: only the WithinTolerance calls of the surface collapse bound (CollapseSurface, Reason::Bound; GB1 site
surface/collapse_bound:W). One Q row per call with the fan (collapse candidate) id, direction, child index, the bound
and allowed values, the face centroid and longest edge, and the split of its time: support search, union queries,
prepared facet builds (and rebuilds of a facet built before = eviction cost), piece selection, scope witness builds
(and rebuilds), traversal, Distance (lower bound) calls, refinements, memo hits, the direct path, the support key
(hash of the facet list of the last union query) and the scope key (hash of the selected pieces). One F row per fan
with a bound call: the final Reason and the Reason of each direction tested. A NATIVE3D_GB2_SUM row per rank has the
same parts over all geometry queries of the recorded window (the eviction cost of the whole core).
The script writes the new header Common/include/adaptation/CNativeGB2Probe3D.hpp and edits eight tracked files:
  native_local/CNativeLocalCore3DCollapse.cpp     the fan (CollapseSurface), the bound call, the tested directions,
                                                  the final Reason at both returns
  native_local/CNativeLocalSurfaceGeometry3D.cpp  WithinTolerance: bound, allowed, the face corners
  CNativeBoundaryParameters3D.cpp                 EntityFaceError: the direct path, the support search seconds
  CNativeAffineReference.cpp                      BoundPhysicalSurface: support key, memo hit; QuerySurfaceUnion:
                                                  union seconds, refinements; at resolution: facet builds, piece
                                                  selection, scope key, scope hit, scope build, traversal, Distance
  native_engine3d/NativeRemeshRun.inc             SetPass at each core pass and before the surface install (99)
  CNativeRemesher3D.cpp, CNativeEngine3D.cpp      the include
  native_engine3d/EngineControl.cpp               Finish at the first stage=length_collapse_exit row (the hand-over)
Files (run folder = rank cwd): gb2_calls_r<rank>.txt (Q rows), gb2_fans_r<rank>.txt (F rows); columns: GB2_PLAN.txt.
Asserts: each tracked file equals HEAD before the edit; each anchor occurs exactly once; the header does not exist.
Usage: apply_gb2.py [--list | --new | --diff] [--root <tree root>]"""
from argparse import ArgumentParser
import difflib
import hashlib
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[6]
A = 'Common/src/adaptation'
L = A + '/native_local'
E = A + '/native_engine3d'
NEW = 'Common/include/adaptation/CNativeGB2Probe3D.hpp'
LOCAL_INCLUDE = '#include "../../../include/adaptation/CNativeGB2Probe3D.hpp"  // GB2 probe (print-only, scratch)\n'
TOP_INCLUDE = '#include "../../include/adaptation/CNativeGB2Probe3D.hpp"  // GB2 probe (print-only, scratch)\n'

HEADER = r"""/*!
 * \file CNativeGB2Probe3D.hpp
 * \brief GB2 print-only probe (scratch; written by N/SURF1A/gb2/apply_gb2.py, removed by gb2_chain.sh, never
 *        committed). Active only with options.timings and SU2_NATIVE_GB2=1, from the first core pass to the hand-over
 *        row (once per process).
 *        A BoundCall (the WithinTolerance call of the surface collapse bound) collects the parts of its time from the
 *        geometry library hooks; a Fan (one CollapseSurface candidate) writes its final Reason. Outside a BoundCall
 *        the hooks add only to the per-process totals of the recorded window. The seen sets of the prepared facet keys
 *        and of the scope keys are kept from the start of the process (SU2_NATIVE_GB2=1), so a build of a key built
 *        before counts as a rebuild (eviction or retention refusal).
 *        No decision reads any value of this header; it adds no collective and no timer operation.
 */
#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace SU2NativeGB2 {
using Clock = std::chrono::steady_clock;

/*! The switch, read once per process (mpirun -x passes it to every rank). */
inline bool Enabled() noexcept {
  static const bool on = [] {
    const char* value = std::getenv("SU2_NATIVE_GB2");
    return value != nullptr && std::strcmp(value, "1") == 0;
  }();
  return on;
}

/*! Parts of the time (seconds). Union holds FacetBuild, Selection, ScopeBuild and Traversal; Traversal holds
 *  Distance; the rebuild parts are subsets of the build parts. */
enum Part : unsigned { Union, FacetBuild, FacetRebuild, Selection, ScopeBuild, ScopeRebuild, Traversal, Distance,
                       SupportSearch, Parts };
enum Count : unsigned { Unions, FacetBuilds, FacetRebuilds, ScopeBuilds, ScopeRebuilds, ScopeHits, Distances,
                        Refinements, MemoHits, DirectPaths, SupportFacets, Counts };
inline const char* const part_names[Parts] = {"union", "facet_build", "facet_rebuild", "selection", "scope_build",
                                              "scope_rebuild", "traversal", "distance", "support_search"};
inline const char* const count_names[Counts] = {"unions", "facet_builds", "facet_rebuilds", "scope_builds",
                                                "scope_rebuilds", "scope_hits", "distances", "refinements",
                                                "memo_hits", "direct_paths", "support_facets"};

inline thread_local bool active = false;    // from the first SetPass to Finish
inline thread_local bool finished = false;  // after the hand-over row
inline thread_local unsigned pass = 0;      // core pass (1 ...), 99 = after the last pass until the hand-over
inline thread_local int rank = 0;
inline thread_local uint64_t fan_sequence = 0;
inline thread_local bool call_open = false;
inline thread_local std::array<double, Parts> call_seconds{}, all_seconds{};
inline thread_local std::array<uint64_t, Counts> call_counts{}, all_counts{};
inline thread_local uint64_t call_support_key = 0, call_scope_key = 0, last_scope_key = 0;
inline thread_local double call_bound = NAN, call_allowed = NAN, call_cx = NAN, call_cy = NAN, call_cz = NAN,
                           call_longest = NAN;
inline thread_local std::unordered_set<uint64_t> seen_facets, seen_scopes;
inline thread_local uint64_t written = 0, dropped = 0, calls = 0, fans = 0, fans_written = 0;

struct CallRecord {
  unsigned pass = 0, direction = 0, child = 0;
  uint64_t fan = 0;
  double seconds = 0, bound = NAN, allowed = NAN, cx = NAN, cy = NAN, cz = NAN, longest = NAN;
  std::array<double, Parts> parts{};
  std::array<uint64_t, Counts> counts{};
  uint64_t support_key = 0, scope_key = 0;
};
struct FanRecord {
  unsigned pass = 0, calls = 0;
  uint64_t fan = 0;
  int reason = -1, first = -1;
  std::array<int, 2> tested{{-9, -9}};  // -9: not tested by test_geometry (refused in preparation or not reached)
};
inline thread_local std::vector<CallRecord> call_records;
inline thread_local std::vector<FanRecord> fan_records;

inline uint64_t Hash(const uint64_t* words, size_t n) noexcept {
  uint64_t hash = 1469598103934665603ULL;
  for (size_t i = 0; i < n; ++i)
    for (unsigned byte = 0; byte < 8; ++byte) {
      hash ^= (words[i] >> (8 * byte)) & 255;
      hash *= 1099511628211ULL;
    }
  return hash;
}
inline double Since(Clock::time_point start) noexcept {
  return std::chrono::duration<double>(Clock::now() - start).count();
}

/*! Adds to the window totals and, inside a bound call, to the call. */
inline void Add(Part part, double seconds) noexcept {
  if (!active) return;
  all_seconds[part] += seconds;
  if (call_open) call_seconds[part] += seconds;
}
inline void Bump(Count count, uint64_t n = 1) noexcept {
  if (!active) return;
  all_counts[count] += n;
  if (call_open) call_counts[count] += n;
}
inline void Seconds(Part part, Clock::time_point start) noexcept {
  if (active) Add(part, Since(start));
}

/*! The time of a scope as one part (and one count). */
class Span {
 public:
  explicit Span(Part part, int count = -1) noexcept : part_(part), count_(count) {
    if (active) {
      on_ = true;
      start_ = Clock::now();
    }
  }
  ~Span() {
    if (!on_) return;
    Add(part_, Since(start_));
    if (count_ >= 0) Bump(static_cast<Count>(count_));
  }
  Span(const Span&) = delete;
  Span& operator=(const Span&) = delete;

 private:
  Part part_;
  int count_;
  bool on_ = false;
  Clock::time_point start_{};
};

/*! A prepared facet build (facet, resolution); a key built before in this process is a rebuild. */
inline void OnFacetBuild(uint64_t facet, uint64_t resolution_bits, Clock::time_point start) noexcept {
  if (!Enabled()) return;
  const double seconds = active ? Since(start) : 0;
  bool rebuild = false;
  try {
    const uint64_t words[2] = {facet, resolution_bits};
    rebuild = !seen_facets.insert(Hash(words, 2)).second;
  } catch (...) {}
  Add(FacetBuild, seconds);
  Bump(FacetBuilds);
  if (rebuild) {
    Add(FacetRebuild, seconds);
    Bump(FacetRebuilds);
  }
}

/*! The scope key of the current union query (selected pieces at one tolerance and resolution). */
inline void ScopeKey(const std::vector<uint64_t>& scope) noexcept {
  if (!Enabled()) return;
  last_scope_key = Hash(scope.data(), scope.size());
  if (call_open) call_scope_key = last_scope_key;
}

/*! A scope witness build (witness::Close and TriangleUnion); a key built before in this process is a rebuild. */
inline void OnScopeBuild(Clock::time_point start) noexcept {
  if (!Enabled()) return;
  const double seconds = active ? Since(start) : 0;
  bool rebuild = false;
  try {
    rebuild = !seen_scopes.insert(last_scope_key).second;
  } catch (...) {}
  Add(ScopeBuild, seconds);
  Bump(ScopeBuilds);
  if (rebuild) {
    Add(ScopeRebuild, seconds);
    Bump(ScopeRebuilds);
  }
}

/*! The support facets of a union query (the last one of the call is kept). */
template <class Ids>
void SupportKey(const Ids& facets) noexcept {
  if (!call_open) return;
  try {
    std::vector<uint64_t> words(facets.begin(), facets.end());
    call_support_key = Hash(words.data(), words.size());
  } catch (...) {}
}

inline void OnSupportSearch(Clock::time_point start, size_t facets) noexcept {
  Seconds(SupportSearch, start);
  Bump(SupportFacets, facets);
}

/*! The result of the bound call: bound, allowed and the face corners. */
template <class Points>
void Result(double bound, double allowed, const Points& points) noexcept {
  if (!call_open) return;
  call_bound = bound;
  call_allowed = allowed;
  call_cx = (points[0].x + points[1].x + points[2].x) / 3;
  call_cy = (points[0].y + points[1].y + points[2].y) / 3;
  call_cz = (points[0].z + points[1].z + points[2].z) / 3;
  double longest = 0;
  for (unsigned a = 0; a < 3; ++a) {
    const auto& p = points[a];
    const auto& q = points[(a + 1) % 3];
    longest = std::max(longest, std::hypot(p.x - q.x, p.y - q.y, p.z - q.z));
  }
  call_longest = longest;
}

/*! One collapse candidate (CollapseSurface). Writes an F row when it had a bound call. */
class Fan {
 public:
  bool on = false;
  uint64_t id = 0;
  unsigned direction = 0, bound_calls = 0;
  std::array<unsigned, 2> children{{0, 0}};

  explicit Fan(bool report) noexcept {
    if (report && active) {
      on = true;
      id = ++fan_sequence;
      ++fans;
    }
  }
  ~Fan() {
    if (on && !ended_) Write(-1);  // left by an exception
  }
  Fan(const Fan&) = delete;
  Fan& operator=(const Fan&) = delete;

  void Tested(unsigned which, int reason) noexcept {
    if (!on || which > 1) return;
    record_.tested[which] = reason;
    if (record_.first < 0) record_.first = int(which);
  }
  template <class Reason>
  Reason End(Reason reason) noexcept {
    if (on && !ended_) Write(static_cast<int>(reason));
    ended_ = true;
    return reason;
  }

 private:
  bool ended_ = false;
  FanRecord record_;

  void Write(int reason) noexcept {
    ended_ = true;
    if (!bound_calls) return;
    record_.pass = pass;
    record_.fan = id;
    record_.reason = reason;
    record_.calls = bound_calls;
    try {
      fan_records.push_back(record_);
    } catch (...) {
      ++dropped;
    }
  }
};

/*! One WithinTolerance call of the collapse bound. */
class BoundCall {
 public:
  explicit BoundCall(Fan& fan) noexcept {
    if (!fan.on || !active || call_open) return;
    on_ = true;
    call_open = true;
    call_seconds = {};
    call_counts = {};
    call_support_key = call_scope_key = 0;
    call_bound = call_allowed = call_cx = call_cy = call_cz = call_longest = NAN;
    record_.pass = pass;
    record_.fan = fan.id;
    record_.direction = fan.direction;
    record_.child = fan.direction < 2 ? fan.children[fan.direction]++ : 0;
    ++fan.bound_calls;
    start_ = Clock::now();
  }
  ~BoundCall() {
    if (!on_) return;
    record_.seconds = Since(start_);
    call_open = false;
    record_.bound = call_bound;
    record_.allowed = call_allowed;
    record_.cx = call_cx;
    record_.cy = call_cy;
    record_.cz = call_cz;
    record_.longest = call_longest;
    record_.parts = call_seconds;
    record_.counts = call_counts;
    record_.support_key = call_support_key;
    record_.scope_key = call_scope_key;
    ++calls;
    try {
      call_records.push_back(record_);
    } catch (...) {
      ++dropped;
    }
  }
  BoundCall(const BoundCall&) = delete;
  BoundCall& operator=(const BoundCall&) = delete;

 private:
  bool on_ = false;
  Clock::time_point start_{};
  CallRecord record_;
};

/*! Appends the records to gb2_calls_r<rank>.txt (Q rows) and gb2_fans_r<rank>.txt (F rows); columns: GB2_PLAN.txt. */
inline void Flush() noexcept {
  char name[64];
  if (!call_records.empty()) {
    std::snprintf(name, sizeof name, "gb2_calls_r%d.txt", rank);
    if (std::FILE* file = std::fopen(name, "a")) {
      for (const auto& r : call_records) {
        int n = std::fprintf(file, "Q %u %llu %u %u %.6g %.9g %.9g %d %.9g %.9g %.9g %.6g", r.pass,
                             (unsigned long long)r.fan, r.direction, r.child, r.seconds, r.bound, r.allowed,
                             std::isfinite(r.bound) ? int(r.bound <= r.allowed) : -1, r.cx, r.cy, r.cz, r.longest);
        for (double s : r.parts) n = n > 0 ? std::fprintf(file, " %.6g", s) : n;
        for (uint64_t c : r.counts) n = n > 0 ? std::fprintf(file, " %llu", (unsigned long long)c) : n;
        if (n > 0)
          n = std::fprintf(file, " %016llx %016llx\n", (unsigned long long)r.support_key,
                           (unsigned long long)r.scope_key);
        if (n > 0)
          ++written;
        else
          ++dropped;
      }
      std::fclose(file);
    } else {
      dropped += call_records.size();
    }
    call_records.clear();
  }
  if (!fan_records.empty()) {
    std::snprintf(name, sizeof name, "gb2_fans_r%d.txt", rank);
    if (std::FILE* file = std::fopen(name, "a")) {
      for (const auto& r : fan_records) {
        if (std::fprintf(file, "F %u %llu %d %d %d %d %u\n", r.pass, (unsigned long long)r.fan, r.reason, r.first,
                         r.tested[0], r.tested[1], r.calls) > 0)
          ++fans_written;
        else
          ++dropped;
      }
      std::fclose(file);
    } else {
      dropped += fan_records.size();
    }
    fan_records.clear();
  }
}

/*! Start of a core pass (or 99: the post-core part); writes the records of the previous part. */
inline void SetPass(bool report, unsigned core_pass, int core_rank) noexcept {
  if (finished || !report || !Enabled()) return;
  if (active) Flush();
  active = true;
  pass = core_pass;
  rank = core_rank;
}

/*! At the hand-over row: write the last records, print the summary row, stop recording (once per process). */
inline void Finish(int world_rank) noexcept {
  Flush();
  active = false;
  finished = true;
  try {
    std::ostringstream out;
    out << "NATIVE3D_GB2_SUM rank=" << world_rank << " calls=" << calls << " written=" << written
        << " dropped=" << dropped << " fans=" << fans << " fans_written=" << fans_written << " last_pass=" << pass
        << std::setprecision(9);
    for (unsigned p = 0; p < Parts; ++p) out << " all_" << part_names[p] << "_s=" << all_seconds[p];
    for (unsigned c = 0; c < Counts; ++c) out << " all_" << count_names[c] << '=' << all_counts[c];
    out << " seen_facets=" << seen_facets.size() << " seen_scopes=" << seen_scopes.size() << '\n';
    std::cout << out.str() << std::flush;
  } catch (...) {}
}
}  // namespace SU2NativeGB2
"""

# ---- collapse fan and bound call (CNativeLocalCore3DCollapse.cpp) -----------------------------------------------------
CERT_LOCAL = '#include "../../../include/adaptation/CNativeGeometryCertificates3D.hpp"\n'
FAN_OLD = """  edge = ById(edge);
  const auto ring = EdgeRing(edge, seed);
"""
FAN_NEW = """  SU2NativeGB2::Fan gb2_fan(report);  // GB2 probe (print-only, scratch): one collapse candidate
""" + FAN_OLD
BOUND_CALL_OLD = """      if (report) ++counters.c_bound_queries;
      return geometry.WithinTolerance(face);
"""
BOUND_CALL_NEW = """      if (report) ++counters.c_bound_queries;
      SU2NativeGB2::BoundCall gb2(gb2_fan);  // GB2 probe (print-only, scratch)
      return geometry.WithinTolerance(face);
"""
TESTED_OLD = """    const auto reason = test_geometry(trial);
"""
TESTED_NEW = """    gb2_fan.direction = i;  // GB2 probe (print-only, scratch)
    const auto reason = test_geometry(trial);
    gb2_fan.Tested(i, static_cast<int>(reason));  // GB2 probe
"""
RETURNS_OLD = """    return Reason::None;
  }
  return (trials[0].failure_order > trials[1].failure_order ? trials[0] : trials[1]).refusal;
"""
RETURNS_NEW = """    return gb2_fan.End(Reason::None);  // GB2 probe: the final Reason (the value is returned unchanged)
  }
  return gb2_fan.End((trials[0].failure_order > trials[1].failure_order ? trials[0] : trials[1]).refusal);
"""

# ---- WithinTolerance (CNativeLocalSurfaceGeometry3D.cpp) ---------------------------------------------------------------
TIMER_LOCAL = '#include "../../../include/adaptation/CNativeTimerTree3D.hpp"\n'
RESULT_OLD = """  return bound <= allowed;
}
"""
RESULT_NEW = """  SU2NativeGB2::Result(bound, allowed, points);  // GB2 probe (print-only, scratch)
  return bound <= allowed;
}
"""

# ---- EntityFaceError (CNativeBoundaryParameters3D.cpp) -------------------------------------------------------------------
TIMER_TOP = '#include "../../include/adaptation/CNativeTimerTree3D.hpp"\n'
DIRECT_OLD = """  if(direct){const auto start=std::chrono::steady_clock::now();double result;
"""
DIRECT_NEW = """  if(direct){SU2NativeGB2::Bump(SU2NativeGB2::DirectPaths);const auto start=std::chrono::steady_clock::now();double result;
"""
SUPPORT_OLD = """  g.RecordSupportQuery(std::chrono::duration<double>(std::chrono::steady_clock::now()-support_start).count(),candidates.size());
"""
SUPPORT_NEW = SUPPORT_OLD + """  SU2NativeGB2::OnSupportSearch(support_start, candidates.size());  // GB2 probe
"""

# ---- union query (CNativeAffineReference.cpp) ---------------------------------------------------------------------------
BOUND_OLD = """  SU2NativeTiming3D::Scope timer(SU2NativeTiming3D::Operation::GeometryBound);
  const double tolerance = tolerances.limit;
"""
BOUND_NEW = BOUND_OLD + """  SU2NativeGB2::SupportKey(facets);  // GB2 probe (print-only, scratch)
"""
HIT_OLD = """      SU2NativeD9::ObserveUnionHit(face_word, wanted);
"""
HIT_NEW = HIT_OLD + """      SU2NativeGB2::Bump(SU2NativeGB2::MemoHits);  // GB2 probe
"""
UNION_OLD = """  const auto start=std::chrono::steady_clock::now();const auto initial_work=budget.work;const bool upper=!include_model&&include_mesh;
"""
UNION_NEW = UNION_OLD + """  SU2NativeGB2::Span gb2_union(SU2NativeGB2::Union, SU2NativeGB2::Unions);  // GB2 probe (print-only, scratch)
"""
REFINE_OLD = """        if(upper){std::lock_guard<std::mutex> lock(geometry_stats->mutex);++geometry_stats->value.upper_refinements;}
"""
REFINE_NEW = REFINE_OLD + """        SU2NativeGB2::Bump(SU2NativeGB2::Refinements);  // GB2 probe
"""
FACET_OLD = """        stats.facet_build_seconds+=std::chrono::duration<double>(std::chrono::steady_clock::now()-leaf_start).count();
"""
FACET_NEW = FACET_OLD + """        SU2NativeGB2::OnFacetBuild(facet, resolution_bits, leaf_start);  // GB2 probe
"""
SCOPE_KEY_OLD = """    const auto scope_found=curved_search->event_scope_keys.find(scope);
"""
SCOPE_KEY_NEW = """    SU2NativeGB2::ScopeKey(scope);  // GB2 probe (print-only, scratch)
""" + SCOPE_KEY_OLD
SELECTION_OLD = """      stats.piece_selection_seconds+=std::chrono::duration<double>(std::chrono::steady_clock::now()-selection_start).count();
"""
SELECTION_NEW = SELECTION_OLD + """      SU2NativeGB2::Seconds(SU2NativeGB2::Selection, selection_start);  // GB2 probe
"""
SCOPE_HIT_OLD = """    if(bool(cached))prepared_model=cached;
"""
SCOPE_HIT_NEW = """    if(bool(cached)){SU2NativeGB2::Bump(SU2NativeGB2::ScopeHits);prepared_model=cached;}  // GB2 probe
"""
SCOPE_BUILD_OLD = """      receipt.success=true;
"""
SCOPE_BUILD_NEW = """      SU2NativeGB2::OnScopeBuild(receipt.start);  // GB2 probe
""" + SCOPE_BUILD_OLD
TRAVERSAL_OLD = """  } traversal{*geometry_stats,budget,budget.work,std::chrono::steady_clock::now()};
"""
TRAVERSAL_NEW = TRAVERSAL_OLD + """  SU2NativeGB2::Span gb2_traversal(SU2NativeGB2::Traversal);  // GB2 probe (print-only, scratch)
"""
DISTANCE_OLD = """        const auto distance=target.Distance(sample(domain,from_model),op);lower=std::max(lower,distance.lower);
"""
DISTANCE_NEW = """        const auto distance=[&]{SU2NativeGB2::Span gb2(SU2NativeGB2::Distance,SU2NativeGB2::Distances);  // GB2 probe
          return target.Distance(sample(domain,from_model),op);}();lower=std::max(lower,distance.lower);
"""

# ---- worker and engine ------------------------------------------------------------------------------------------------
LOOP_OLD = """    for (unsigned pass = 1; pass <= last; ++pass) {
      const double begin = report ? workers.seconds() : 0;
"""
LOOP_NEW = LOOP_OLD + """      SU2NativeGB2::SetPass(report, pass, workers.rank);  // GB2 probe (print-only, scratch): writes the last pass
"""
INSTALL_OLD = """    const bool installed = surface && InstallLocalSurface("""
INSTALL_NEW = """    SU2NativeGB2::SetPass(report, 99, workers.rank);  // GB2 probe (print-only, scratch): post-core part
""" + INSTALL_OLD
STAGE_OLD = """    EngineReports::EmitStageRows(context, stage, p, state, atlas_budget);
  }
  return NotifyStageObserver(context, stage, working);
"""
STAGE_NEW = """    EngineReports::EmitStageRows(context, stage, p, state, atlas_budget);
    // GB2 probe (print-only, scratch): at the hand-over row write the last records and the summary, once per process.
    if (SU2NativeGB2::active && std::strcmp(stage, "length_collapse_exit") == 0) SU2NativeGB2::Finish(world.rank);
  }
  return NotifyStageObserver(context, stage, working);
"""

EDITS = {
    L + '/CNativeLocalCore3DCollapse.cpp': [
        (CERT_LOCAL, CERT_LOCAL + LOCAL_INCLUDE), (FAN_OLD, FAN_NEW), (BOUND_CALL_OLD, BOUND_CALL_NEW),
        (TESTED_OLD, TESTED_NEW), (RETURNS_OLD, RETURNS_NEW)],
    L + '/CNativeLocalSurfaceGeometry3D.cpp': [(TIMER_LOCAL, TIMER_LOCAL + LOCAL_INCLUDE), (RESULT_OLD, RESULT_NEW)],
    A + '/CNativeBoundaryParameters3D.cpp': [
        (TIMER_TOP, TIMER_TOP + TOP_INCLUDE), (DIRECT_OLD, DIRECT_NEW), (SUPPORT_OLD, SUPPORT_NEW)],
    A + '/CNativeAffineReference.cpp': [
        (TIMER_TOP, TIMER_TOP + TOP_INCLUDE), (BOUND_OLD, BOUND_NEW), (HIT_OLD, HIT_NEW), (UNION_OLD, UNION_NEW),
        (REFINE_OLD, REFINE_NEW), (FACET_OLD, FACET_NEW), (SCOPE_KEY_OLD, SCOPE_KEY_NEW),
        (SELECTION_OLD, SELECTION_NEW), (SCOPE_HIT_OLD, SCOPE_HIT_NEW), (SCOPE_BUILD_OLD, SCOPE_BUILD_NEW),
        (TRAVERSAL_OLD, TRAVERSAL_NEW), (DISTANCE_OLD, DISTANCE_NEW)],
    E + '/NativeRemeshRun.inc': [(LOOP_OLD, LOOP_NEW), (INSTALL_OLD, INSTALL_NEW)],
    A + '/CNativeRemesher3D.cpp': [(TIMER_TOP, TIMER_TOP + TOP_INCLUDE)],
    A + '/CNativeEngine3D.cpp': [(TIMER_TOP, TIMER_TOP + TOP_INCLUDE)],
    E + '/EngineControl.cpp': [(STAGE_OLD, STAGE_NEW)],
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def head_text(path):
    return subprocess.run(['git', '-C', str(REPO), 'show', f'HEAD:{path}'], capture_output=True, text=True,
                          check=True).stdout


def edited():
    """{path: (HEAD text, edited text)}; each anchor exactly once, in order."""
    out = {}
    for path, pairs in EDITS.items():
        head = text = head_text(path)
        for old, new in pairs:
            assert text.count(old) == 1, f'{path}: anchor occurs {text.count(old)} times: {old.splitlines()[0]!r}'
            text = text.replace(old, new)
        out[path] = (head, text)
    return out


def main():
    parser = ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--list', action='store_true')
    parser.add_argument('--new', action='store_true')
    parser.add_argument('--diff', action='store_true')
    parser.add_argument('--root', default=str(REPO))
    args = parser.parse_args()
    if args.list:
        print('\n'.join(sorted(EDITS)))
        return 0
    if args.new:
        print(NEW)
        return 0
    files = edited()
    if args.diff:
        for path, (head, text) in files.items():
            sys.stdout.writelines(difflib.unified_diff(head.splitlines(True), text.splitlines(True), f'a/{path}',
                                                       f'b/{path}'))
        sys.stdout.writelines(difflib.unified_diff([], HEADER.splitlines(True), '/dev/null', f'b/{NEW}'))
        return 0
    root = Path(args.root).resolve()
    for path, (head, _) in files.items():
        assert (root / path).read_text() == head, f'{root / path} is not the HEAD file'
    assert not (root / NEW).exists(), f'{root / NEW} exists already'
    for path, (_, text) in files.items():
        (root / path).write_text(text)
    (root / NEW).write_text(HEADER)
    print(f'GB2 applied to {root}: {len(files)} edited files + {NEW} (header sha256 {sha(HEADER.encode())[:16]})')
    for path, (_, text) in sorted(files.items()):
        print(f'  {path} sha256 {sha(text.encode())[:16]}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
