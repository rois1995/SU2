/*!
 * \file CNativeCADReference2D_tests.cpp
 * \brief Catch2 unit tests for SU2NativeCAD2D (NACA 4/5 sharp & blunt TE, CST, canonical curves, .dat, CADReference2D).
 */

#include "catch.hpp"

#include "../../../Common/include/adaptation/CNativeCADReference2D.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace SU2NativeCAD2D;
using SU2Native2D::Point;
using SU2NativeBoundary2D::Node;
using SU2NativeBoundary2D::Physical;
using SU2NativeBoundary2D::PolylineReference;

namespace {

constexpr double kPi = 3.14159265358979323846;

double Dist(Point a, Point b) {
  return std::hypot(a.x - b.x, a.y - b.y);
}

struct TempFileGuard {
  std::string path;
  ~TempFileGuard() {
    if (!path.empty()) std::remove(path.c_str());
  }
};

PolylineReference MakeAirfoilAndBoxPolyline(const Curve2D& airfoil, int n_airfoil, bool reverse_airfoil) {
  std::vector<PolylineReference::Face> faces;
  const double L = airfoil.TotalLength();
  std::vector<Point> pts;
  pts.reserve(n_airfoil);
  for (int i = 0; i < n_airfoil; ++i) {
    const double s = (L * i) / n_airfoil;
    pts.push_back(airfoil.At(s));
  }
  if (reverse_airfoil) std::reverse(pts.begin(), pts.end());
  for (int i = 0; i < n_airfoil; ++i) {
    const Node a{SU2Native2D::Id(i + 1), pts[i]};
    const Node b{SU2Native2D::Id((i + 1) % n_airfoil + 1), pts[(i + 1) % n_airfoil]};
    faces.push_back({a, b, 0});  // marker 0 = airfoil
  }
  // Marker 1 = outer box (farfield)
  const Point box[4] = {{-5.0, -5.0}, {6.0, -5.0}, {6.0, 5.0}, {-5.0, 5.0}};
  for (int i = 0; i < 4; ++i) {
    const Node a{SU2Native2D::Id(n_airfoil + 1 + i), box[i]};
    const Node b{SU2Native2D::Id(n_airfoil + 1 + (i + 1) % 4), box[(i + 1) % 4]};
    faces.push_back({a, b, 1});
  }
  return PolylineReference(faces, 30.0);
}

}  // namespace

TEST_CASE("NACA 4-digit sharp vs blunt trailing edge", "[NativeCAD2D][NACA4]") {
  // Sharp TE NACA0012 (a4 = -0.1036)
  auto sharp = Curve2D::ParseSpec("NACA0012:te=SHARP");
  REQUIRE(sharp->Closed());
  REQUIRE(sharp->TotalLength() > 2.0);
  REQUIRE(sharp->TotalLength() < 2.1);

  // Leading edge is at (0, 0)
  Point le_proj{};
  double le_dist = -1.0;
  const double s_le = sharp->Parameter({0.0, 0.0}, &le_proj, &le_dist);
  CHECK(le_dist < 1e-11);
  CHECK(Dist(le_proj, {0.0, 0.0}) < 1e-11);
  const auto ev_le = sharp->Evaluate(s_le);
  REQUIRE(ev_le.valid);
  // NACA0012 LE radius R_LE = 1.1019 * t^2 = 1.1019 * 0.0144 = 0.01586736 -> kappa = 63.0225
  const double expected_kappa = 1.0 / (1.1019 * 0.12 * 0.12);
  CHECK(std::abs(std::abs(ev_le.curvature) - expected_kappa) / expected_kappa < 0.02);

  // Sharp TE closes cleanly at (1, 0)
  const Point te_start = sharp->At(0.0);
  const Point te_end = sharp->At(sharp->TotalLength());
  CHECK(Dist(te_start, {1.0, 0.0}) < 1e-12);
  CHECK(Dist(te_end, {1.0, 0.0}) < 1e-12);

  // Max thickness around x = 0.30 is ~0.06
  Point top_proj{};
  double top_dist = -1.0;
  sharp->Parameter({0.30, 0.10}, &top_proj, &top_dist);
  CHECK(top_proj.x == Approx(0.30).margin(0.005));
  CHECK(top_proj.y == Approx(0.06002).margin(0.0005));

  // Blunt TE NACA0012 (a4 = -0.1015): y_te = +/- 5 * 0.12 * 0.0021 = +/- 0.00126
  auto blunt = Curve2D::ParseSpec("NACA0012:te=BLUNT");
  auto blunt_alt = Curve2D::ParseSpec("NACA0012:BLUNT");
  REQUIRE(blunt->Closed());
  CHECK(blunt->TotalLength() == Approx(blunt_alt->TotalLength()).margin(1e-12));
  // Blunt TE has a vertical cap segment between (1, -0.00126) and (1, +0.00126), so 2 feature corners
  CHECK(blunt->FeatureArcs().size() >= 2);
  // Projecting a point directly behind the blunt TE lands on the vertical TE cap at (1, 0)
  Point cap_proj{};
  double cap_dist = -1.0;
  blunt->Parameter({1.01, 0.0}, &cap_proj, &cap_dist);
  CHECK(cap_proj.x == Approx(1.0).margin(1e-10));
  CHECK(cap_proj.y == Approx(0.0).margin(1e-10));
  CHECK(cap_dist == Approx(0.01).margin(1e-10));
  // Upper TE corner is at y = +0.00126
  Point ute_proj{};
  blunt->Parameter({1.01, 0.00126}, &ute_proj);
  CHECK(ute_proj.x == Approx(1.0).margin(1e-9));
  CHECK(ute_proj.y == Approx(0.00126).margin(1e-6));

  // Cambered NACA2412 with affine transform (chord=2, rot=-5 deg, x0=0.5, y0=-0.2)
  auto n2412_sharp = Curve2D::ParseSpec("NACA2412:te=SHARP:chord=2.0:x0=0.5:y0=-0.2:rot=-5.0");
  auto n2412_blunt = Curve2D::ParseSpec("NACA2412:te=BLUNT:chord=2.0:x0=0.5:y0=-0.2:rot=-5.0");
  REQUIRE(n2412_sharp->Closed());
  REQUIRE(n2412_blunt->Closed());
  // Leading edge should map to (x0, y0) = (0.5, -0.2)
  double d_le = -1.0;
  n2412_sharp->Parameter({0.5, -0.2}, nullptr, &d_le);
  CHECK(d_le < 1e-10);
  // Blunt perimeter should be slightly larger than sharp by ~2 * chord * 0.00126
  CHECK(n2412_blunt->TotalLength() > n2412_sharp->TotalLength());
}

