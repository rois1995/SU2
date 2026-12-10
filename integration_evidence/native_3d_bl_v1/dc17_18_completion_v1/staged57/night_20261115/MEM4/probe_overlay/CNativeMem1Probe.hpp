/*!
 * \file CNativeMem1Probe.hpp
 * \brief MEM1-P lab memory probe (scratch build only, print-only, never a decision input).
 *
 * Off unless the environment variable SU2_NATIVE_MEM1_PROBE is set on the rank:
 *   1  one stderr row NATIVE3D_MEM1 per probe site: VmRSS, VmHWM, mallinfo2 and the live bytes of named structures;
 *   2  as 1, and after each row the peak resident size is reset (write "5" to /proc/self/clear_refs), so the
 *      peak_rss of the next row is the peak of the interval between the two sites. Lab runs only: it lowers the
 *      lifetime peaks that the production rows print.
 * The probe makes no MPI call, opens no timer scope and changes no engine state; its rows go to stderr only.
 * Byte estimates: "*_real" fields use the glibc chunk size of one std::map node (32-byte tree header + value,
 * plus the 8-byte malloc header, rounded to 16); vector fields use capacity times element size.
 */
#pragma once
#include <malloc.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <set>
#include <vector>

namespace SU2NativeMem1 {

/*! Probe level from the environment, read once per process. */
inline int Level() {
  static const int level = [] {
    const char* value = std::getenv("SU2_NATIVE_MEM1_PROBE");
    return value ? std::atoi(value) : 0;
  }();
  return level;
}
inline bool On() { return Level() > 0; }
/*! MEM1 scratch control: SU2_NATIVE_MEM1_NOTRIM=1 skips the heap release after an ownership exchange. */
inline bool NoTrim() {
  static const bool skip = [] {
    const char* value = std::getenv("SU2_NATIVE_MEM1_NOTRIM");
    return value && std::atoi(value) == 1;
  }();
  return skip;
}

/*! glibc chunk bytes for one allocation of the given request size. */
inline size_t Chunk(size_t request) {
  const size_t padded = (request + 8 + 15) & ~size_t(15);
  return padded < 32 ? 32 : padded;
}
/*! Realistic heap bytes of a node-based map or set (one chunk per node). */
template <class M>
size_t MapReal(const M& map) {
  return map.size() * Chunk(32 + sizeof(typename M::value_type));
}
template <class V>
size_t VecBytes(const std::vector<V>& vector) {
  return vector.capacity() * sizeof(V);
}
template <class V>
size_t NestedBytes(const std::vector<std::vector<V>>& vectors) {
  size_t total = vectors.capacity() * sizeof(std::vector<V>);
  for (const auto& row : vectors) total += row.capacity() * sizeof(V);
  return total;
}

/*! Reads VmRSS and VmHWM (bytes) from /proc/self/status; zero when unavailable. */
inline void StatusBytes(size_t& rss, size_t& hwm) {
  rss = hwm = 0;
  FILE* file = std::fopen("/proc/self/status", "r");
  if (!file) return;
  char line[256];
  while (std::fgets(line, sizeof(line), file)) {
    unsigned long long kib = 0;
    if (std::sscanf(line, "VmRSS: %llu kB", &kib) == 1) rss = size_t(kib) * 1024;
    if (std::sscanf(line, "VmHWM: %llu kB", &kib) == 1) hwm = size_t(kib) * 1024;
  }
  std::fclose(file);
}

/*! One NATIVE3D_MEM1 row. The process measurements are taken at construction; fields are appended with
 *  operator(); the row is written (and, at level 2, the peak reset) when the object is destroyed. */
class Row {
 public:
  Row(int rank, const char* site, const char* detail = nullptr) {
    static unsigned long sequence = 0;
    size_t rss = 0, hwm = 0;
    StatusBytes(rss, hwm);
    const struct mallinfo2 heap = mallinfo2();
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    Append("NATIVE3D_MEM1 rank=%d seq=%lu t=%.3f site=%s%s%s level=%d cur_rss=%zu peak_rss=%zu heap_inuse=%zu"
           " heap_arena=%zu heap_mmap=%zu heap_free=%zu",
           rank, ++sequence, double(now.tv_sec) + 1e-9 * double(now.tv_nsec), site, detail ? ":" : "",
           detail ? detail : "", Level(), rss, hwm, size_t(heap.uordblks + heap.hblkhd), size_t(heap.arena),
           size_t(heap.hblkhd), size_t(heap.fordblks));
  }
  Row(const Row&) = delete;
  Row& operator=(const Row&) = delete;
  Row& operator()(const char* name, size_t value) {
    Append(" %s=%zu", name, value);
    return *this;
  }
  ~Row() {
    Append("\n");
    std::fputs(text, stderr);
    std::fflush(stderr);
    if (Level() >= 2) {
      FILE* file = std::fopen("/proc/self/clear_refs", "w");
      if (file) {
        std::fputs("5", file);
        std::fclose(file);
      }
    }
  }

