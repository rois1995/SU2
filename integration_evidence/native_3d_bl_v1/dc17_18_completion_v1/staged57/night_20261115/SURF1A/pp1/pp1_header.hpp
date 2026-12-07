/*!
 * \file CNativePP1Probe3D.hpp
 * \brief PP1 print-only probe (scratch; written by N/SURF1A/pp1/apply_pp1.py, removed by pp1_chain.sh, never
 *        committed). Active only when SU2_NATIVE_PP1=1 AND the remesh session armed it with options.timings
 *        (NativeRemeshRun.inc, Import). It answers PREP_STUDY P1 (the mobility-policy memo at mesh output) and P2 (the
 *        split of the replicated preparation).
 *        Rows (one line each, appended to pp1_r<rank>.txt in the rank's working folder):
 *          PP1_B  one BuildMobilityPolicy: content digest of the authority, policy identity, parts of its time, the
 *                 edge-loop seconds in 24 equal index blocks;
 *          PP1_W  one WithMobilityPolicy: deadline set, memo recorded, parts (build, coverage, copy);
 *          PP1_E  one WithEntityGeometry: parts (copy, trace resolve, trace normalize, faces, features) and blocks;
 *          PP1_P  one PrepareMobility: total, early return or full;
 *          PP1_M  one memo lookup in the BoundaryParameterState constructor with a persisted policy (the sidecar
 *                 decode at mesh output: output_object set; FromPayload / Rebind during the event: output_object 0):
 *                 hit, the live memo owners, their content digests and byte comparisons of the encoded policies;
 *          PP1_O  one EncodeReference (mesh output, rank 0): the output authority, its registration, the seconds.
 *        No decision reads any value of this header; it adds no collective, no timer operation and no field to a
 *        travelling row. Its own digest and comparison work is timed as probe_s.
 */
#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace SU2NativePP1 {
using Clock = std::chrono::steady_clock;
constexpr unsigned Blocks = 24;

/*! The switch, read once per process (mpirun -x passes it to every rank). */
inline bool Enabled() noexcept {
  static const bool on = [] {
    const char* value = std::getenv("SU2_NATIVE_PP1");
    return value != nullptr && std::strcmp(value, "1") == 0;
  }();
  return on;
}
inline std::atomic<bool> armed{false};
/*! Called by the remesh session with options.timings; a later call never disarms. */
inline void Arm(bool timings) noexcept {
  if (timings && Enabled()) armed = true;
}
inline bool Active() noexcept { return Enabled() && armed.load(); }

inline int Rank() noexcept {
  for (const char* name : {"OMPI_COMM_WORLD_RANK", "PMI_RANK"})
    if (const char* value = std::getenv(name)) return std::atoi(value);
  return 0;
}
inline double Since(Clock::time_point start) noexcept {
  return std::chrono::duration<double>(Clock::now() - start).count();
}
inline std::atomic<uint64_t> sequence{0};
inline std::mutex file_mutex;

/*! Appends one row; a failure to write is ignored (print-only). */
inline void Write(const std::string& row) noexcept {
  try {
    std::lock_guard<std::mutex> lock(file_mutex);
    std::ofstream out("pp1_r" + std::to_string(Rank()) + ".txt", std::ios::app);
    out << row << '\n';
  } catch (...) {}
}
inline std::string Hex(uint64_t value) {
  std::ostringstream s;
  s << std::hex << std::setw(16) << std::setfill('0') << value;
  return s.str();
}
inline std::string Pointer(const void* p) { return Hex(reinterpret_cast<uintptr_t>(p)); }
inline std::string BlockList(const std::array<double, Blocks>& blocks) {
  std::ostringstream s;
  s << std::setprecision(9);
  for (unsigned i = 0; i < Blocks; ++i) s << (i ? "," : "") << blocks[i];
  return s.str();
}

/*! FNV-1a over the words of everything BuildMobilityPolicy reads from the authority (the facets with markers and
 *  binary64 corners, the cubic nets, the affine authorities, the mapping errors, the geometry version). Equal digests
 *  mean equal content (up to a hash collision); the probe compares the policy bytes themselves where it can. */
