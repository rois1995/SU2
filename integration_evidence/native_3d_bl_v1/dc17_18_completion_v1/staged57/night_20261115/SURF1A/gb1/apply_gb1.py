"""GB1 lab probe (coordinator order 2026-12-07, after N/SURF1A/PROFILE_698.txt; plan: GB1_PLAN.txt). SCRATCH, never
committed. Print-only: the probe records and writes only with options.timings AND SU2_NATIVE_GB1=1; no decision reads
any value it records; it adds no collective, no field to a travelling row and no timer operation. Written against HEAD
production = the build-698 source (SURF1A, ecf24bbce5; the later HEAD commits change no Common / SU2_CFD / UnitTests file).

It measures the core's old-engine geometry query (timer row construction|geometry_bound): one record per OUTERMOST
query call (a query inside a query belongs to the outer one), with its caller path, cost and memo counts.
The script writes the new header Common/include/adaptation/CNativeGB1Probe3D.hpp and edits eleven tracked files:
  query entries (one record per outermost call; the face or edge, its centroid, longest edge and tolerance)
    native_local/CNativeLocalSurfaceGeometry3D.cpp  Samples 'S', Chord 'C', Place 'P', WithinTolerance 'W'
    CNativeAffineReference.cpp      BoundPhysicalSurface 'B' (an entry only when no other entry is open); the memo
                                    hit, the miss (seconds and work of the computed query) and the two bypasses
    CNativeBoundaryParameters3D.cpp EntityFaceError 'E' (an entry only when no other entry is open); the direct path
  caller tags (a stack; the record keeps the tags joined by '/')
    native_local/CNativeLocalCore3DPass.cpp     RunPass steps: flips, port1, quality, patch, surface, length, repair, cap
    native_local/CNativeLocalCore3DSurface.cpp  SurfaceLength 'L', SurfaceDistance 'D'; split_place, distance_samples,
                                                distance_chord
    native_local/CNativeLocalCore3DSurfaceFlips.inc  flip_far
    native_local/CNativeLocalCore3DCollapse.cpp collapse_samples, collapse_bound
    native_local/CNativeLocalCore3DPatch.cpp    patch_seed, patch_old, patch_new, off, excess
  worker native_engine3d/NativeRemeshRun.inc    SetPass at the start of each core pass (writes the records of the
                                                previous pass), the physical faces of each pass mesh (A rows), the
                                                post-core part (pass 99) before the surface install
         CNativeRemesher3D.cpp                  the include
  engine CNativeEngine3D.cpp                    the include (unity TU: EngineControl.cpp)
         native_engine3d/EngineControl.cpp      at the first stage=length_collapse_exit row (the hand-over): write the
                                                last records, print NATIVE3D_GB1_SUM, stop recording
Files (in the run folder): gb1_calls_r<rank>.txt (Q rows), gb1_faces_r<rank>.txt (A rows); columns: GB1_PLAN.txt.
Asserts: each tracked file equals HEAD before the edit (read from this repository); each anchor occurs exactly once;
the header does not exist. Nothing is written before every check passed.
Usage: apply_gb1.py [--list | --new | --diff] [--root <tree root>]
  --list  the edited tracked files;  --new  the added header;  --diff  print the edits as unified diffs, write nothing;
  --root  apply to another tree (the dry check)."""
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
NEW = 'Common/include/adaptation/CNativeGB1Probe3D.hpp'
LOCAL_INCLUDE = '#include "../../../include/adaptation/CNativeGB1Probe3D.hpp"  // GB1 probe (print-only, scratch)\n'
TOP_INCLUDE = '#include "../../include/adaptation/CNativeGB1Probe3D.hpp"  // GB1 probe (print-only, scratch)\n'

