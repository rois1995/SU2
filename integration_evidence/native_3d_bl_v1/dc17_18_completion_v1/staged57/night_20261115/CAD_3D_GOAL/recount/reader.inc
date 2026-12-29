#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include "CNativeMesh3D.hpp"

using namespace SU2Native3D;
using Vec3 = std::array<double,3>;
using Vector = Vec3;
struct WallSurfaceMesh {
  std::vector<Point> coords;
  std::vector<std::array<unsigned,3>> triangles;
};
struct BLWallFrame {
  std::vector<double> h0_loc, miter_scale;
  std::vector<unsigned> vertex_spec;
  std::vector<Vector> growth_dir;
};
struct BLWallSpec { double growth; };
struct IndexedLayer { struct Source { int face, layer, columns; }; };

// kernels

extern "C" int score(int count, int vertices, int nfaces, int layer, const double (*table)[15],
                     const int (*indices)[3], const int* faces, const int (*slots)[4],
                     const double (*xyz)[4][3], const double (*transitioned)[4][6],
                     const double (*reference)[3], double (*out)[6]) {
  auto tensor=[](const double* m) { return Tensor{m[0],m[1],m[2],m[3],m[4],m[5]}; };
  WallSurfaceMesh wall;
  BLWallFrame frame;
  std::vector<BLWallSpec> specs;
  std::vector<Tensor> sensor;
  for (int i=0; i<vertices; ++i) {
    const auto* p=table[i];
    wall.coords.push_back({p[0],p[1],p[2]});
    frame.growth_dir.push_back({p[3],p[4],p[5]});
    frame.miter_scale.push_back(p[6]);
    frame.h0_loc.push_back(p[7]);
    frame.vertex_spec.push_back(i);
    specs.push_back({p[8]});
    sensor.push_back(tensor(p+9));
  }
  for (int i=0; i<nfaces; ++i) {
    std::array<unsigned,3> tri;
    for (int j=0; j<3; ++j) {
      if (indices[i][j]<0 || indices[i][j]>=vertices) return 1;
      tri[j]=indices[i][j];
    }
    wall.triangles.push_back(tri);
  }
  for (int i=0; i<count; ++i) {
    int labels=0;
    Tetrahedron tet;
    std::array<Tensor,4> m;
    for (int j=0; j<4; ++j) {
      const auto* p=xyz[i][j];
      tet[j]={p[0],p[1],p[2]};
      labels |= slots[i][j]<<(2*j);
      m[j]=tensor(transitioned[i][j]);
    }
    m=RowField(wall,frame,specs,sensor,{faces[i],layer,labels},m);
    const std::array<const Tensor*,4> field{&m[0],&m[1],&m[2],&m[3]};
    const auto a=NodalShape(tet,field), b=FactoredShape(tet,field);
    double length=0.;
    for (int j=0; j<3; ++j)
      for (int k=j+1; k<4; ++k)
        length=std::max(length,MetricLength(tet[j],tet[k],m[j],m[k]));
    if (!(reference[i][0]>0 && reference[i][1]>0 && reference[i][2]>0)) return 2;
    out[i][0]=a.mean_ratio;
    out[i][1]=a.minimum_scaled_jacobian;
    out[i][2]=out[i][5]=length;
    out[i][3]=b.mean_ratio;
    out[i][4]=b.minimum_scaled_jacobian;
  }
  return 0;
}