TEST_CASE("NACA 5-digit standard and reflexed, sharp vs blunt TE", "[NativeCAD2D][NACA5]") {
  auto n23012_sharp = Curve2D::ParseSpec("NACA23012:te=SHARP");
  auto n23012_blunt = Curve2D::ParseSpec("NACA23012:te=BLUNT");
  REQUIRE(n23012_sharp->Closed());
  REQUIRE(n23012_blunt->Closed());
  CHECK(Dist(n23012_sharp->At(0.0), {1.0, 0.0}) < 1e-12);
  CHECK(n23012_blunt->FeatureArcs().size() >= 2);

  // Positive camber at x = 0.15: upper surface > 0.06, lower surface > -0.05
  Point u_proj{}, l_proj{};
  n23012_sharp->Parameter({0.15, 0.20}, &u_proj);
  n23012_sharp->Parameter({0.15, -0.20}, &l_proj);
  CHECK(u_proj.y > 0.06);
  CHECK(u_proj.y + l_proj.y > 0.02);  // positive mean camber

  // Reflexed 5-digit NACA23112
  auto n23112_sharp = Curve2D::ParseSpec("NACA23112:te=SHARP");
  auto n23112_blunt = Curve2D::ParseSpec("NACA23112:te=BLUNT");
  REQUIRE(n23112_sharp->Closed());
  REQUIRE(n23112_blunt->Closed());
  CHECK(Dist(n23112_sharp->At(0.0), {1.0, 0.0}) < 1e-12);
  CHECK(n23112_blunt->TotalLength() > n23112_sharp->TotalLength());
}

