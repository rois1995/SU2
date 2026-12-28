// Independent interior check of the six candidate triangles nearest the M6 limit.
#include "CNativeCADReference3D.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

using SU2Native3D::Point;

int main(int argc,char** argv) {
  if (argc!=3) return 2;
  MPI_Init(&argc,&argv);
  auto cad=SU2NativeCAD::CADModel3D::Load(argv[1],"M");
  if (cad->NumFaces()!=8 || cad->NumEdges()!=30) return 3;
  std::ifstream in(argv[2]);
  int count,face,tag,alt;
  in >> count;
  if (count!=5) return 4;
  for (int i=0;i<count;++i) {
    int s;
    in >> face >> s;
  }
  std::cout << std::setprecision(16);
  constexpr int intervals=96;  // contains all 13 sample positions
  const auto point = [](const Point p[3], int i, int j) {
    double a=double(i)/intervals,b=double(j)/intervals,c=double(intervals-i-j)/intervals;
    return Point{a*p[0].x+b*p[1].x+c*p[2].x,a*p[0].y+b*p[1].y+c*p[2].y,a*p[0].z+b*p[1].z+c*p[2].z};
  };
  int rows=0;
  while (in >> tag >> alt >> face) {
    Point p[3];
    for (auto& a:p) if (!(in >> a.x >> a.y >> a.z)) return 5;
    if (!tag) continue;
    int mi=0,mj=0,samples=0,over=0;
    double peak=-1,coarse=-1;
    for (int i=0;i<=intervals;++i) for (int j=0;j<=intervals-i;++j) {
      auto q=point(p,i,j);
      auto r=cad->ProjectToFace(q,-1,nullptr,25.,true);
      double d=r.valid && r.in_trim?r.distance:25.;
      Point e;
      double dist=d;
      if (cad->ProjectToAnyEdge(q,d,e,dist)>=0) d=std::min(d,dist);
      if (!(d>=0 && d<25.)) throw std::runtime_error("unresolved sample");
      if (d>peak) { mi=i; mj=j; peak=d; }
      if (!(i%2 || j%2)) coarse=std::max(coarse,d);
      over+=d>.0001;
      ++samples;
    }
    Point worst=point(p,mi,mj);
    double independent=25.;
    for (int f=0;f<8;++f) {
      auto r=cad->ProjectOnSpecificFace(worst,f,false,false);
      if (r.valid && r.in_trim) independent=std::min(independent,r.distance);
    }
    for (int i=0;i<30;++i) {
      double d=0;
      Point q;
      if (cad->ProjectOnSpecificEdge(worst,i,q,d)) independent=std::min(independent,d);
    }
    if (samples!=4753) return 6;
    std::cout << "dense " << tag << " alt=" << alt << " count=" << samples << " over=" << over
              << " max48_mm=" << 1000*coarse << " max96_mm=" << 1000*peak << " full_scan_mm=" << 1000*independent
              << " ij=" << mi << "," << mj << " sample_m=" << worst.x << "," << worst.y << "," << worst.z << std::endl;
    ++rows;
  }
  MPI_Finalize();
  return rows==12 && in.eof()?0:7;
}
