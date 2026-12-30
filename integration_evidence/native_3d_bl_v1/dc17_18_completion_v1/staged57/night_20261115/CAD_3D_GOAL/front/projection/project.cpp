#include "Eigen/SparseCholesky"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>
using Id = uint64_t;
constexpr size_t PatchOptimizerWork = 200;
struct Point { double x, y, z; };
struct Tensor { double xx, xy, xz, yy, yz, zz; };
using Vec3 = std::array<double,3>;
#include "base.inc"
#include "evaluate.inc"
#include "solve.inc"

extern "C" void ratios(int count, const Point* x, const int* ids, double* out) {
  for (int i = 0; i < count; ++i, ids += 4)
    out[i] = TetHeightRatio(x[ids[0]], x[ids[1]], x[ids[2]], x[ids[3]]);
}

extern "C" int project(int n, int m, Point* x, const int* ids, const Vec3* axis, const double* scale, const double* ratio,
                       double* clearance) {
  try {
    std::vector<Point> p(x,x+n);
    Feasibility solver;
    solver.variables.reserve(n);
    solver.bounds.reserve(m);
    for (int v = 0; v < n; ++v) solver.variables.push_back({Id(v), p[v], axis[v], scale[v]});
    for (int i = 0; i < m; ++i) {
      Bound b{{}, ratio[i]};
      for (int j = 0; j < 4; ++j) b.site[j] = ids[4*i+j];
      solver.bounds.push_back(b);
    }
    const bool solved = solver.Solve(p);
    for (int i = 0; i < m; ++i) clearance[i] = solver.bounds[i].Evaluate(p).value;
    std::copy(p.begin(), p.end(), x);
    return int(solved);
  } catch (const std::exception& e) {
    std::cerr << "Exception in projection: " << e.what() << std::endl;
    return -1;
  }
}