class Digest {
 public:
  void Word(uint64_t x) noexcept {
    for (unsigned i = 0; i < 8; ++i) {
      hash ^= (x >> (8 * i)) & 255;
      hash *= 1099511628211ULL;
    }
  }
  void Real(double x) noexcept {
    uint64_t bits;
    std::memcpy(&bits, &x, 8);
    Word(bits);
  }
  template <class P>
  void Point(const P& p) noexcept {
    Real(p.x);
    Real(p.y);
    Real(p.z);
  }
  uint64_t hash = 1469598103934665603ULL;
};
template <class Authority>
uint64_t ContentDigest(const Authority& a) {
  Digest d;
  d.Word(a.Version());
  for (const auto& row : a.Reference().Facets()) {
    d.Word(row.first);
    d.Word(uint64_t(row.second.marker));
    for (const auto& n : row.second.v) {
      d.Word(n.id);
      d.Point(n.p);
    }
  }
  for (const auto& row : a.Curves()) {
    d.Word(row.first);
    for (const auto& p : row.second) d.Point(p);
  }
  for (const auto& row : a.Reference().Affine()) {
    const auto& g = row.second;
    d.Word(row.first);
    d.Word(g.identity);
    d.Word(g.version);
    d.Word(g.dimension);
    d.Point(g.origin);
    d.Point(g.normal);
    d.Real(g.maximum_error);
  }
  for (const auto& row : a.Errors()) {
    d.Word(row.first);
    d.Real(row.second);
  }
  return d.hash;
}

/*! Authorities seen by the probe: object address -> (weak owner, content digest). */
struct Registered {
  std::weak_ptr<const void> owner;
  uint64_t content = 0;
};
inline std::mutex registry_mutex;
inline std::map<const void*, Registered> registry;
inline void Register(const std::shared_ptr<const void>& owner, uint64_t content) {
  std::lock_guard<std::mutex> lock(registry_mutex);
  registry[owner.get()] = {owner, content};
}
/*! The registered digest of a LIVE object at this address, or 0. */
inline uint64_t RegisteredContent(const void* object) {
  std::lock_guard<std::mutex> lock(registry_mutex);
  const auto found = registry.find(object);
  if (found == registry.end()) return 0;
  const auto alive = found->second.owner.lock();
  return alive && alive.get() == object ? found->second.content : 0;
}

inline thread_local const char* context = "other";   // the caller of BuildMobilityPolicy
inline thread_local uint64_t last_content = 0;         // the digest of the last BuildMobilityPolicy authority
inline thread_local const void* output_object = nullptr;  // the authority written by the running EncodeReference

/*! Sets the caller name of the BuildMobilityPolicy calls in its lifetime. */
class Context {
 public:
  explicit Context(const char* name) noexcept : previous(context) { context = name; }
  ~Context() { context = previous; }
  Context(const Context&) = delete;
  Context& operator=(const Context&) = delete;

 private:
  const char* previous;
};

