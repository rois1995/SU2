// Read directed triangles, keep the same STEP/IGES face for all seven projection calls.
#include "CNativeCADReference3D.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>

using SU2Native3D::Point;

int main(int argc, char **argv) {
  if (argc != 5) return 2;
  MPI_Init(&argc, &argv);
  const auto model = SU2NativeCAD::CADModel3D::Load(argv[1], argv[2]);
  std::ifstream in(argv[3]);
  std::ofstream out(argv[4]);
  out << std::setprecision(17);
  int id, face;
  unsigned rows = 0;
  while (in >> id >> face) {
    Point p[3];
    for (auto& pt : p)
      if (!(in >> pt.x >> pt.y >> pt.z)) return 3;
    auto delta = [&](int k) {return Point{p[k].x-p[0].x,p[k].y-p[0].y,p[k].z-p[0].z};};
    const auto a = delta(1), b = delta(2);
    const Point n{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    const double area2 = std::hypot(n.x,n.y,n.z);
    const Point c{(p[0].x+p[1].x+p[2].x)/3,(p[0].y+p[1].y+p[2].y)/3,(p[0].z+p[1].z+p[2].z)/3};
    const auto mid = model->ProjectOnSpecificFace(c,face,false,true);
    const auto& m = mid.normal;
    const auto norm = std::hypot(m.x,m.y,m.z);
    bool valid = mid.valid && mid.in_trim && norm > .5 && area2 > 0;
    const double dot = valid ? (n.x*m.x+n.y*m.y+n.z*m.z)/(area2*norm) : 0.;
    double worst = valid ? mid.distance : 0.;
    for (int i = 0; i < 3; ++i) {
      auto q = p[(i+1)%3];
      const auto v = model->ProjectOnSpecificFace(p[i],face,false,false);
      const Point z{(p[i].x+q.x)/2,(p[i].y+q.y)/2,(p[i].z+q.z)/2};
      const auto edge = model->ProjectOnSpecificFace(z,face,false,false);
      valid &= v.valid && edge.valid && edge.in_trim;
      if (v.valid && edge.valid) worst = std::max({worst, v.distance, edge.distance});
    }
    out << id << ' ' << valid << ' ' << dot << ' ' << worst << '\n';
    ++rows;
  }
  out.close();
  MPI_Finalize();
  return rows && in.eof() && out ? 0 : 1;
}
