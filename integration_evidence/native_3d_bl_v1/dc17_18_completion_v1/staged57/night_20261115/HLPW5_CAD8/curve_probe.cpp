// Read-only geometry checks on the CRMHL STEP and the original chord identified by supports.py.
#include "CNativeCADReference3D.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <set>
#include <stdexcept>

using namespace SU2NativeCAD;
namespace {
Point Mix(Point a, Point b, double t) {
  return {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z)};
}

void InspectContour(const CADModel3D& cad, Point a, Point b) {
  const double plane_tol = 5e-4;  // ResolveCADCurveInterval with the recorded 0.005 geometry tolerance.
  std::set<int> left, right;
  for (int e = 0; e < int(cad.NumEdges()); ++e) {
    const auto [lo, hi] = cad.EdgeParamBounds(e);
    Point p{}, q{}, mid{}, tangent{}, projected{};
    if (!(hi > lo + 1e-12) || !cad.EvaluateEdge(e, lo, p, tangent) || !cad.EvaluateEdge(e, hi, q, tangent) ||
        !cad.EvaluateEdge(e, .5 * (lo + hi), mid, tangent)) continue;
    if (std::max({std::abs(p.y), std::abs(q.y), std::abs(mid.y)}) > plane_tol) continue;
    double da = 0, db = 0, dm = 0;
    if (!cad.ProjectOnSpecificEdge(a, e, projected, da) || !cad.ProjectOnSpecificEdge(b, e, projected, db) ||
        !cad.ProjectOnSpecificEdge(Mix(a, b, .5), e, projected, dm)) continue;
    if (da <= .005) left.insert(e);
    if (db <= .005) right.insert(e);
    if (std::min({da, db, dm}) > std::hypot(a.x - b.x, a.z - b.z)) continue;
    const auto [i, j] = cad.EdgeVertices(e);
    const auto [f, g] = cad.EdgeFaces(e);
    std::cout << "edge " << e << " vertices " << i << " " << j << " faces " << f << " " << g
              << " d(a,mid,b) " << da << " " << dm << " " << db << "\n";
  }
  unsigned shared = 0;
  for (int e : left) shared += right.count(e);
  for (int face = 0; face < int(cad.NumFaces()); ++face) {
    for (const auto& chain : cad.CurveChains(face, -1, true, {}, {0, 1, 0}, plane_tol)) {
      bool first = false, last = false;
      for (const auto& seg : chain) {
        first |= left.count(seg.edge_id) != 0;
        last |= right.count(seg.edge_id) != 0;
      }
      if (!first && !last) continue;
      std::cout << "face " << face << " contains(a,b) " << first << " " << last << " chain";
      for (const auto& seg : chain) std::cout << " " << seg.edge_id;
      std::cout << "\n";
      shared += first && last;
    }
  }
  std::cout << "eligible edges at endpoints " << left.size() << " " << right.size()
            << " common single edges or per-face chains " << shared << "\n";
  if (left.empty() || right.empty()) throw std::runtime_error("Missing endpoint support");
}

void CheckCache(const CADModel3D& forward, const CADModel3D& reverse) {
  size_t tested = 0, differing = 0;
  for (int e = 0; e < int(forward.NumEdges()); ++e) {
    const auto [f, g] = forward.EdgeFaces(e);
    if (f < 0 || g < 0 || f == g || !forward.FacesSmoothAdjacent(f, g)) continue;
    const auto [lo, hi] = forward.EdgeParamBounds(e);
    Point p{}, tangent{};
    if (!forward.EvaluateEdge(e, .5 * (lo + hi), p, tangent)) continue;
    const auto a = forward.ProjectOnSpecificFace(p, f);
    const auto b = forward.ProjectOnSpecificFace(p, g);
    if (!a.valid || !b.valid) continue;
    const auto n = Mix(a.normal, b.normal, .65);
    for (double d : {-.01, .01, -.1, .1, -1., 1.}) {
      const Point q{p.x + d * n.x, p.y + d * n.y, p.z + d * n.z};
      auto near = forward.ProjectOnSpecificFace(q, g);
      auto far = forward.ProjectOnSpecificFace(q, f);
      if (near.distance > far.distance) std::swap(near, far);
      if (!near.valid || !near.in_trim || !far.valid || !far.in_trim || !(far.distance > near.distance + 1e-9)) continue;
      const double small = .5 * (near.distance + far.distance), large = 1.01 * far.distance;
      const CADEntityAssociation seed{2, far.face_id, far.u, far.v, 0., true};
      const auto narrow = forward.ProjectLocal(q, seed, small);
      const auto wide_warm = forward.ProjectLocal(q, seed, large);
      const auto wide = reverse.ProjectLocal(q, seed, large);
      const auto narrow_warm = reverse.ProjectLocal(q, seed, small);
      if (!narrow.valid || !wide.valid || !narrow.in_trim || !wide.in_trim) continue;
      ++tested;
      auto changed = [](const CADProjection& x, const CADProjection& y) {
        return !y.valid || !y.in_trim || x.face_id != y.face_id || std::abs(x.distance - y.distance) > 1e-10;
      };
      if (changed(narrow, narrow_warm) || changed(wide, wide_warm)) {
        if (++differing <= 3)
          std::cout << "cache edge " << e << " faces " << far.face_id << " " << near.face_id << " q " << q.x << " " << q.y << " "
                    << q.z << " uv " << seed.u << " " << seed.v << " radii " << small << " " << large
                    << " cold " << narrow.face_id << " " << wide.face_id << " warm "
                    << narrow_warm.face_id << " " << wide_warm.face_id << "\n";
      }
    }
  }
  std::cout << "cache both valid " << tested << " different " << differing << "\n";
  if (tested != 223 || differing) throw std::runtime_error("CRMHL two-radius projection regression");
}
}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const auto model = CADModel3D::Load(argv[1], "IN");
  std::cout << std::setprecision(17);
  InspectContour(*model, {189.3603819704915, 0, 282.8930841553018}, {199.7515377002665, 0, 287.7347917973561});
  const auto control = CADModel3D::Load(argv[1], "IN");
  CheckCache(*model, *control);
}
