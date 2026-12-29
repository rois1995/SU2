#pragma once
#include "CNativeLocalBL3D.hpp"
#include "CNativeLocalCore3D.hpp"

namespace SU2NativeLocal3D {
namespace study {
using Vector = std::array<double, 3>;
void Plan(World&, const Owned&, const SU2Native3D::PlanarReference&, const std::unordered_map<int, uint32_t>&,
          const std::vector<BLWallSpec>&, const std::vector<WallH0Sample>*);
void Release();
void Interpolate(Id, Id, Id);
double Demand(const PointRow&, const PointRow&, double);
std::vector<Vector> Normals(const WallSurfaceMesh&, const BLWallFrame&);
void Constrain(Tensor&, const Vector&, double);
}  // namespace study
}  // namespace SU2NativeLocal3D
