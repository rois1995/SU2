// The owned-cell threshold of the closed-queue ownership exchange (design Q1).
#pragma once

#include <cstdint>

namespace SU2Native3D {
/*!
 * floor(1.5 * global_cells / ranks) without overflow: with q = g / n and r = g % n,
 * 1.5 g / n = q + (q + 3 r / n) / 2, and the nested floors of integer division give the same floor.
 * A rank owning more cells than this triggers the exchange (strict >). ranks >= 2.
 */
inline uint64_t OwnedCellsThreshold(uint64_t global_cells, uint64_t ranks) {
  const uint64_t q = global_cells / ranks, r = global_cells % ranks;
  return q + (q + (3 * r) / ranks) / 2;
}
}  // namespace SU2Native3D