/*! One BuildMobilityPolicy: Mark closes a part; Edge(e) closes the index blocks of the edge loop. */
enum BuildPart : unsigned { Setup, EdgeLoop, Corners, UnionFind, Hash, BuildParts };
class Build {
 public:
  explicit Build(size_t edge_count) noexcept : on(Active()), edges(edge_count) {
    if (on) start = last = block_start = Clock::now();
  }
  void Mark(BuildPart part) noexcept {
    if (!on) return;
    const auto now = Clock::now();
    parts[part] += std::chrono::duration<double>(now - last).count();
    if (part == EdgeLoop) CloseBlocks(Blocks, now);
    last = now;
    if (part == Setup) block_start = now;
  }
  void Edge(size_t e) noexcept {
    if (!on || !edges) return;
    const unsigned block = unsigned((e * Blocks) / edges);
    if (block != current) CloseBlocks(block, Clock::now());
  }
  /*! The digest, the registry entry is made by the caller with the shared owner. */
  template <class Authority>
  void Done(const Authority& authority, uint64_t identity, size_t protected_edges, size_t corners) {
    if (!on) return;
    try {
      const auto probe_start = Clock::now();
      const double total = std::chrono::duration<double>(probe_start - start).count();
      const uint64_t content = ContentDigest(authority);
      last_content = content;
      std::ostringstream row;
      row << std::setprecision(9) << "PP1_B rank=" << Rank() << " seq=" << ++sequence << " context=" << context
          << " at_output=" << (output_object != nullptr) << " object=" << Pointer(&authority)
          << " content=" << Hex(content) << " identity=" << Hex(identity)
          << " edges=" << edges << " protected=" << protected_edges << " corners=" << corners << " steps=" << steps
          << " total_s=" << total << " setup_s=" << parts[Setup] << " edge_s=" << parts[EdgeLoop]
          << " corners_s=" << parts[Corners] << " union_s=" << parts[UnionFind] << " hash_s=" << parts[Hash]
          << " probe_s=" << Since(probe_start) << " edge_blocks=" << BlockList(blocks);
      Write(row.str());
    } catch (...) {}
  }
  size_t steps = 0;  // bisection steps of the edge loop (edge_work summed)

 private:
  void CloseBlocks(unsigned upto, Clock::time_point now) noexcept {
    if (current < Blocks) blocks[current] += std::chrono::duration<double>(now - block_start).count();
    block_start = now;
    current = upto;
  }
  bool on;
  size_t edges;
  unsigned current = 0;
  Clock::time_point start{}, last{}, block_start{};
  std::array<double, BuildParts> parts{};
  std::array<double, Blocks> blocks{};
};

/*! One WithMobilityPolicy (preparation): parts build, coverage, copy (the rest up to the return). */
class Policy {
 public:
  explicit Policy(const std::shared_ptr<const void>& authority) noexcept
      : on(Active()), owner(authority), name("prepare") {
    if (on) start = last = Clock::now();
  }
  void Built(bool deadline, bool recorded, bool memo_has_object, size_t work_used) noexcept {
    if (!on) return;
    const auto now = Clock::now();
    build_s = std::chrono::duration<double>(now - last).count();
    last = now;
    has_deadline = deadline;
    was_recorded = recorded;
    memo_has = memo_has_object;
    work = work_used;
    try {
      Register(owner, last_content);
    } catch (...) {}
  }
  void Covered() noexcept {
    if (!on) return;
    const auto now = Clock::now();
    coverage_s = std::chrono::duration<double>(now - last).count();
    last = now;
  }
  ~Policy() {
    if (!on) return;
    try {
      std::ostringstream row;
      row << std::setprecision(9) << "PP1_W rank=" << Rank() << " seq=" << ++sequence
          << " object=" << Pointer(owner.get()) << " content=" << Hex(last_content) << " deadline=" << has_deadline
          << " recorded=" << was_recorded << " memo_has_object=" << memo_has << " work=" << work
          << " coverage_faces=" << coverage_faces << " total_s=" << Since(start) << " build_s=" << build_s
          << " coverage_s=" << coverage_s << " copy_s=" << Since(last);
      Write(row.str());
    } catch (...) {}
  }
  Policy(const Policy&) = delete;
  Policy& operator=(const Policy&) = delete;
  size_t coverage_faces = 0;

 private:
  bool on;
  std::shared_ptr<const void> owner;
  Context name;
  Clock::time_point start{}, last{};
  double build_s = 0, coverage_s = 0;
  bool has_deadline = false, was_recorded = false, memo_has = false;
  size_t work = 0;
};