HEADER = r"""/*!
 * \file CNativeGB1Probe3D.hpp
 * \brief GB1 print-only probe (scratch; written by N/SURF1A/gb1/apply_gb1.py, removed by gb1_chain.sh, never
 *        committed). Active only with options.timings and SU2_NATIVE_GB1=1, from the first core pass to the hand-over
 *        row (once per process).
 *        One record per outermost geometry query call (entries S / C / P / W of the local surface geometry, B / E when
 *        no other entry is open): pass, caller path (the tag stack), seconds, atlas work, memo hits / misses /
 *        bypasses, direct face queries, the seconds and work of the computed misses, the face or edge keys, centroid,
 *        longest edge and tolerance. SetPass writes the records of the previous pass to gb1_calls_r<rank>.txt;
 *        DumpFaces writes the physical faces of each pass mesh to gb1_faces_r<rank>.txt.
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
#include <tuple>
#include <utility>
#include <vector>

namespace SU2NativeGB1 {
using Clock = std::chrono::steady_clock;
using Corner = std::pair<uint64_t, std::array<double, 3>>;

/*! The switch, read once per process (mpirun -x passes it to every rank). */
inline bool Enabled() noexcept {
  static const bool on = [] {
    const char* value = std::getenv("SU2_NATIVE_GB1");
    return value != nullptr && std::strcmp(value, "1") == 0;
  }();
  return on;
}

inline thread_local bool active = false;    // from the first SetPass to Finish
inline thread_local bool finished = false;  // after the hand-over row
inline thread_local unsigned pass = 0;      // core pass (1 ...), 99 = after the last pass until the hand-over
inline thread_local int rank = 0;
inline thread_local std::array<const char*, 8> tags{};
inline thread_local unsigned tag_depth = 0;
inline thread_local unsigned call_depth = 0;  // open entries; only the outermost one records
enum Count : unsigned { Hit, Miss, Bypass, Direct, Counts };
inline thread_local std::array<uint64_t, Counts> counts{};
inline thread_local double miss_seconds = 0;
inline thread_local uint64_t miss_work = 0;
inline thread_local std::vector<std::string> paths;
inline thread_local uint64_t recorded = 0, written = 0, dropped = 0, face_rows = 0;
inline thread_local double recorded_seconds = 0;

struct Record {
  unsigned pass = 0;
  char entry = '?';
  uint16_t path = 0;
  double seconds = 0, miss_seconds = 0;
  uint64_t work = 0, miss_work = 0;
  std::array<uint64_t, Counts> counts{};
  uint64_t id_key = 0, exact_key = 0;
  double cx = NAN, cy = NAN, cz = NAN, longest = NAN, tolerance = NAN;
};
inline thread_local std::vector<Record> records;

inline uint64_t Bits(double value) noexcept {
  uint64_t bits;
  std::memcpy(&bits, &value, sizeof bits);
  return bits;
}

inline void Mix(uint64_t& hash, uint64_t word) noexcept {
  for (unsigned byte = 0; byte < 8; ++byte) {
    hash ^= (word >> (8 * byte)) & 255;
    hash *= 1099511628211ULL;
  }
}

/*! The tag stack joined by '/', interned; "-" outside every tag. */
inline uint16_t CurrentPath() {
  std::string name;
  for (unsigned i = 0; i < tag_depth; ++i) {
    if (i) name += '/';
    name += tags[i];
  }
  if (name.empty()) name = "-";
  for (size_t i = 0; i < paths.size(); ++i)
    if (paths[i] == name) return uint16_t(i);
  paths.push_back(name);
  return uint16_t(paths.size() - 1);
}

/*! A caller tag for the scope of this object (no effect when the probe is off). */
class Tag {
 public:
  explicit Tag(const char* name) noexcept {
    if (active && tag_depth < tags.size()) {
      tags[tag_depth++] = name;
      pushed_ = true;
    }
  }
  ~Tag() {
    if (pushed_) --tag_depth;
  }
  Tag(const Tag&) = delete;
  Tag& operator=(const Tag&) = delete;

 private:
  bool pushed_ = false;
};

/*! Memo and path counts of the open outermost call. */
inline void Note(Count count) noexcept {
  if (call_depth) ++counts[count];
}
inline Clock::time_point MissStart() noexcept { return call_depth ? Clock::now() : Clock::time_point{}; }
inline void MissEnd(Clock::time_point start, uint64_t work) noexcept {
  if (!call_depth || start == Clock::time_point{}) return;
  ++counts[Miss];
  miss_seconds += std::chrono::duration<double>(Clock::now() - start).count();
  miss_work += work;
}

/*! One query entry. The outermost open entry keeps one record; the clock starts after the probe's own lookups. */
class Call {
 public:
  bool outer = false;

  Call(char entry, const size_t* work) noexcept {
    if (!active) return;
    entered_ = true;
    if (call_depth++ > 0) return;
    try {
      record_.pass = pass;
      record_.entry = entry;
      record_.path = CurrentPath();
      outer = true;
    } catch (...) {
      ++dropped;
      return;
    }
    work_ = work;
    work_start_ = work ? *work : 0;
    counts = {};
    miss_seconds = 0;
    miss_work = 0;
    start_ = Clock::now();
  }

  ~Call() {
    if (!entered_) return;
    --call_depth;
    if (!outer) return;
    record_.seconds = std::chrono::duration<double>(Clock::now() - start_).count();
    record_.work = work_ ? uint64_t(*work_ - work_start_) : 0;
    record_.counts = counts;
    record_.miss_seconds = miss_seconds;
    record_.miss_work = miss_work;
    try {
      records.push_back(record_);
      ++recorded;
      recorded_seconds += record_.seconds;
    } catch (...) {
      ++dropped;
    }
  }
  Call(const Call&) = delete;
  Call& operator=(const Call&) = delete;

  /*! A face given by three point ids; find(id) returns the point (node.p) or null. */
  template <class Ids, class Find, class Tolerance>
  void FaceIds(const Ids& ids, uint64_t facet, Find find, Tolerance tolerance) noexcept {
    try {
      std::array<Corner, 3> corners;
      for (unsigned k = 0; k < 3; ++k) {
        corners[k].first = uint64_t(ids[k]);
        const auto* point = find(ids[k]);
        corners[k].second = point ? std::array<double, 3>{point->node.p.x, point->node.p.y, point->node.p.z}
                                  : std::array<double, 3>{NAN, NAN, NAN};
      }
      Describe(corners.data(), 3, facet, true);
      record_.tolerance = tolerance();
    } catch (...) {}
    start_ = Clock::now();
  }

  /*! An edge given by its two end nodes (id, p). */
  template <class Nodes, class Tolerance>
  void EdgeEnds(const Nodes& ends, uint64_t facet, Tolerance tolerance) noexcept {
    try {
      std::array<Corner, 2> corners;
      for (unsigned k = 0; k < 2; ++k)
        corners[k] = {uint64_t(ends[k].id), {ends[k].p.x, ends[k].p.y, ends[k].p.z}};
      Describe(corners.data(), 2, facet, true);
      record_.tolerance = tolerance();
    } catch (...) {}
    start_ = Clock::now();
  }

  /*! A triangle given by coordinates only (no ids). */
  template <class Points>
  void Coordinates(const Points* points, uint64_t facet, double tolerance) noexcept {
    try {
      if (points) {
        std::array<Corner, 3> corners;
        for (unsigned k = 0; k < 3; ++k) corners[k] = {0, {(*points)[k].x, (*points)[k].y, (*points)[k].z}};
        Describe(corners.data(), 3, facet, false);
      }
      record_.tolerance = tolerance;
    } catch (...) {}
    start_ = Clock::now();
  }

 private:
  bool entered_ = false;
  const size_t* work_ = nullptr;
  size_t work_start_ = 0;
  Clock::time_point start_{};
  Record record_;

  /*! Keys (by ids: entry, facet, sorted ids; exact: also the coordinate bits), centroid and longest edge. */
  void Describe(Corner* corners, unsigned n, uint64_t facet, bool by_id) {
    std::sort(corners, corners + n, [by_id](const Corner& a, const Corner& b) {
      if (by_id) return a.first < b.first;
      return std::make_tuple(Bits(a.second[0]), Bits(a.second[1]), Bits(a.second[2])) <
             std::make_tuple(Bits(b.second[0]), Bits(b.second[1]), Bits(b.second[2]));
    });
    uint64_t id_key = 1469598103934665603ULL, exact_key = id_key;
    Mix(id_key, uint64_t(record_.entry));
    Mix(id_key, facet);
    Mix(exact_key, uint64_t(record_.entry));
    Mix(exact_key, facet);
    std::array<double, 3> sum{0, 0, 0};
    for (unsigned k = 0; k < n; ++k) {
      Mix(id_key, corners[k].first);
      Mix(exact_key, corners[k].first);
      for (unsigned j = 0; j < 3; ++j) {
        Mix(exact_key, Bits(corners[k].second[j]));
        sum[j] += corners[k].second[j];
      }
    }
    record_.id_key = by_id ? id_key : 0;
    record_.exact_key = exact_key;
    record_.cx = sum[0] / n;
    record_.cy = sum[1] / n;
    record_.cz = sum[2] / n;
    double longest = 0;
    for (unsigned a = 0; a < n; ++a)
      for (unsigned b = a + 1; b < n; ++b)
        longest = std::max(longest, std::hypot(corners[a].second[0] - corners[b].second[0],
                                               corners[a].second[1] - corners[b].second[1],
                                               corners[a].second[2] - corners[b].second[2]));
    record_.longest = longest;
  }
};

/*! Appends the records to gb1_calls_r<rank>.txt (Q rows; columns: GB1_PLAN.txt) and clears them. */
inline void Flush() noexcept {
  if (records.empty()) return;
  char name[64];
  std::snprintf(name, sizeof name, "gb1_calls_r%d.txt", rank);
  std::FILE* file = std::fopen(name, "a");
  if (!file) {
    dropped += records.size();
    records.clear();
    return;
  }
  for (const auto& r : records) {
    const char* path = r.path < paths.size() ? paths[r.path].c_str() : "?";
    const int n = std::fprintf(
        file, "Q %u %c %s %.6g %llu %llu %llu %llu %llu %.6g %llu %016llx %016llx %.9g %.9g %.9g %.6g %.6g\n", r.pass,
        r.entry, path, r.seconds, (unsigned long long)r.work, (unsigned long long)r.counts[Hit],
        (unsigned long long)r.counts[Miss], (unsigned long long)r.counts[Bypass], (unsigned long long)r.counts[Direct],
        r.miss_seconds, (unsigned long long)r.miss_work, (unsigned long long)r.id_key,
        (unsigned long long)r.exact_key, r.cx, r.cy, r.cz, r.longest, r.tolerance);
    if (n > 0)
      ++written;
    else
      ++dropped;
  }
  std::fclose(file);
  records.clear();
}

/*! Start of a core pass (or 99: the post-core part); writes the records of the previous part. */
inline void SetPass(bool report, unsigned core_pass, int core_rank) noexcept {
  if (finished || !report || !Enabled()) return;
  if (active) Flush();
  active = true;
  pass = core_pass;
  rank = core_rank;
}

/*! The physical faces of a pass mesh (A rows: pass, sorted ids, centroid, longest edge, border flag). */
template <class Mesh, class Neighbor>
void DumpFaces(const Mesh& mesh, Neighbor physical) noexcept {
  if (!active) return;
  try {
    char name[64];
    std::snprintf(name, sizeof name, "gb1_faces_r%d.txt", rank);
    std::FILE* file = std::fopen(name, "a");
    if (!file) return;
    const auto& points = mesh.Points();
    for (const auto& cell : mesh.Cells()) {
      if (!cell.live) continue;
      for (unsigned k = 0; k < 4; ++k) {
        if (cell.neighbors[k] != physical) continue;
        std::array<Corner, 3> corners;
        bool border = false;
        unsigned n = 0;
        for (unsigned j = 0; j < 4; ++j) {
          if (j == k) continue;
          const auto& point = points[cell.vertices[j]];
          corners[n++] = {uint64_t(point.node.id), {point.node.p.x, point.node.p.y, point.node.p.z}};
          border = border || point.border;
        }
        std::sort(corners.begin(), corners.end(), [](const Corner& a, const Corner& b) { return a.first < b.first; });
        double longest = 0;
        for (unsigned a = 0; a < 3; ++a)
          for (unsigned b = a + 1; b < 3; ++b)
            longest = std::max(longest, std::hypot(corners[a].second[0] - corners[b].second[0],
                                                   corners[a].second[1] - corners[b].second[1],
                                                   corners[a].second[2] - corners[b].second[2]));
        std::fprintf(file, "A %u %llu %llu %llu %.9g %.9g %.9g %.6g %d\n", pass, (unsigned long long)corners[0].first,
                     (unsigned long long)corners[1].first, (unsigned long long)corners[2].first,
                     (corners[0].second[0] + corners[1].second[0] + corners[2].second[0]) / 3,
                     (corners[0].second[1] + corners[1].second[1] + corners[2].second[1]) / 3,
                     (corners[0].second[2] + corners[1].second[2] + corners[2].second[2]) / 3, longest, int(border));
        ++face_rows;
      }
    }
    std::fclose(file);
  } catch (...) {}
}

/*! At the hand-over row: write the last records, print the summary row, stop recording (once per process). */
inline void Finish(int world_rank) noexcept {
  Flush();
  active = false;
  finished = true;
  try {
    std::ostringstream out;
    out << "NATIVE3D_GB1_SUM rank=" << world_rank << " calls=" << recorded << " written=" << written
        << " dropped=" << dropped << " seconds=" << std::setprecision(9) << recorded_seconds
        << " face_rows=" << face_rows << " last_pass=" << pass << " paths=" << paths.size() << '\n';
    std::cout << out.str() << std::flush;
  } catch (...) {}
}
}  // namespace SU2NativeGB1
"""

