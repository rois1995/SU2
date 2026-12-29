#pragma once
#include "coordinate.hpp"
#include <tuple>

namespace SU2NativeLocal3D {
namespace study {
extern thread_local double height_tolerance;
void Share(World&, MemoryBudget&, size_t);
std::vector<Vector> Normals(const WallSurfaceMesh&, const BLWallFrame&, const std::vector<BLWallSpec>&);
}  // namespace study
}  // namespace SU2NativeLocal3D