 private:
  __attribute__((format(printf, 2, 3))) void Append(const char* format, ...) {
    if (used >= sizeof(text) - 1) return;
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text + used, sizeof(text) - used, format, args);
    va_end(args);
    if (written > 0) used = std::min(sizeof(text) - 1, used + size_t(written));
  }
  char text[8192] = {};
  size_t used = 0;
};

/*! MEM4 lab control of the production heap-release sites (the production code calls malloc_trim(0) at each of them
 *  unconditionally): SU2_NATIVE_MEM4_SITES is a bit mask, 1 = before Reassess (engine exit), 2 = before the engine
 *  (after the fast-core hand-over and the stage snapshots); unset = every site (the production set). Independent of
 *  SU2_NATIVE_MEM1_NOTRIM, which only controls the MEM1 scratch release after an ownership exchange. */
inline bool Mem4Site(unsigned bit) {
  static const unsigned mask = [] {
    const char* value = std::getenv("SU2_NATIVE_MEM4_SITES");
    return value ? unsigned(std::atoi(value)) : ~0u;
  }();
  return (mask & bit) != 0;
}

/*! MEM4: the production release (malloc_trim(0)) with one row "mem4_trim:<site>" when the probe is on: the row's
 *  cur_rss is the resident size after the call, rss_before the one before, trim_us the call's wall time. */
inline void TimedTrim(int rank, const char* site) {
  size_t before = 0, hwm = 0;
  if (On()) StatusBytes(before, hwm);
  timespec start{}, end{};
  clock_gettime(CLOCK_MONOTONIC, &start);
  malloc_trim(0);
  clock_gettime(CLOCK_MONOTONIC, &end);
  if (!On()) return;
  const double seconds = double(end.tv_sec - start.tv_sec) + 1e-9 * double(end.tv_nsec - start.tv_nsec);
  Row(rank, "mem4_trim", site)("rss_before", before)("trim_us", size_t(seconds * 1e6));
}

/*! Once-per-process guard for the sizeof rows of one place. */
inline bool First(int index) {
  static bool seen[16] = {};
  if (index < 0 || index >= 16 || seen[index]) return false;
  seen[index] = true;
  return true;
}

/*! Resident engine structures (old engine context). Every optional member is checked before use. */
template <class Context>
void EngineFields(Row& row, Context& context) {
  const auto& ownership = context.ownership.working;
  const void* working_address = nullptr;
  if (ownership) {
    working_address = &*ownership;
    row("working_cells", ownership->size())("working_real", MapReal(*ownership));
  }
  if (static_cast<const void*>(&context.accepted) != working_address)
    row("accepted_cells", context.accepted.size())("accepted_real", MapReal(context.accepted));
  row("original_cells", context.original.size())("original_bytes", VecBytes(context.original));
  if (const auto& selection = context.census.selection) {
    const auto& census = selection->census;
    row("selection_model", selection->Bytes())("census_cells", census.cells.size())(
        "census_cells_real", MapReal(census.cells))("census_edges", census.edges.size())(
        "census_edges_real", MapReal(census.edges))("vertex_cells", census.vertex_cells.size())(
        "vertex_links", census.vertex_links)(
        "vertex_real", MapReal(census.vertex_cells) + [&] {  // MEM3: stars are sorted id vectors (capacity)
          size_t bytes = 0;
          for (const auto& star : census.vertex_cells)
            if (star.second.capacity()) bytes += Chunk(star.second.capacity() * sizeof(uint64_t));
          return bytes;
        }());
  }
  if (const auto& directory = context.exchange.directory)
    if (*directory) row("directory_model", (*directory)->ResidentBytes());
  if (const auto& source = context.exchange.source) row("metric_source_model", source->ResidentBytes());
  if (const auto& authority = context.control.geometry_authority) {
    if (*authority) {
      const auto stats = (*authority)->GeometryStatsSnapshot();
      row("authority_model", (*authority)->ResidentBytes())("prepared_limit", stats.prepared_limit)(
          "prepared_live", stats.prepared_bytes)("facet_live", stats.facet_bytes)("scope_live", stats.scope_bytes)(
          "memo_live", stats.memo_bytes);
    }
  }
  if (const auto& parameters = context.setup.private_parameters)
    if (*parameters) row("parameters_model", (*parameters)->ResidentBytes());
}

/*! One engine row with the resident engine structures only. */
template <class Context>
void EngineRow(Context& context, const char* site, const char* detail = nullptr) {
  if (!On()) return;
  Row row(context.world.rank, site, detail);
  EngineFields(row, context);
}

}  // namespace SU2NativeMem1