# ---- query entries ----------------------------------------------------------------------------------------------------
SAMPLES_OLD = """SurfaceSamples StateSurfaceGeometry::Samples(const SurfaceFace& face) {
  Scope timing(Operation::GeometryBound);
"""
SAMPLES_NEW = SAMPLES_OLD + """  SU2NativeGB1::Call gb1('S', &impl_->budget.work);  // GB1 probe (print-only, scratch)
  if (gb1.outer)
    gb1.FaceIds(face.v, face.facet, [&](Id id) { return impl_->Find(id); }, [&] { return Tolerance(face.facet); });
"""
CHORD_OLD = """std::optional<double> StateSurfaceGeometry::Chord(const std::array<Node, 2>& ends) {
  Scope timing(Operation::GeometryBound);
"""
CHORD_NEW = CHORD_OLD + """  SU2NativeGB1::Call gb1('C', &impl_->budget.work);  // GB1 probe (print-only, scratch)
  if (gb1.outer) gb1.EdgeEnds(ends, 0, [&] { return Tolerance(); });
"""
PLACE_OLD = """                                               const std::array<SurfaceFace, 2>& parents, Id id) {
  Scope timing(Operation::GeometryBound);
"""
PLACE_NEW = PLACE_OLD + """  SU2NativeGB1::Call gb1('P', &impl_->budget.work);  // GB1 probe (print-only, scratch)
  if (gb1.outer) gb1.EdgeEnds(ends, parents[0].facet, [&] { return Tolerance(parents[0].facet); });
"""
WITHIN_OLD = """bool StateSurfaceGeometry::WithinTolerance(const SurfaceFace& face) {
  Scope timing(Operation::GeometryBound);
"""
WITHIN_NEW = WITHIN_OLD + """  SU2NativeGB1::Call gb1('W', &impl_->budget.work);  // GB1 probe (print-only, scratch)
  if (gb1.outer)
    gb1.FaceIds(face.v, face.facet, [&](Id id) { return impl_->Find(id); }, [&] { return Tolerance(face.facet); });
"""

