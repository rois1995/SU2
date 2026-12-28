// Appended to a private copy of CNativeLocalCore3DMeasures.cpp.
#include "../../../include/adaptation/CNativeLocalBL3D.hpp"
#include <fstream>
#include <iomanip>

namespace SU2NativeLocal3D {
void AuditExterior(const Owned& cells, const BLProtectionState& protection, int rank, const char* stage) {
  struct Summary {
    uint64_t n = 0, q = 0, j = 0, either = 0, large = 0, both = 0;
    double qmin = 1, jmin = 1, longest = 0;
    Id qid = 0, jid = 0, lid = 0;
  };
  std::array<Summary, 2> regions{};
  std::ofstream out("exterior-" + std::to_string(rank) + ".txt", std::ios::app);
  out.exceptions(std::ios::failbit | std::ios::badbit);
  out << std::setprecision(17);
  for (const auto& [id, row] : cells) {
    if (protection.IsProtectedCell(id)) continue;
    if (!row.sensor_present) throw std::runtime_error("Missing exterior target");
    SU2Native3D::Tetrahedron tet;
    std::array<const Tensor*, 4> tensors;
    double longest = 0;
    bool skin = false;
    for (unsigned i = 0; i < 4; ++i) {
      tet[i] = row.cell.v[i].p;
      tensors[i] = &row.sensor[i];
      skin |= protection.outer_skin_vertices.count(row.cell.v[i].id) != 0;
      for (unsigned k = 0; k < i; ++k)
        longest = std::max(longest, NodalEdgeLength(row, k, i));
    }
    const auto shape = NodalShape(tet, tensors);
    if (ShapeMargin(shape) != NodalMargin(row) || !(longest > 0) || !std::isfinite(longest))
      throw std::runtime_error("Inconsistent exterior measures");
    const double q = shape.mean_ratio, j = shape.minimum_scaled_jacobian;
    auto& r = regions[skin];
    const bool poor = q < SU2Native3D::MinimumMeanRatio, skew = j < SU2Native3D::MinimumScaledJacobian;
    const bool large = longest > SU2Native3D::MaximumMetricEdge;
    if ((poor || skew || large) && !r.either && !r.large)
      out << "first " << stage << ' ' << skin << ' ' << id << ' ' << q << ' ' << j << ' ' << longest << '\n';
    ++r.n;
    r.q += poor;
    r.j += skew;
    r.either += poor || skew;
    r.large += large;
    r.both += (poor || skew) && large;
    if (q < r.qmin) { r.qmin = q; r.qid = id; }
    if (j < r.jmin) { r.jmin = j; r.jid = id; }
    if (longest > r.longest) { r.longest = longest; r.lid = id; }
  }
  for (unsigned s = 0; s < regions.size(); ++s) {
    const auto& r = regions[s];
    out << "exterior " << stage << ' ' << s << ' ' << r.n << ' ' << r.q << ' ' << r.j << ' ' << r.either << ' '
        << r.large << ' ' << r.both << ' ' << r.qmin << ' ' << r.qid << ' ' << r.jmin << ' ' << r.jid
        << ' ' << r.longest << ' ' << r.lid << '\n';
  }
  out.close();
}
}  // namespace SU2NativeLocal3D
