/*!
 * \file CNativeNP1ProofProbe3D.hpp
 * \brief NP1 print-only probe, final-proof part (scratch; copied into Common/include/adaptation by N/NP1/apply_np1.py
 *        and removed by np1_chain.sh, never committed). Same activation as CNativeNP1Probe3D.hpp.
 *        Step C: the bound bits of every step-C certificate push (key hash -> bits; Record::bound stays NaN in the
 *        production record). FinishCore: a sorted snapshot (key hash, bits) of the final core records.
 *        Final proof: one row per owned face (key as the proof builds it, the key with the canonical facet, skipped /
 *        reused / computed, seconds of the bound, bound bits, limit). Report: a print-only Allgatherv of the core
 *        snapshots of all ranks, the held / not-held split and the bit comparison; NATIVE3D_NP1_CORE / _PROOF /
 *        _PROOF_ALL rows and np1_proof_r<rank>.txt in the rank folder. No decision reads any of it.
 */
#pragma once
#include "CNativeNP1Probe3D.hpp"
#include "CNativeGeometryCertificates3D.hpp"
#include <algorithm>
#include <cstdio>
#include <limits>
#include <unordered_map>
#include <vector>

namespace SU2NativeNP1 {
namespace cert = ::SU2Native3D::geometry_certificates;

constexpr uint64_t missing_bits = 0x7FF8DEADBEEF0001ULL;  // a NaN payload: no step-C push recorded for the key

inline uint64_t KeyHash(const cert::Key& key) noexcept {
  uint64_t hash = 0x13198A2E03707344ULL;
  for (const auto word : key.face) hash = Mix(hash, word);
  for (const auto& vertex : key.vertices)
    for (const auto word : vertex) hash = Mix(hash, word);
  return hash == 0 ? 1 : hash;  // 0 marks a face whose key could not be built
}
inline double FromBits(uint64_t bits) noexcept {
  double value;
  std::memcpy(&value, &bits, sizeof value);
  return value;
}

inline thread_local std::unordered_map<uint64_t, uint64_t> step_c_bits;
inline thread_local uint64_t step_c_pushes = 0, step_c_conflicts = 0;

/*! A step-C certificate push (CNativeLocalSurfaceGeometry3D.cpp WithinTolerance): the bound of its key. */
inline void OnStepC(const cert::Key& key, double bound) noexcept {
  if (!On()) return;
  try {
    ++step_c_pushes;
    const auto bits = cert::Bits(bound);
    const auto inserted = step_c_bits.emplace(KeyHash(key), bits);
    if (!inserted.second && inserted.first->second != bits) {
      ++step_c_conflicts;
      inserted.first->second = bits;  // the latest push
    }
  } catch (...) {}
}

struct CoreEntry {
  uint64_t key, bits;
};
inline thread_local std::vector<CoreEntry> core_snapshot;  // sorted by key

/*! After Event::FinishCore: the core record count and bytes, and the snapshot of the final core keys. */
inline void OnFinishCore(const cert::Event& event, int rank) noexcept {
  if (!On()) return;
  try {
    core_snapshot.clear();
    core_snapshot.reserve(event.core.size());
    uint64_t missing = 0;
    for (const auto& record : event.core) {
      const auto key = KeyHash(record.key);
      const auto found = step_c_bits.find(key);
      if (found == step_c_bits.end()) ++missing;
      core_snapshot.push_back({key, found == step_c_bits.end() ? missing_bits : found->second});
    }
    std::sort(core_snapshot.begin(), core_snapshot.end(),
              [](const CoreEntry& a, const CoreEntry& b) { return a.key < b.key; });
    uint64_t duplicate_hashes = 0;
    for (size_t i = 1; i < core_snapshot.size(); ++i) duplicate_hashes += core_snapshot[i].key == core_snapshot[i - 1].key;
    std::ostringstream out;
    out << "NATIVE3D_NP1_CORE rank=" << rank << " stage=" << event.stage << " eligible=" << int(event.eligible)
        << " records=" << event.core.size() << " bytes=" << transfer_memory::Bytes(event.core)
        << " record_bytes=" << sizeof(cert::Record) << " capacity=" << event.core.capacity()
        << " pushes=" << step_c_pushes << " distinct_pushed=" << step_c_bits.size()
        << " push_conflicts=" << step_c_conflicts << " missing_bits=" << missing
        << " duplicate_hashes=" << duplicate_hashes << " event_bytes=" << event.Bytes() << '\n';
    std::cout << out.str() << std::flush;
    std::unordered_map<uint64_t, uint64_t>().swap(step_c_bits);
    step_c_pushes = step_c_conflicts = 0;
  } catch (...) {}
  PrintGeometry(rank, "core_end");
}

struct FaceRow {
  uint64_t key = 0, canon = 0, bits = 0;
  double limit = 0, seconds = 0;
  bool skipped = false, reused = false, computed = false;
};
inline thread_local std::vector<FaceRow> proof_rows;
inline thread_local double proof_function_seconds = 0;
inline thread_local uint64_t proof_dropped = 0;

inline void PushRow(const FaceRow& row) noexcept {
  if (!On()) return;
  try {
    proof_rows.push_back(row);
  } catch (...) {
    ++proof_dropped;
  }
  if (row.computed) {
    seconds[Proof][ProofFace] += row.seconds;
    ++counts[Proof][ProofFaces];
  }
}

/*! BoundaryParameterState::OwnedFaceReverseBounds: context Proof, the rows and the function time. */
class ProofScope {
 public:
  ProofScope() noexcept : keep_(context, unsigned(Proof)) {
    on_ = On();
    if (!on_) return;
    proof_rows.clear();
    proof_dropped = 0;
    start_ = Clock::now();
  }
  ~ProofScope() {
    if (on_) proof_function_seconds = Since(start_);
  }
  ProofScope(const ProofScope&) = delete;
  ProofScope& operator=(const ProofScope&) = delete;