BOUND_OLD = """  SU2NativeTiming3D::Scope timer(SU2NativeTiming3D::Operation::GeometryBound);
  const double tolerance = tolerances.limit;
"""
BOUND_NEW = BOUND_OLD + """  SU2NativeGB1::Call gb1('B', &budget.work);  // GB1 probe (print-only, scratch): an entry only when none is open
  if (gb1.outer) gb1.Coordinates(physical.empty() ? nullptr : &physical.front(), facets.empty() ? 0 : facets.front(),
                                 tolerance);
"""
BYPASS1_OLD = """  if (transfer_memory::Add(budget.caller_bytes, canonical_bytes) > budget.maximum_bytes) {
    SU2NativeD9::ObserveUnionBypass();
"""
BYPASS1_NEW = BYPASS1_OLD + """    SU2NativeGB1::Note(SU2NativeGB1::Bypass);  // GB1 probe
"""
BYPASS2_OLD = """      transfer_memory::Add(budget.caller_bytes, temporary) > budget.maximum_bytes) {
    SU2NativeD9::ObserveUnionBypass();
"""
BYPASS2_NEW = BYPASS2_OLD + """    SU2NativeGB1::Note(SU2NativeGB1::Bypass);  // GB1 probe
"""
HIT_OLD = """      SU2NativeD9::ObserveUnionHit(face_word, wanted);
"""
HIT_NEW = HIT_OLD + """      SU2NativeGB1::Note(SU2NativeGB1::Hit);  // GB1 probe
"""
MISS_OLD = """  const auto before = budget.work;
  const auto union_start = SU2NativeD9::ObservingUnion() ? SU2NativeD9::Clock::now() : SU2NativeD9::Clock::time_point{};
  const auto receipt = QuerySurfaceUnion(facets, query, tolerances, budget, false, true, magnitude, stop_above);
  const auto result=receipt.mesh_to_model;
"""
MISS_NEW = """  const auto before = budget.work;
  const auto gb1_miss = SU2NativeGB1::MissStart();  // GB1 probe
  const auto union_start = SU2NativeD9::ObservingUnion() ? SU2NativeD9::Clock::now() : SU2NativeD9::Clock::time_point{};
  const auto receipt = QuerySurfaceUnion(facets, query, tolerances, budget, false, true, magnitude, stop_above);
  const auto result=receipt.mesh_to_model;
  SU2NativeGB1::MissEnd(gb1_miss, budget.work - before);  // GB1 probe
"""