/*! One WithEntityGeometry: laps inside the trace loop, marks between the loops, blocks of both loops. */
enum EntityPart : unsigned { Copy, Resolve, Normalize, Faces, Features, EntityParts };
class Entity {
 public:
  Entity() noexcept : on(Active()) {
    if (on) start = last = Clock::now();
  }
  void Lap(EntityPart part) noexcept {
    if (!on) return;
    const auto now = Clock::now();
    parts[part] += std::chrono::duration<double>(now - last).count();
    last = now;
  }
  /*! Before each item of a loop of n items: closes the index blocks of that loop. */
  void Item(bool faces, size_t n) noexcept {
    if (!on || !n) return;
    auto& index = faces ? face_index : trace_index;
    auto& blocks = faces ? face_blocks : trace_blocks;
    auto& current = faces ? face_block : trace_block;
    auto& opened = faces ? face_open : trace_open;
    const auto now = Clock::now();
    const unsigned block = unsigned((index * Blocks) / n);
    if (index == 0) opened = now;
    if (block != current) {
      if (current < Blocks) blocks[current] += std::chrono::duration<double>(now - opened).count();
      opened = now;
      current = block;
    }
    ++index;
  }
  /*! Closes the last block of a loop. */
  void EndLoop(bool faces) noexcept {
    if (!on) return;
    auto& blocks = faces ? face_blocks : trace_blocks;
    auto& current = faces ? face_block : trace_block;
    auto& opened = faces ? face_open : trace_open;
    auto& index = faces ? face_index : trace_index;
    if (index && current < Blocks) blocks[current] += std::chrono::duration<double>(Clock::now() - opened).count();
    current = Blocks;
  }
  ~Entity() {
    if (!on) return;
    try {
      std::ostringstream row;
      row << std::setprecision(9) << "PP1_E rank=" << Rank() << " seq=" << ++sequence << " traces=" << trace_index
          << " chains=" << chains << " faces=" << face_index << " total_s=" << Since(start)
          << " copy_s=" << parts[Copy] << " resolve_s=" << parts[Resolve] << " normalize_s=" << parts[Normalize]
          << " faces_s=" << parts[Faces] << " features_s=" << parts[Features]
          << " trace_blocks=" << BlockList(trace_blocks) << " face_blocks=" << BlockList(face_blocks);
      Write(row.str());
    } catch (...) {}
  }
  Entity(const Entity&) = delete;
  Entity& operator=(const Entity&) = delete;
  size_t chains = 0;

 private:
  bool on;
  Clock::time_point start{}, last{}, trace_open{}, face_open{};
  std::array<double, EntityParts> parts{};
  std::array<double, Blocks> trace_blocks{}, face_blocks{};
  size_t trace_index = 0, face_index = 0;
  unsigned trace_block = 0, face_block = 0;
};

/*! One PrepareMobility: total seconds and whether it reached the full path. */
class Prepare {
 public:
  Prepare() noexcept : on(Active()) {
    if (on) start = Clock::now();
  }
  ~Prepare() {
    if (!on) return;
    try {
      std::ostringstream row;
      row << std::setprecision(9) << "PP1_P rank=" << Rank() << " seq=" << ++sequence << " full=" << full
          << " total_s=" << Since(start);
      Write(row.str());
    } catch (...) {}
  }
  Prepare(const Prepare&) = delete;
  Prepare& operator=(const Prepare&) = delete;
  bool full = false;

 private:
  bool on;
  Clock::time_point start{};
};

/*! The state of the process policy memo seen from one decoded authority (filled in CNativeBoundaryParameters3D.cpp,
 *  which owns the memo). "Other" owners are the live owners other than the decoded object. */
struct MemoView {
  size_t owners_alive = 0, owners_expired = 0, entries = 0, owner_found = 0;
  size_t other_equal_content = 0;  // other live owners with the decoded object's content digest
  size_t content_matches = 0;      // their entries that match angle, roles and the FP environment
  size_t output_object_alive = 0;  // a live owner at the address of the authority being written
  size_t output_object_entries = 0;
  size_t rebuilt_eq_cached = 0;    // other owners' entries whose encoded bytes equal the rebuilt policy
  size_t persisted_eq_cached = 0;  // other owners' entries whose encoded bytes equal the persisted policy
  bool rebuilt_eq_persisted = false;  // the rebuilt policy bytes equal the persisted policy bytes
};

