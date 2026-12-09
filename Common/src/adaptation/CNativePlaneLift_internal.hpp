/*!
 * \file CNativePlaneLift_internal.hpp
 * \brief The simplex-box maximum of the graph-plane lift (TriangleUnion::PlaneUnion::Upper in
 *        CNativeAffineReference.cpp), shared with its unit tests.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace SU2NativeGeometry::plane_lift {

using Row = std::array<long double, 3>;

/*! An upper bound of max c.lambda over the source simplex (sum lambda = 1) restricted to lower <= lambda <= upper and
 * to the caller's relaxed edge constraints (constraints[e] . lambda <= 0). This is the former `maximum` lambda of the
 * lift, moved unchanged (GB3) apart from the two marked steps. Range is the caller's outward interval type; Add,
 * Multiply and Subtract are found by argument-dependent lookup. Work: charge(3) first, then charge(1) for each
 * certificate with finite nonnegative multipliers, in the order of the former lambda.
 *  - Pivot bound: for any pivot t, c.lambda <= t + sum max_[L,U](lambda (c - t)), since sum(lambda) = 1.
 *  - Certificates (only while the pivot bound exceeds `threshold`): any multipliers mu, nu >= 0 on two constraint
 *    rows give c.lambda <= max_i(c_i + mu a_ei + nu a_fi).
 * GB3 P1: a certificate stops at the first term that reaches `best`: its maximum can no longer lower `best`.
 * GB3 P2: with refine = false every certificate is still charged, but its 12 interval operations are skipped; the
 * caller passes false only when no value of the result can change its bound. */
template <class Range, class Charge>
long double SimplexMaximum(const Row& c, const std::array<Row, 3>& constraints, const Row& lower, const Row& upper,
                           long double threshold, bool refine, Charge&& charge) {
  constexpr long double infinity = std::numeric_limits<long double>::infinity();
  charge(3);
  long double best = infinity;
  for (auto pivot : c) {
    Range value{pivot, pivot};
    for (unsigned i = 0; i < 3; ++i)
      value = Add(value, Multiply(Range{lower[i], upper[i]}, Subtract(Range{c[i], c[i]}, Range{pivot, pivot})));
    best = std::min(best, value.hi);
  }
  if (!(best > threshold)) return best;
  auto certify = [&](unsigned e, long double mu, unsigned f, long double nu) {
    if (!std::isfinite(mu) || !std::isfinite(nu) || mu < 0 || nu < 0) return;
    charge(1);
    if (!refine) return;  // GB3 P2
    long double bound = -infinity;
    for (unsigned i = 0; i < 3; ++i) {
      const auto value = Add(Add(Range{c[i], c[i]}, Multiply(Range{mu, mu}, constraints[e][i])),
                             Multiply(Range{nu, nu}, constraints[f][i]));
      if (!std::isfinite(value.hi)) return;
      bound = std::max(bound, value.hi);
      if (bound >= best) return;  // GB3 P1: min(best, bound) stays best
    }
    best = std::min(best, bound);
  };
  for (unsigned e = 0; e < 3; ++e) {
    for (unsigned i = 0; i < 3; ++i)
      for (unsigned j = i + 1; j < 3; ++j) {
        const auto d = constraints[e][i] - constraints[e][j];
        if (d != 0) certify(e, (c[j] - c[i]) / d, e, 0);
      }
    for (unsigned f = e + 1; f < 3; ++f) {
      const auto a = constraints[e][0] - constraints[e][1], b = constraints[f][0] - constraints[f][1],
                 d = constraints[e][0] - constraints[e][2], e2 = constraints[f][0] - constraints[f][2];
      const auto determinant = a * e2 - d * b;
      if (determinant != 0)
        certify(e, ((c[1] - c[0]) * e2 - (c[2] - c[0]) * b) / determinant, f,
                (a * (c[2] - c[0]) - d * (c[1] - c[0])) / determinant);
    }
  }
  return best;
}

}  // namespace SU2NativeGeometry::plane_lift