ENTITY_OLD = """  bool direct=true;for(const auto& b:binding)direct=direct&&g.Supports(facet,b);
  if(direct){const auto start=std::chrono::steady_clock::now();double result;
"""
ENTITY_NEW = """  SU2NativeGB1::Call gb1('E', budget ? &budget->work : nullptr);  // GB1 probe (an entry only when none is open)
  if (gb1.outer) gb1.Coordinates(&p, facet, limit);
  bool direct=true;for(const auto& b:binding)direct=direct&&g.Supports(facet,b);
  if(direct){SU2NativeGB1::Note(SU2NativeGB1::Direct);const auto start=std::chrono::steady_clock::now();double result;
"""

# ---- caller tags --------------------------------------------------------------------------------------------------------
STEPS_OLD = """    if (options.surface_flips && surface) cell_limit = SurfaceFlipStage(*surface, cell_limit, stats, remote, exchange);
    if (options.port1_split) Port1Splits(point_ids, cell_limit, stats);
    if (options.closure) QualityWork(point_ids, cell_limit, stats);
    if (patch) PatchWork(*surface, point_ids, cell_limit, stats, remote);
  } else {
    // Volume work preserves surface points, faces and edges, so a second surface stage would find nothing.
    if (options.surface_splits && surface) SurfaceWork(*surface, point_ids, cell_limit, stats, remote);
    LengthWork(point_ids, cell_limit, stats);
    quality_start = ReportClock(stats);
    QualityWork(point_ids, cell_limit, stats);
    if (options.surface_splits && surface) RepairRounds(point_ids, cell_limit, stats);
    // Patches run before the cap repair, so CAP1 writes back its own last edits.
    if (patch) PatchWork(*surface, point_ids, cell_limit, stats, remote);
    // Every edit above can re-attach physical faces, so flat caps are repaired last (design CAP1).
    if (options.cap_repair) CapWork(point_ids, cell_limit, stats);
"""
STEPS_NEW = """    // GB1 probe (print-only, scratch): each step is a caller tag of the geometry queries.
    if (options.surface_flips && surface) {
      SU2NativeGB1::Tag gb1("flips");
      cell_limit = SurfaceFlipStage(*surface, cell_limit, stats, remote, exchange);
    }
    if (options.port1_split) {
      SU2NativeGB1::Tag gb1("port1");
      Port1Splits(point_ids, cell_limit, stats);
    }
    if (options.closure) {
      SU2NativeGB1::Tag gb1("quality");
      QualityWork(point_ids, cell_limit, stats);
    }
    if (patch) {
      SU2NativeGB1::Tag gb1("patch");
      PatchWork(*surface, point_ids, cell_limit, stats, remote);
    }
  } else {
    // Volume work preserves surface points, faces and edges, so a second surface stage would find nothing.
    if (options.surface_splits && surface) {
      SU2NativeGB1::Tag gb1("surface");
      SurfaceWork(*surface, point_ids, cell_limit, stats, remote);
    }
    {
      SU2NativeGB1::Tag gb1("length");
      LengthWork(point_ids, cell_limit, stats);
    }
    quality_start = ReportClock(stats);
    {
      SU2NativeGB1::Tag gb1("quality");
      QualityWork(point_ids, cell_limit, stats);
    }
    if (options.surface_splits && surface) {
      SU2NativeGB1::Tag gb1("repair");
      RepairRounds(point_ids, cell_limit, stats);
    }
    // Patches run before the cap repair, so CAP1 writes back its own last edits.
    if (patch) {
      SU2NativeGB1::Tag gb1("patch");
      PatchWork(*surface, point_ids, cell_limit, stats, remote);
    }
    // Every edit above can re-attach physical faces, so flat caps are repaired last (design CAP1).
    if (options.cap_repair) {
      SU2NativeGB1::Tag gb1("cap");
      CapWork(point_ids, cell_limit, stats);
    }
"""
PLACE_CALL_OLD = """  auto placement = geometry.Place(ends, old_faces, point_ids.Peek());
"""
PLACE_CALL_NEW = """  auto placement = [&] {
    SU2NativeGB1::Tag gb1("split_place");  // GB1 probe (print-only, scratch)
    return geometry.Place(ends, old_faces, point_ids.Peek());
  }();
"""
LENGTH_HEAD_OLD = """void Mesh::SurfaceLength(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
"""
LENGTH_HEAD_NEW = LENGTH_HEAD_OLD + """  SU2NativeGB1::Tag gb1_step("L");  // GB1 probe (print-only, scratch)
"""
DISTANCE_HEAD_OLD = """void Mesh::SurfaceDistance(SurfaceGeometry& geometry, IdSequence& point_ids, size_t cell_limit, PassStats& stats) {
"""
DISTANCE_HEAD_NEW = DISTANCE_HEAD_OLD + """  SU2NativeGB1::Tag gb1_step("D");  // GB1 probe (print-only, scratch)
"""
DISTANCE_SAMPLES_OLD = """      it->second.measured = geometry.Samples(face);
"""
DISTANCE_SAMPLES_NEW = """      {
        SU2NativeGB1::Tag gb1("distance_samples");  // GB1 probe
        it->second.measured = geometry.Samples(face);
      }
"""
CHORD_CALL_OLD = """        where->second = geometry.Chord({points_[use.edge[0]].node, points_[use.edge[1]].node});
"""
CHORD_CALL_NEW = """        {
          SU2NativeGB1::Tag gb1("distance_chord");  // GB1 probe
          where->second = geometry.Chord({points_[use.edge[0]].node, points_[use.edge[1]].node});
        }
"""
FLIP_FAR_OLD = """  const auto samples = geometry_.Samples(surface);
"""
FLIP_FAR_NEW = """  SU2NativeGB1::Tag gb1("flip_far");  // GB1 probe (print-only, scratch)
""" + FLIP_FAR_OLD
COLLAPSE_SAMPLES_OLD = """      const auto samples = geometry.Samples(face);
      const auto allowed = geometry.Limit(face);
      return std::all_of(samples.distances.begin(), samples.distances.end(), [&](double distance) {
"""
COLLAPSE_SAMPLES_NEW = """      SU2NativeGB1::Tag gb1("collapse_samples");  // GB1 probe (print-only, scratch)
""" + COLLAPSE_SAMPLES_OLD
COLLAPSE_BOUND_OLD = """      if (report) ++counters.c_bound_queries;
      return geometry.WithinTolerance(face);
"""
COLLAPSE_BOUND_NEW = """      if (report) ++counters.c_bound_queries;
      SU2NativeGB1::Tag gb1("collapse_bound");  // GB1 probe (print-only, scratch)
      return geometry.WithinTolerance(face);
"""
OFF_OLD = """bool OffSurface(SurfaceGeometry& geometry, const SurfaceFace& face) {
  const auto samples = geometry.Samples(face);
"""
OFF_NEW = """bool OffSurface(SurfaceGeometry& geometry, const SurfaceFace& face) {
  SU2NativeGB1::Tag gb1("off");  // GB1 probe (print-only, scratch)
  const auto samples = geometry.Samples(face);
"""
EXCESS_OLD = """double SampledExcess(SurfaceGeometry& geometry, const SurfaceFace& face) {
  const auto samples = geometry.Samples(face);
"""
EXCESS_NEW = """double SampledExcess(SurfaceGeometry& geometry, const SurfaceFace& face) {
  SU2NativeGB1::Tag gb1("excess");  // GB1 probe (print-only, scratch)
  const auto samples = geometry.Samples(face);
"""
SEED_OLD = """bool PatchRepair::HasOffFace(Slot cell) {
  const auto& row = mesh_.cells_[cell];
"""
SEED_NEW = SEED_OLD + """  SU2NativeGB1::Tag gb1("patch_seed");  // GB1 probe (print-only, scratch)
"""
OLD_FACES_OLD = """      patch.input.surface.push_back(face);
      patch.old_faces.push_back({face.v, row.physical[k], OffSurface(geometry_, face)});
"""
OLD_FACES_NEW = """      SU2NativeGB1::Tag gb1("patch_old");  // GB1 probe (print-only, scratch)
""" + OLD_FACES_OLD
NEW_FACES_OLD = """          const SurfaceFace query{face.ids, face.binding.facet};
          const bool within = geometry_.WithinTolerance(query);
"""
NEW_FACES_NEW = """          SU2NativeGB1::Tag gb1("patch_new");  // GB1 probe (print-only, scratch)
""" + NEW_FACES_OLD