/*! One memo lookup in the decode of a persisted policy. */
class Decode {
 public:
  template <class Authority>
  Decode(const std::shared_ptr<const Authority>& authority, bool deadline, bool time_exhausted, bool work_exhausted)
      : on(Active()), object(authority.get()), name("decode") {
    if (!on) return;
    start = Clock::now();
    const auto probe_start = start;
    output = output_object;
    try {
      // An authority the probe saw before keeps its digest (the event's FromPayload / Rebind states share it).
      content = RegisteredContent(object);
      if (!content) {
        content = ContentDigest(*authority);
        Register(authority, content);
      }
    } catch (...) {}
    flags = std::to_string(deadline) + " time_exhausted=" + std::to_string(time_exhausted) +
            " work_exhausted=" + std::to_string(work_exhausted);
    probe_s += Since(probe_start);
  }
  bool On() const noexcept { return on; }
  const void* Object() const noexcept { return object; }
  uint64_t Content() const noexcept { return content; }
  void Before(const MemoView& view) noexcept { before = view; }
  void After(const MemoView& view) noexcept {
    after = view;
    compared = true;
  }
  /*! Around the rebuild of the persisted policy (the memo missed). */
  void StartBuild() noexcept {
    if (on) build_start = Clock::now();
  }
  void Built() noexcept {
    if (on) build_s = Since(build_start);
  }
  ~Decode() {
    if (!on) return;
    try {
      std::ostringstream row;
      row << std::setprecision(9) << "PP1_M rank=" << Rank() << " seq=" << ++sequence << " object=" << Pointer(object)
          << " content=" << Hex(content) << " hit=" << hit << " deadline=" << flags
          << " owners_alive=" << before.owners_alive << " owners_expired=" << before.owners_expired
          << " entries=" << before.entries << " owner_found=" << before.owner_found
          << " other_equal_content=" << before.other_equal_content << " content_matches=" << before.content_matches
          << " output_object=" << Pointer(output) << " output_object_alive=" << before.output_object_alive
          << " output_object_entries=" << before.output_object_entries
          << " persisted_eq_cached=" << before.persisted_eq_cached << " compared=" << compared
          << " rebuilt_eq_cached=" << after.rebuilt_eq_cached << " rebuilt_eq_persisted=" << after.rebuilt_eq_persisted
          << " build_s=" << build_s << " total_s=" << Since(start) << " probe_s=" << probe_s;
      Write(row.str());
    } catch (...) {}
  }
  Decode(const Decode&) = delete;
  Decode& operator=(const Decode&) = delete;
  bool hit = false;
  double probe_s = 0;

 private:
  bool on;
  const void* object;
  const void* output = nullptr;
  Context name;
  Clock::time_point start{}, build_start{};
  uint64_t content = 0;
  std::string flags;
  MemoView before{}, after{};
  bool compared = false;
  double build_s = 0;
};

/*! One EncodeReference (mesh output; the encoder runs on rank 0 only). */
class Output {
 public:
  Output() noexcept : on(Active()) {
    if (on) start = Clock::now();
  }
  void Validate(const void* authority) noexcept {
    if (!on) return;
    validate_start = Clock::now();
    encode_s = std::chrono::duration<double>(validate_start - start).count();
    object = authority;
    output_object = authority;
    try {
      registered = RegisteredContent(authority);
    } catch (...) {}
  }
  ~Output() {
    if (!on) return;
    output_object = nullptr;
    try {
      std::ostringstream row;
      row << std::setprecision(9) << "PP1_O rank=" << Rank() << " seq=" << ++sequence << " object=" << Pointer(object)
          << " registered=" << (registered != 0) << " registered_content=" << Hex(registered)
          << " encode_s=" << encode_s << " validate_s=" << (object ? Since(validate_start) : 0.0)
          << " total_s=" << Since(start);
      Write(row.str());
    } catch (...) {}
  }
  Output(const Output&) = delete;
  Output& operator=(const Output&) = delete;

 private:
  bool on;
  const void* object = nullptr;
  uint64_t registered = 0;
  Clock::time_point start{}, validate_start{};
  double encode_s = 0;
};
}  // namespace SU2NativePP1