TEST_CASE("CST, CIRCLE, ELLIPSE, SIN2_BUMP, GAUSS_BUMP", "[NativeCAD2D][Analytic]") {
  // CST sharp & blunt
  auto cst_sharp = Curve2D::ParseSpec("CST:upper=0.17;0.15;0.16:lower=-0.17;-0.15;-0.16:te=0.0");
  auto cst_blunt = Curve2D::ParseSpec("CST:upper=0.17;0.15;0.16:lower=-0.17;-0.15;-0.16:te=0.004");
  REQUIRE(cst_sharp->Closed());
  REQUIRE(cst_blunt->Closed());
  CHECK(Dist(cst_sharp->At(0.0), {1.0, 0.0}) < 1e-12);
  Point cap{};
  cst_blunt->Parameter({1.02, 0.0}, &cap);
  CHECK(Dist(cap, {1.0, 0.0}) < 1e-9);

  // Circle exact circumference, curvature, and chordal Hausdorff deviation
  const double R = 0.5;
  auto circle = Curve2D::ParseSpec("CIRCLE:xc=0.2:yc=-0.3:r=0.5");
  REQUIRE(circle->Closed());
  CHECK(circle->TotalLength() == Approx(2.0 * kPi * R).epsilon(1e-10));
  const auto ev_c = circle->Evaluate(0.37);
  REQUIRE(ev_c.valid);
  CHECK(std::abs(ev_c.curvature) == Approx(1.0 / R).epsilon(1e-6));
  // 60-degree chord has exact sagitta R * (1 - cos(30 deg))
  const Point ca{0.2 + R, -0.3};
  const Point cb{0.2 + R * std::cos(kPi / 3.0), -0.3 + R * std::sin(kPi / 3.0)};
  const double expected_sagitta = R * (1.0 - std::cos(kPi / 6.0));
  CHECK(circle->Deviation(ca, cb) == Approx(expected_sagitta).margin(1e-5));

  // Ellipse
  auto ellipse = Curve2D::ParseSpec("ELLIPSE:xc=0:yc=0:a=2.0:b=0.5:rot=30");
  REQUIRE(ellipse->Closed());
  const double rad = 30.0 * kPi / 180.0;
  const Point major_tip{2.0 * std::cos(rad), 2.0 * std::sin(rad)};
  double d_ell = -1.0;
  ellipse->Parameter(major_tip, nullptr, &d_ell);
  CHECK(d_ell < 1e-10);

  // SIN2_BUMP (open curve)
  auto sin2 = Curve2D::ParseSpec("SIN2_BUMP:x0=0.3:x1=1.2:h=0.05:y0=0.0:xmin=0.0:xmax=1.5");
  REQUIRE(!sin2->Closed());
  Point peak{};
  sin2->Parameter({0.75, 0.2}, &peak);
  CHECK(peak.x == Approx(0.75).margin(1e-6));
  CHECK(peak.y == Approx(0.05).margin(1e-6));
  Point flat{};
  sin2->Parameter({0.1, 0.1}, &flat);
  CHECK(flat.y == Approx(0.0).margin(1e-10));

  // GAUSS_BUMP (open curve)
  auto gauss = Curve2D::ParseSpec("GAUSS_BUMP:xc=0.5:sigma=0.1:h=0.04:y0=0.0:xmin=0.0:xmax=1.0");
  REQUIRE(!gauss->Closed());
  Point gpeak{};
  gauss->Parameter({0.5, 0.2}, &gpeak);
  CHECK(gpeak.x == Approx(0.5).margin(1e-6));
  CHECK(gpeak.y == Approx(0.04).margin(1e-6));
}

TEST_CASE("Tabulated .dat airfoil loader (Selig and Lednicer formats)", "[NativeCAD2D][DAT]") {
  auto ref = Curve2D::MakeNACA4(12, true);
  const int n_side = 41;

  // Build Selig format file: TE -> upper -> LE -> lower -> TE
  TempFileGuard selig_guard{"/tmp/su2_test_naca0012_selig.dat"};
  {
    std::ofstream out(selig_guard.path);
    out << "NACA 0012 Selig test\n";
    for (int i = 0; i < n_side; ++i) {
      const double beta = kPi * double(i) / double(n_side - 1);
      const double x = 0.5 * (1.0 + std::cos(beta));  // 1 -> 0
      const double yt = 5.0 * 0.12 * (0.2969 * std::sqrt(x) - 0.1260 * x - 0.3516 * x * x +
                                      0.2843 * x * x * x - 0.1036 * x * x * x * x);
      out << x << " " << yt << "\n";
    }
    for (int i = 1; i < n_side; ++i) {
      const double beta = kPi * double(i) / double(n_side - 1);
      const double x = 0.5 * (1.0 - std::cos(beta));  // 0 -> 1
      const double yt = 5.0 * 0.12 * (0.2969 * std::sqrt(x) - 0.1260 * x - 0.3516 * x * x +
                                      0.2843 * x * x * x - 0.1036 * x * x * x * x);
      out << x << " " << -yt << "\n";
    }
  }
  auto selig = Curve2D::ParseSpec("FILE:" + selig_guard.path);
  REQUIRE(selig->Closed());
  CHECK(selig->TotalLength() == Approx(ref->TotalLength()).margin(1e-3));
  Point p_s{};
  double d_s = -1.0;
  selig->Parameter({0.0, 0.0}, &p_s, &d_s);
  CHECK(d_s < 1e-8);

  // Build Lednicer format file: counts line + upper LE->TE + blank + lower LE->TE
  TempFileGuard led_guard{"/tmp/su2_test_naca0012_lednicer.dat"};
  {
    std::ofstream out(led_guard.path);
    out << "NACA 0012 Lednicer test\n";
    out << "  " << n_side << ".  " << n_side << ".\n\n";
    for (int i = 0; i < n_side; ++i) {
      const double beta = kPi * double(i) / double(n_side - 1);
      const double x = 0.5 * (1.0 - std::cos(beta));
      const double yt = 5.0 * 0.12 * (0.2969 * std::sqrt(x) - 0.1260 * x - 0.3516 * x * x +
                                      0.2843 * x * x * x - 0.1036 * x * x * x * x);
      out << x << " " << yt << "\n";
    }
    out << "\n";
    for (int i = 0; i < n_side; ++i) {
      const double beta = kPi * double(i) / double(n_side - 1);
      const double x = 0.5 * (1.0 - std::cos(beta));
      const double yt = 5.0 * 0.12 * (0.2969 * std::sqrt(x) - 0.1260 * x - 0.3516 * x * x +
                                      0.2843 * x * x * x - 0.1036 * x * x * x * x);
      out << x << " " << -yt << "\n";
    }
  }
  auto led = Curve2D::LoadDatAirfoil(led_guard.path);
  REQUIRE(led->Closed());
  CHECK(led->TotalLength() == Approx(ref->TotalLength()).margin(1e-3));
}