# ---- worker and engine ----------------------------------------------------------------------------------------------------
LOOP_OLD = """    for (unsigned pass = 1; pass <= last; ++pass) {
      const double begin = report ? workers.seconds() : 0;
"""
LOOP_NEW = LOOP_OLD + """      SU2NativeGB1::SetPass(report, pass, workers.rank);  // GB1 probe (print-only, scratch): writes the last pass
"""
MARK_OLD = """        pass_mesh.MarkBorderSurface(meeting);
"""
MARK_NEW = MARK_OLD + """        SU2NativeGB1::DumpFaces(pass_mesh, core::Physical);  // GB1 probe (print-only, scratch)
"""
INSTALL_OLD = """    const bool installed = surface && InstallLocalSurface("""
INSTALL_NEW = """    SU2NativeGB1::SetPass(report, 99, workers.rank);  // GB1 probe (print-only, scratch): post-core part
""" + INSTALL_OLD
STAGE_OLD = """    EngineReports::EmitStageRows(context, stage, p, state, atlas_budget);
  }
  return NotifyStageObserver(context, stage, working);
"""
STAGE_NEW = """    EngineReports::EmitStageRows(context, stage, p, state, atlas_budget);
    // GB1 probe (print-only, scratch): at the hand-over row write the last records and the summary, once per process.
    if (SU2NativeGB1::active && std::strcmp(stage, "length_collapse_exit") == 0) SU2NativeGB1::Finish(world.rank);
  }
  return NotifyStageObserver(context, stage, working);
"""

