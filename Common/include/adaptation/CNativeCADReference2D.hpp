/*!
 * \file CNativeCADReference2D.hpp
 * \brief Exact 2D CAD, tabulated airfoil (.dat), and analytic curve reference geometry for native 2D adaptation.
 * \version 8.5.0 "Harrier"
 *
 * Supports:
 * - Analytic airfoil families: NACA 4-digit and NACA 5-digit (both sharp/closed TE a4=-0.1036 and blunt/open TE
 *   a4=-0.1015 with vertical TE cap), and Kulfan CST airfoils.
 * - Canonical analytic curves: CIRCLE, ELLIPSE, SIN2_BUMP, GAUSS_BUMP.
 * - Tabulated airfoil .dat files (Selig / Lednicer formats) via C2 cubic spline interpolation.
 * - OpenCASCADE 2D CAD files (.stp/.step, .igs/.iges, .brep/.brp) when compiled with -Denable-occt=true.
 */

#pragma once

#include "CNativeReference2D.hpp"

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace SU2NativeCAD2D {

using Point = SU2Native2D::Point;
using Physical = SU2NativeBoundary2D::Physical;
using PolylineReference = SU2NativeBoundary2D::PolylineReference;
using Reference = SU2NativeBoundary2D::Reference;

struct CurveEvaluation2D {
  Point point{};
  Point tangent{};
  double curvature = 0.0;  ///< Signed curvature kappa(s) with respect to curve orientation.
  bool valid = false;
};

struct CADHausdorffCertificate2D {
  double mesh_to_cad_max = 0.0;
  double cad_to_mesh_max = 0.0;
  double bidirectional_max = 0.0;
  size_t components_checked = 0;
  size_t edges_checked = 0;
  size_t samples_checked = 0;
  bool within_tolerance = false;
};

/*!
 * \brief Immutable, arc-length-parameterized 2D reference curve (piecewise smooth, open or closed).
 *
 * Every analytic family (NACA 4/5-digit sharp or blunt, CST, circle, ellipse, bump), .dat C2 spline,
 * and OpenCASCADE edge loop compiles down to an exact Curve2D supporting machine-precision evaluation,
 * monotone Newton projection, closed-loop seam unwrapping, and exact chordal Hausdorff deviation.
 */
class Curve2D {
 public:
  struct Impl;
  explicit Curve2D(std::shared_ptr<const Impl> impl);
  ~Curve2D();

  bool Closed() const;
  double TotalLength() const;
  const std::vector<double>& FeatureArcs() const;
  std::string Description() const;

  /*! \brief Return a copy with reversed orientation (arc s -> L - s) to match fluid-on-left polyline orientation. */
  std::shared_ptr<const Curve2D> Reversed() const;

  /*! \brief Exact point (and optional unit tangent and signed curvature) at arc-length s. */
  Point At(double s) const;
  CurveEvaluation2D Evaluate(double s) const;

  /*! \brief Closest-point arc-length parameter s in [0, L) for an arbitrary 2D query point. */
  double Parameter(Point query, Point* projected = nullptr, double* distance = nullptr) const;

  /*! \brief Directed parameter interval [s_a, s_b] with s_b > s_a (seam-unwrapped when closed). */
  std::pair<double, double> Interval(Point a, Point b) const;

  /*! \brief Chordal Hausdorff deviation of linear segment [a, b] from the exact curve over Interval(a, b). */
  double Deviation(Point a, Point b) const;

  /*--- Exact analytic builders ---*/

  /*! \brief NACA 4-digit airfoil (e.g. code=12 -> NACA0012, code=2412 -> NACA2412).
   *  \param sharp_te true: closed sharp TE (a4=-0.1036); false: blunt open TE (a4=-0.1015) + vertical TE cap. */
  static std::shared_ptr<const Curve2D> MakeNACA4(int code, bool sharp_te = true, double chord = 1.0,
                                                  double x0 = 0.0, double y0 = 0.0, double rot_deg = 0.0);

  /*! \brief NACA 5-digit airfoil (e.g. code=23012 -> NACA23012, code=23112 -> NACA23112 reflexed).
   *  \param sharp_te true: closed sharp TE (a4=-0.1036); false: blunt open TE (a4=-0.1015) + vertical TE cap. */
  static std::shared_ptr<const Curve2D> MakeNACA5(int code, bool sharp_te = true, double chord = 1.0,
                                                  double x0 = 0.0, double y0 = 0.0, double rot_deg = 0.0);

  /*! \brief Kulfan CST airfoil (upper/lower Bernstein weights, optional blunt TE thickness >= 0). */
  static std::shared_ptr<const Curve2D> MakeCST(const std::vector<double>& upper_weights,
                                                const std::vector<double>& lower_weights,
                                                double te_thickness = 0.0, double n1 = 0.5, double n2 = 1.0,
                                                double chord = 1.0, double x0 = 0.0, double y0 = 0.0,
                                                double rot_deg = 0.0);

  static std::shared_ptr<const Curve2D> MakeCircle(double xc, double yc, double radius);
  static std::shared_ptr<const Curve2D> MakeEllipse(double xc, double yc, double a, double b, double rot_deg = 0.0);
  static std::shared_ptr<const Curve2D> MakeSin2Bump(double x0, double x1, double height, double y0 = 0.0,
                                                     double xmin = 0.0, double xmax = 0.0);
  static std::shared_ptr<const Curve2D> MakeGaussBump(double xc, double sigma, double height, double y0 = 0.0,
                                                      double xmin = 0.0, double xmax = 0.0);

  /*! \brief Load Selig or Lednicer .dat airfoil file with C2 cubic spline interpolation. */
  static std::shared_ptr<const Curve2D> LoadDatAirfoil(const std::string& filename, double chord = 1.0,
                                                       double x0 = 0.0, double y0 = 0.0, double rot_deg = 0.0);

  /*! \brief Load 2D curve loops from an OpenCASCADE STEP/IGES/BREP file (requires HAVE_OCCT). */
  static std::vector<std::shared_ptr<const Curve2D>> LoadOCCTFile(const std::string& filename,
                                                                  const std::string& unit = "AUTO");

  /*! \brief Parse a single ADAP_CAD_2D spec token, e.g.:
   *  - "NACA0012", "NACA0012:te=SHARP", "NACA2412:te=BLUNT:chord=1.0:x0=0:y0=0:rot=0"
   *  - "NACA23012:te=BLUNT"
   *  - "CST:upper=0.17;0.15;0.16:lower=-0.17;-0.15;-0.16:te=0.002"
   *  - "CIRCLE:xc=0:yc=0:r=0.5"
   *  - "ELLIPSE:xc=0:yc=0:a=1.0:b=0.25:rot=0"
   *  - "SIN2_BUMP:x0=0.3:x1=1.2:h=0.05:y0=0:xmin=0:xmax=1.5"
   *  - "GAUSS_BUMP:xc=0.5:sigma=0.1:h=0.05:y0=0:xmin=0:xmax=1"
   *  - "FILE:rae2822.dat" */
  static std::shared_ptr<const Curve2D> ParseSpec(const std::string& spec);

 private:
  std::shared_ptr<const Impl> impl_;
};

/*!
 * \brief Component-level 2D CAD/analytic reference bound to a PolylineReference.
 *
 * Components with an exact Curve2D use exact evaluation, projection, and Hausdorff deviation;
 * unbound components (e.g. farfield, symmetry, straight walls) delegate transparently to PolylineReference.
 */
class CADReference2D {
 public:
  static std::shared_ptr<const CADReference2D> Build(
      const PolylineReference& poly, const std::vector<std::string>& marker_names,
      const std::string& cad_file, const std::string& cad_unit,
      const std::vector<std::pair<std::string, std::string>>& marker_specs);

  bool Empty() const { return component_curves_.empty(); }
  size_t NumBoundComponents() const { return component_curves_.size(); }
  bool HasComponent(int component) const { return component_curves_.count(component) != 0; }
  std::shared_ptr<const Curve2D> GetComponentCurve(int component) const;

  Point At(const PolylineReference& fallback, int component, double s) const;
  double Parameter(const PolylineReference& fallback, int component, Point p) const;
  std::pair<double, double> Interval(const PolylineReference& fallback, int component, Point a, Point b) const;
  double Deviation(const PolylineReference& fallback, Physical face) const;

  /*! \brief Drop-in SU2NativeBoundary2D::Reference policy combining exact CAD/analytic curves and polyline fallback. */
  Reference Policy(const PolylineReference& fallback, const std::map<int, double>& heightByMarker,
                   double heightTolerance = SU2NativeFirstHeight::DefaultTolerance) const;

  /*! \brief Bidirectional 2D Hausdorff certification of a mesh boundary against all bound CAD/analytic curves. */
  CADHausdorffCertificate2D CertifyHausdorff(const PolylineReference& mesh_poly, double tolerance) const;

  /*! \brief Audit summary string for logging. */
  std::string Summary() const;

 private:
  std::map<int, std::shared_ptr<const Curve2D>> component_curves_;
  std::string summary_;
};

}  // namespace SU2NativeCAD2D
