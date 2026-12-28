// Read-only inspection of the B-Rep join found from the two original HLPW5 endpoints.
#include "CNativeCADReference3D.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
using namespace SU2NativeCAD;
int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const auto model = CADModel3D::Load(argv[1], "IN");
  const auto& m = *model;
  std::cout << std::setprecision(16);
  if (!m.FacesAdjacent(10,11)) throw std::runtime_error("No common seam");
  std::cout << "smooth 10 11 " << m.FacesSmoothAdjacent(10,11) << "\n";
  for (int id : m.VertexIncidentEdges(48)) {
    const auto [a,b] = m.EdgeVertices(id);
    const auto [f,g] = m.EdgeFaces(id);
    const auto [lo,hi] = m.EdgeParamBounds(id);
    double max_y = 0;
    for (int i=0; i<=64; ++i) {
      Point p{}, t{};
      if (!m.EvaluateEdge(id,lo+(hi-lo)*i/64.,p,t)) throw std::runtime_error("Cannot evaluate");
      max_y = std::max(max_y,std::abs(p.y));
      if (i==0 || i==64)
        std::cout << "end " << id << " at " << p.x << " " << p.y << " " << p.z << " tangent " << t.x << " " << t.y << " " << t.z << "\n";
    }
    std::cout << "edge " << id << " faces " << f << " " << g << " vertices " << a << " " << b
              << " smooth " << m.EdgeIsSmoothSeam(id) << " max_y " << max_y << "\n";
  }
  for (int face : {10,11}) {
    for (int id : m.FaceIncidentEdges(face)) {
      const auto [a,b] = m.EdgeFaces(id);
      std::cout << "incident " << face << " edge " << id << " faces " << a << " " << b << "\n";
    }
    for (auto list : m.CurveChains(face,-1,true,{}, {0,1,0},5e-4)) {
      std::cout << "chain " << face;
      for (auto seg : list) std::cout << " " << seg.edge_id << "/" << seg.dir;
      std::cout << "\n";
    }
  }
}