 private:
  Keep<unsigned> keep_;
  bool on_ = false;
  Clock::time_point start_{};
};

/*! After the reverse proof on every rank (ProveOwnedSurface, collective: every rank has the same switch and timings).
 *  Gathers the core snapshots (print-only Allgatherv), classifies each proof face and prints the rows. */
template <class W>
void Report(W& world) {
  if (!Switch()) return;
  const auto start = Clock::now();
  std::vector<uint64_t> local;
  local.reserve(2 * core_snapshot.size());
  for (const auto& entry : core_snapshot) {
    local.push_back(entry.key);
    local.push_back(entry.bits);
  }
  std::vector<int> sizes(world.size, 0), offsets(world.size, 0);
  const int size = int(local.size());
#ifdef HAVE_MPI
  MPI_Allgather(&size, 1, MPI_INT, sizes.data(), 1, MPI_INT, world.comm);
#else
  sizes[0] = size;
#endif
  size_t total = 0;
  for (int r = 0; r < world.size; ++r) {
    offsets[r] = int(total);
    total += size_t(sizes[r]);
  }
  std::vector<uint64_t> all(total);
#ifdef HAVE_MPI
  MPI_Allgatherv(local.data(), size, MPI_UINT64_T, all.data(), sizes.data(), offsets.data(), MPI_UINT64_T, world.comm);
#else
  all = local;
#endif
  const double gather_seconds = Since(start);

  // Global holders: key -> bits of the lowest holding rank, holder mask, bit conflict between holders.
  struct Holder {
    uint64_t bits = 0, mask = 0;
    unsigned holders = 0;
    bool conflict = false;
  };
  std::unordered_map<uint64_t, Holder> global;
  global.reserve(total / 2 + 1);
  for (int r = 0; r < world.size; ++r)
    for (int i = 0; i + 1 < sizes[r]; i += 2) {
      const auto key = all[size_t(offsets[r]) + i], bits = all[size_t(offsets[r]) + i + 1];
      auto& holder = global[key];
      if (holder.holders == 0) holder.bits = bits;
      else if (holder.bits != bits) holder.conflict = true;
      ++holder.holders;
      if (r < 64) holder.mask |= uint64_t(1) << r;
    }
  uint64_t multi = 0, multi_conflict = 0;
  for (const auto& row : global) {
    multi += row.second.holders > 1;
    multi_conflict += row.second.conflict;
  }
  auto on_owner = [](uint64_t key) {
    return key && std::binary_search(core_snapshot.begin(), core_snapshot.end(), CoreEntry{key, 0},
                                     [](const CoreEntry& a, const CoreEntry& b) { return a.key < b.key; });
  };
  auto owner_bits = [](uint64_t key) {
    const auto found = std::lower_bound(core_snapshot.begin(), core_snapshot.end(), CoreEntry{key, 0},
                                        [](const CoreEntry& a, const CoreEntry& b) { return a.key < b.key; });
    return found->bits;
  };

  uint64_t faces = proof_rows.size(), skipped = 0, reused = 0, computed = 0, no_key = 0;
  uint64_t held_any = 0, held_owner = 0, held_other_only = 0, canon_any = 0, canon_owner = 0, canon_only = 0;
  double s_all = 0, s_any = 0, s_owner = 0, s_other_only = 0, s_canon_any = 0;
  uint64_t d_equal = 0, d_diff = 0, d_over = 0, d_core_lower = 0, d_core_higher = 0, d_core_missing = 0,
           d_multi = 0, d_multi_conflict = 0;
  double s_equal = 0, s_diff = 0, s_over = 0;
  char name[64];
  std::snprintf(name, sizeof name, "np1_proof_r%d.txt", world.rank);
  std::FILE* file = std::fopen(name, "w");
  for (const auto& row : proof_rows) {
    skipped += row.skipped;
    reused += row.reused;
    computed += row.computed;
    no_key += row.key == 0;
    const auto found = row.key ? global.find(row.key) : global.end();
    const bool any = found != global.end(), owner = on_owner(row.key);
    const auto found_canon = row.canon ? global.find(row.canon) : global.end();
    const bool c_any = found_canon != global.end(), c_owner = on_owner(row.canon);
    held_any += any;
    held_owner += owner;
    held_other_only += any && !owner;
    canon_any += c_any;
    canon_owner += c_owner;
    canon_only += c_any && !any;
    const double s = row.computed ? row.seconds : 0;
    s_all += s;
    if (any) s_any += s;
    if (owner) s_owner += s;
    if (any && !owner) s_other_only += s;
    if (c_any || any) s_canon_any += s;
    uint64_t core = missing_bits;
    if (any) core = owner ? owner_bits(row.key) : found->second.bits;
    if (any && row.computed) {
      if (found->second.holders > 1) ++d_multi;
      if (found->second.conflict) ++d_multi_conflict;
      const double proof = FromBits(row.bits), held = FromBits(core);
      if (!(std::isfinite(proof) && proof >= 0 && proof <= row.limit)) {
        ++d_over;
        s_over += s;
      } else if (core == missing_bits) {
        ++d_core_missing;
      } else if (core == row.bits) {
        ++d_equal;
        s_equal += s;
      } else {
        ++d_diff;
        s_diff += s;
        if (held < proof) ++d_core_lower;
        else if (held > proof) ++d_core_higher;
      }
    }
    if (file)
      std::fprintf(file, "P %016llx %016llx %d %d %d %d %d %d %d %.6g %.17g %.17g %.17g\n",
                   (unsigned long long)row.key, (unsigned long long)row.canon, int(owner), int(any), int(c_owner),
                   int(c_any), int(row.skipped), int(row.reused), int(row.computed), row.seconds,
                   row.computed || row.reused ? FromBits(row.bits) : NAN, any ? FromBits(core) : NAN, row.limit);
  }
  if (file) std::fclose(file);
  std::ostringstream out;
  out.precision(9);
  out << "NATIVE3D_NP1_PROOF rank=" << world.rank << " faces=" << faces << " skipped=" << skipped
      << " reused=" << reused << " computed=" << computed << " no_key=" << no_key << " dropped=" << proof_dropped
      << " core_snapshot=" << core_snapshot.size() << " held_any=" << held_any << " held_owner=" << held_owner
      << " held_nonowner_only=" << held_other_only << " canon_held_any=" << canon_any
      << " canon_held_owner=" << canon_owner << " canon_only=" << canon_only << " function_s=" << proof_function_seconds
      << " face_s=" << s_all << " held_any_s=" << s_any << " held_owner_s=" << s_owner
      << " held_nonowner_only_s=" << s_other_only << " notheld_any_s=" << s_all - s_any
      << " notheld_owner_s=" << s_all - s_owner << " held_any_or_canon_s=" << s_canon_any
      << " d_equal=" << d_equal << " d_diff=" << d_diff << " d_over_limit=" << d_over
      << " d_core_lower=" << d_core_lower << " d_core_higher=" << d_core_higher
      << " d_core_missing=" << d_core_missing << " d_multi_holder=" << d_multi
      << " d_multi_conflict=" << d_multi_conflict << " d_equal_s=" << s_equal << " d_diff_s=" << s_diff
      << " d_over_s=" << s_over << " gather_s=" << gather_seconds << '\n';
  out << "NATIVE3D_NP1_PROOF_ALL rank=" << world.rank << " core_records_all=" << total / 2
      << " distinct_keys=" << global.size() << " keys_on_several_ranks=" << multi
      << " keys_bit_conflict=" << multi_conflict << " report_s=" << Since(start) << '\n';
  std::cout << out.str() << std::flush;
  PrintGeometry(world.rank, "proof");
}
}  // namespace SU2NativeNP1
