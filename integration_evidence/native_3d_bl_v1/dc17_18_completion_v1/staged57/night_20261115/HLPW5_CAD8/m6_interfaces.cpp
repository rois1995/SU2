// Read-only chart and edge diagnostics on the same IGES authority used in the solver.
#include "CNativeCADReference3D.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <stdexcept>

using SU2Native3D::Point;
using SU2NativeCAD::CADModel3D;
constexpr double tol = .0001;  // M6 wall in metres
using Signs = std::array<int,8>;

double dot(Point a, Point b) {
  return a.x*b.x+a.y*b.y+a.z*b.z;
}

Point normal(const Point& a, const Point& b, const Point& c) {
  const Point u{b.x-a.x,b.y-a.y,b.z-a.z}, v{c.x-a.x,c.y-a.y,c.z-a.z};
  Point w{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
  double length=std::sqrt(dot(w,w));
  if (!(length>0)) throw std::runtime_error("degenerate input");
  return {w.x/length,w.y/length,w.z/length};
}

void compare_edges(const CADModel3D& cad,const Signs& sign) {
  int shared=0,pairs=0;
  for (int i=0;i<30;++i) {
    auto [f,g] = cad.EdgeFaces(i);
    if (f<0) throw std::runtime_error("unowned edge");
    shared += g>=0;
    for (int j=i+1;j<30;++j) {
      auto [h,k] = cad.EdgeFaces(j);
      if (f==h || g>=0 || k>=0) continue;
      double worst=0,least=1;
      int samples=0,agreement=0;
      for (int e : {i,j}) {
        auto [a,b]=cad.EdgeParamBounds(e);
        for (int l=0;l<=32;++l) {
          Point q,t,r;
          double d;
          if (!cad.EvaluateEdge(e,l==32? b:a+(b-a)*l/32,q,t) ||
              !cad.ProjectOnSpecificEdge(q,e==i?j:i,r,d) || !std::isfinite(d) || d>tol) break;
          ++samples;
          worst=std::max(worst,d);
          if (!l || l==32) continue;
          auto x=cad.ProjectOnSpecificFace(q,f,false,true);
          auto y=cad.ProjectOnSpecificFace(q,h,false,true);
          if (x.valid && y.valid && x.in_trim && y.in_trim && sign[f] && sign[h] &&
              x.distance<=tol && y.distance<=tol && dot(x.normal,x.normal)>.99 && dot(y.normal,y.normal)>.99) {
            least=std::min(least,sign[f]*sign[h]*dot(x.normal,y.normal));
            ++agreement;
          }
        }
        if (samples<33) break;
      }
      if (samples!=66) continue;
      ++pairs;
      std::cout << "edge_pair " << i << "/" << j << " faces=" << f << "/" << h
                << " adjacent=" << cad.FacesAdjacent(f,h) << " same_vertex=" << cad.FacesShareVertex(f,h)
                << " gap_mm=" << 1000*worst << " bilateral_normal_samples=" << agreement;
      if (agreement) std::cout << " min_signed=" << least;
      std::cout << '\n';
    }
  }
  std::cout << "topology shared_edges=" << shared << " sampled_pairs=" << pairs
            << " smooth=" << cad.NumSmoothSeams() << '\n';
}

void observe(const CADModel3D& cad,const Signs& sign,int tag,int alt,const Point p[3]) {
  const Point n=normal(p[0],p[1],p[2]);
  static constexpr double w[13][3] = {
    {1,0,0},{0,1,0},{0,0,1},{.5,.5,0},{0,.5,.5},{.5,0,.5},{1./3,1./3,1./3},
    {2./3,1./6,1./6},{1./6,2./3,1./6},{1./6,1./6,2./3},{.25,.375,.375},{.375,.25,.375},{.375,.375,.25}};
  std::set<int> used;
  double max_d=0,min_signed=1;
  int resolved=0;
  for (const auto& a:w) {
    const Point q{a[0]*p[0].x+a[1]*p[1].x+a[2]*p[2].x,
                  a[0]*p[0].y+a[1]*p[1].y+a[2]*p[2].y,
                  a[0]*p[0].z+a[1]*p[1].z+a[2]*p[2].z};
    SU2NativeCAD::CADProjection best;
    for (int f=0;f<8;++f) {
      auto r=cad.ProjectOnSpecificFace(q,f,false,true);
      if (r.valid && r.in_trim && (!best.valid || r.distance<best.distance)) best=r;
    }
    if (!best.valid) continue;
    int f=best.face_id;
    used.insert(f);
    max_d=std::max(max_d,best.distance);
    if (!sign.at(f) || dot(best.normal,best.normal)<.99) continue;
    min_signed=std::min(min_signed,sign.at(f)*dot(best.normal,n));
    ++resolved;
  }
  std::cout << "disk " << tag << " alt=" << alt << " resolved=" << resolved
            << " face_mm=" << 1000*max_d << " min_signed=" << min_signed << " charts=";
  for (int f:used) std::cout << f << ',';
  std::cout << '\n';
}

int main(int argc,char** argv) {
  if (argc!=3) return 2;
  MPI_Init(&argc,&argv);
  auto cad=CADModel3D::Load(argv[1],"M");
  if (cad->NumFaces()!=8 || cad->NumEdges()!=30) return 3;
  std::ifstream in(argv[2]);
  Signs sign{}, recorded{}, positive{}, negative{};
  int count,face,tag,alt;
  in >> count;
  if (count!=5) return 4;
  for (int i=0;i<count;++i) {
    int s;
    in >> face >> s;
    recorded.at(face)=s;
  }
  std::cout << std::setprecision(12);
  int rows=0;
  while (in >> tag >> alt >> face) {
    Point p[3];
    for (auto& a:p) if (!(in >> a.x >> a.y >> a.z)) return 5;
    if (!tag) {
      if (rows) return 6;
      Point q{};
      for (auto a:p) { q.x+=a.x/3; q.y+=a.y/3; q.z+=a.z/3; }
      auto r=cad->ProjectOnSpecificFace(q,face,false,true);
      if (!r.valid || !r.in_trim || r.distance>tol) continue;
      double d=dot(r.normal,normal(p[0],p[1],p[2]));
      positive.at(face)+=d>.25;
      negative.at(face)+=d<-.25;
      continue;
    }
    if (!rows) {
      for (int f=0;f<8;++f) {
        if (positive[f] && !negative[f]) sign[f]=1;
        if (negative[f] && !positive[f]) sign[f]=-1;
        std::cout << "sign " << f << " pos=" << positive[f] << " neg=" << negative[f]
                  << " solver=" << recorded[f] << " measured=" << sign[f] << '\n';
        if (recorded[f] && sign[f] && recorded[f]!=sign[f]) return 7;
        if (recorded[f]) sign[f]=recorded[f];
      }
      compare_edges(*cad,sign);
    }
    observe(*cad,sign,tag,alt,p);
    ++rows;
  }
  MPI_Finalize();
  return rows==12 && in.eof()?0:8;
}
