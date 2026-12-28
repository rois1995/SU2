// Diagnostic candidates only. Probe both directions without using equal native parameters.
#include "CNativeCADReference3D.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace SU2NativeCAD;
double distance(Point a, Point b) {
  return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
}
double dot(Point a, Point b) {
  return a.x*b.x+a.y*b.y+a.z*b.z;
}
struct Match {
  int edge = -1;
  double u = 0, gap = 1e30, tangent = 0, cosine = 0;
  bool normals = false;
};
int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const auto model = CADModel3D::Load(argv[1],"M");
  const auto& m = *model;
  const int count = int(m.NumEdges());
  if (count != 30 || m.NumFaces()!=8) throw std::runtime_error("M6 IGES inventory");
  std::cout << std::setprecision(11);
  for (int i=0; i<count; ++i) {
    auto [f,other] = m.EdgeFaces(i);
    if (f<0 || other>=0) throw std::runtime_error("expected unpaired edges");
    const auto [lo,hi] = m.EdgeParamBounds(i);
    constexpr int n = 64;
    std::vector<Match> samples;
    for (int k=0; k<n; ++k) {
      Point p{}, t{};
      if (!m.EvaluateEdge(i, lo+(hi-lo)*(k+.5)/n,p,t)) throw std::runtime_error("edge");
      Match best;
      for (int j=0; j<count; ++j) {
        if (m.EdgeFaces(j).first==f) continue;
        const auto [a,b]=m.EdgeParamBounds(j);
        if (!(a<b)) continue;
        Point q{}, tj{};
        double u=0, error=0;
        auto observe = [&](double candidate) {
          if (!m.EvaluateEdge(j,candidate,q,tj)) return;
          const double gap=distance(p,q);
          if (gap<best.gap) best={j,(candidate-a)/(b-a),gap,dot(t,tj)};
        };
        observe(a);
        observe(b);
        if (m.ProjectOnSpecificEdgeParam(p,j,q,u,error)) observe(u);
      }
      if (best.edge<0) throw std::runtime_error("missing candidate");
      const auto pa=m.ProjectOnSpecificFace(p,f,false,true);
      const auto pb=m.ProjectOnSpecificFace(p,m.EdgeFaces(best.edge).first,false,true);
      best.normals=pa.valid && pb.valid && dot(pa.normal,pa.normal)>.99 && dot(pb.normal,pb.normal)>.99;
      if(best.normals) best.cosine=dot(pa.normal,pb.normal);
      samples.push_back(best);
    }
    for (int k=0,h; k<n; k=h) {
      double gap=0, tangent=1, normal=1;
      int normals=0,reversals=0;
      for (h=k;h<n && samples[h].edge==samples[k].edge;++h) {
        const auto& s=samples[h];
        gap=std::max(gap,s.gap);
        tangent=std::min(tangent,std::abs(s.tangent));
        if (s.normals) {normal=std::min(normal,std::abs(s.cosine));++normals;}
        if (h>k && (s.u-samples[h-1].u)*s.tangent<=0) ++reversals;
      }
      const auto j=samples[k].edge;
      std::cout<<"match "<<i<<" f"<<f<<" ["<<k<<","<<h<<") "<<j<<" f"<<m.EdgeFaces(j).first
               <<" target="<<samples[k].u<<","<<samples[h-1].u<<" gap_mm="<<gap*1000
               <<" tan="<<tangent<<" normal="<<normal<<" n="<<normals<<" reversed="<<reversals<<'\n';
    }
  }
}