TEST_CASE("CADReference2D binding, orientation matching, Policy drop-in, and Hausdorff certification",
          "[NativeCAD2D][Policy]") {
  auto naca = Curve2D::MakeNACA4(12, true);

  for (bool rev : {false, true}) {
    // Coarse mesh polyline (24 edges on airfoil)
    const PolylineReference coarse_poly = MakeAirfoilAndBoxPolyline(*naca, 24, rev);
    auto cad_ref = CADReference2D::Build(coarse_poly, {"airfoil", "farfield"}, "", "AUTO",
                                         {{"airfoil", "NACA0012:te=SHARP"}});
    REQUIRE(cad_ref);
    REQUIRE(!cad_ref->Empty());
    CHECK(cad_ref->NumBoundComponents() == 1);

    // Find which component is airfoil (marker 0) and which is farfield (marker 1)
    int airfoil_comp = -1, farfield_comp = -1;
    for (size_t c = 0; c < coarse_poly.Components().size(); ++c) {
      const int cid = int(c + 1);
      if (coarse_poly.Marker(cid) == 0) airfoil_comp = cid;
      if (coarse_poly.Marker(cid) == 1) farfield_comp = cid;
    }
    REQUIRE(airfoil_comp > 0);
    REQUIRE(farfield_comp > 0);
    CHECK(cad_ref->HasComponent(airfoil_comp));
    CHECK(!cad_ref->HasComponent(farfield_comp));

    // Drop-in Reference policy
    const Reference policy = cad_ref->Policy(coarse_poly, {{0, 1e-4}});
    CHECK(policy.height(airfoil_comp) == Approx(1e-4));
    CHECK(policy.height(farfield_comp) == Approx(0.0));

    // Pick the first airfoil edge and check exact midpoint & chordal deviation
    const auto& nodes = coarse_poly.Components()[airfoil_comp - 1].nodes;
    const Point a = nodes[0].p;
    const Point b = nodes[1].p;
    const auto iv = policy.interval(airfoil_comp, a, b);
    CHECK(iv.second > iv.first);
    const Point mid = policy.point(airfoil_comp, 0.5 * (iv.first + iv.second));
    double dist_to_exact = -1.0;
    naca->Parameter(mid, nullptr, &dist_to_exact);
    CHECK(dist_to_exact < 1e-10);
    // Deviation of coarse chord against exact curve must be strictly > 0
    const Physical face{Node{1, a}, Node{2, b}, airfoil_comp};
    CHECK(policy.deviation(face) > 1e-5);

    // Hausdorff certification: coarse mesh fails tight tolerance, fine mesh passes
    const auto cert_coarse = cad_ref->CertifyHausdorff(coarse_poly, 1e-4);
    CHECK(cert_coarse.components_checked == 1);
    CHECK(cert_coarse.bidirectional_max > 1e-4);
    CHECK(!cert_coarse.within_tolerance);

    const PolylineReference fine_poly = MakeAirfoilAndBoxPolyline(*naca, 400, rev);
    auto cad_ref_fine = CADReference2D::Build(fine_poly, {"airfoil", "farfield"}, "", "AUTO",
                                              {{"airfoil", "NACA0012:te=SHARP"}});
    const auto cert_fine = cad_ref_fine->CertifyHausdorff(fine_poly, 1e-3);
    CHECK(cert_fine.components_checked == 1);
    CHECK(cert_fine.bidirectional_max < 1e-3);
    CHECK(cert_fine.within_tolerance);
  }
}