TIMER_LOCAL = '#include "../../../include/adaptation/CNativeTimerTree3D.hpp"\n'
TIMER_TOP = '#include "../../include/adaptation/CNativeTimerTree3D.hpp"\n'
CERT_LOCAL = '#include "../../../include/adaptation/CNativeGeometryCertificates3D.hpp"\n'
EDITS = {
    L + '/CNativeLocalSurfaceGeometry3D.cpp': [
        (TIMER_LOCAL, TIMER_LOCAL + LOCAL_INCLUDE), (SAMPLES_OLD, SAMPLES_NEW), (CHORD_OLD, CHORD_NEW),
        (PLACE_OLD, PLACE_NEW), (WITHIN_OLD, WITHIN_NEW)],
    A + '/CNativeAffineReference.cpp': [
        (TIMER_TOP, TIMER_TOP + TOP_INCLUDE), (BOUND_OLD, BOUND_NEW), (BYPASS1_OLD, BYPASS1_NEW),
        (BYPASS2_OLD, BYPASS2_NEW), (HIT_OLD, HIT_NEW), (MISS_OLD, MISS_NEW)],
    A + '/CNativeBoundaryParameters3D.cpp': [(TIMER_TOP, TIMER_TOP + TOP_INCLUDE), (ENTITY_OLD, ENTITY_NEW)],
    L + '/CNativeLocalCore3DPass.cpp': [
        ('#include "../../../include/adaptation/CNativeLocalCore3D.hpp"\n',
         '#include "../../../include/adaptation/CNativeLocalCore3D.hpp"\n' + LOCAL_INCLUDE), (STEPS_OLD, STEPS_NEW)],
    L + '/CNativeLocalCore3DSurface.cpp': [
        ('#include "../../../include/adaptation/CNativeMarkerTolerance3D.hpp"\n',
         '#include "../../../include/adaptation/CNativeMarkerTolerance3D.hpp"\n' + LOCAL_INCLUDE),
        (PLACE_CALL_OLD, PLACE_CALL_NEW), (LENGTH_HEAD_OLD, LENGTH_HEAD_NEW), (DISTANCE_HEAD_OLD, DISTANCE_HEAD_NEW),
        (DISTANCE_SAMPLES_OLD, DISTANCE_SAMPLES_NEW), (CHORD_CALL_OLD, CHORD_CALL_NEW)],
    L + '/CNativeLocalCore3DSurfaceFlips.inc': [(FLIP_FAR_OLD, FLIP_FAR_NEW)],
    L + '/CNativeLocalCore3DCollapse.cpp': [
        (CERT_LOCAL, CERT_LOCAL + LOCAL_INCLUDE), (COLLAPSE_SAMPLES_OLD, COLLAPSE_SAMPLES_NEW),
        (COLLAPSE_BOUND_OLD, COLLAPSE_BOUND_NEW)],
    L + '/CNativeLocalCore3DPatch.cpp': [
        (CERT_LOCAL, CERT_LOCAL + LOCAL_INCLUDE), (OFF_OLD, OFF_NEW), (EXCESS_OLD, EXCESS_NEW), (SEED_OLD, SEED_NEW),
        (OLD_FACES_OLD, OLD_FACES_NEW), (NEW_FACES_OLD, NEW_FACES_NEW)],
    E + '/NativeRemeshRun.inc': [(LOOP_OLD, LOOP_NEW), (MARK_OLD, MARK_NEW), (INSTALL_OLD, INSTALL_NEW)],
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
    print(f'GB1 applied to {root}: {len(files)} edited files + {NEW} (header sha256 {sha(HEADER.encode())[:16]})')
    for path, (_, text) in sorted(files.items()):
        print(f'  {path} sha256 {sha(text.encode())[:16]}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
