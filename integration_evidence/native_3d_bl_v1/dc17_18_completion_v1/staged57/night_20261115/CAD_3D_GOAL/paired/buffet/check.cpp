#include "Common/include/toolboxes/geometry_toolbox.hpp"
#include <array>
#include <cassert>
#include <cfenv>
#include <iostream>
#include <limits>

using su2double = double;
using Point = std::array<double, 3>;
double Sensor(Point velocity, Point friction, double lam, bool reference = false) {
  constexpr int iVertex = 0, iMarker = 0, nDim = 3;
  const double k = 10.;
  const double* Vel_FS = velocity.data();
  const double* CSkinFriction[1][1] = {{friction.data()}};
  double Buffet_Sensor[1][1]{};
  if (reference) {
#include "before.inc"
  } else {
#include "after.inc"
  }
  return Buffet_Sensor[0][0];
}

int main() {
  const Point velocity{3., 4., 1.};
  assert(std::isnan(Sensor(velocity, {}, 0., true)));
  std::feclearexcept(FE_ALL_EXCEPT);
  for (const double offset : {0., -.2, .07}) {
    const double neutral = 1. / (1. + exp(20. * offset));
    assert(Sensor(velocity, {}, offset) == neutral);
    assert(Sensor({}, velocity, offset) == neutral);
    assert(Sensor({}, {}, offset) == neutral);
    for (const auto& friction : {velocity, Point{-3., -4., -1.}, Point{4., -3., 0.},
                                Point{3.e-140, 4.e-140, 1.e-140}, Point{.12, -.3, 5.}}) {
      assert(Sensor(velocity, friction, offset) == Sensor(velocity, friction, offset, true));
    }
  }
  assert(!(std::fetestexcept(FE_INVALID | FE_DIVBYZERO)));
  assert(Sensor(velocity, velocity, 0.) < .5);
  assert(Sensor(velocity, {-3., -4., -1.}, 0.) > .5);
  assert(std::isnan(Sensor(velocity, {NAN, 1., 0.}, 0.)));
  std::cout << "Zero donor shear reproduced. All nine zero cases finite, no invalid division, "
            << "15 directional cases identical, nonfinite shear propagates.\n";
}
