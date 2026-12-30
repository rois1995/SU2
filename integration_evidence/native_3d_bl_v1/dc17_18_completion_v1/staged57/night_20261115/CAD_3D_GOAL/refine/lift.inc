using Local = std::array<unsigned,4>;
using Coordinate = std::array<int64_t,3>;
struct Lift {
  Vertex vertex;
  Coordinate p{};
  int64_t z = 0;
};

struct Children {
  std::vector<Local> cells = {{0,1,2,3}};
  std::vector<Lift> points;
  std::vector<unsigned> flags;
  unsigned bad=0, reasons=0;

  // All coordinates lie in a 2^20 simplex. Each 3x3 determinant fits in
  // 64 bits and a height-weighted sum of five fits in 128.
  int64_t orient(const Local& cell) const {
    const auto& a = points[cell[0]].p;
    const auto diff = [&](unsigned i) {
      const auto& b = points[cell[i]].p;
      return Coordinate{b[0]-a[0], b[1]-a[1], b[2]-a[2]};
    };
    const auto u=diff(1), v=diff(2), w=diff(3);
    return u[0]*(v[1]*w[2]-v[2]*w[1]) + u[1]*(v[2]*w[0]-v[0]*w[2]) + u[2]*(v[0]*w[1]-v[1]*w[0]);
  }

  void insert(Lift knot) {
    const unsigned idx=points.size();
    points.push_back(knot);
    struct Face {
      Local cone{};
      int64_t sign;
      unsigned count;
    };
    std::map<std::array<unsigned,3>,Face> cavity;
    size_t kept=0;
    for (auto cell : cells) {
      std::array<int64_t,4> volume;
      __int128 delta=0;
      for (unsigned i=0; i<4; ++i) {
        Local t=cell;
        t[i]=idx;
        volume[i]=orient(t);
        delta += __int128(volume[i]) * (__int128(knot.z)-points[cell[i]].z);
      }
      // Symbolically lower the last knot on a tie. ID ordering is global,
      // hence restrictions on a shared face agree across owners.
      if (delta>0) {
        cells[kept++]=cell;
        continue;
      }
      for (unsigned i=0; i<4; ++i) {
        std::array<unsigned,3> f{cell[(i+1)%4],cell[(i+2)%4],cell[(i+3)%4]};
        std::sort(f.begin(),f.end());
        auto& face=cavity[f];
        if (++face.count>2) throw std::runtime_error("Nonmanifold insertion");
        face.cone=cell;
        face.cone[i]=idx;
        face.sign=volume[i];
      }
    }
    if (kept == cells.size()) throw std::runtime_error("Hidden chord point");
    cells.resize(kept);
    for (const auto& item : cavity) {
      const auto& face=item.second;
      if (face.count==2) continue;
      if (face.sign<0) throw std::runtime_error("Non-star lifted cavity");
      if (face.sign>0) cells.push_back(face.cone);
    }
  }

  void split(const Edge& edge,const Cut& c) {
    auto [a,b]=edge;
    if (points[a].vertex.id > points[b].vertex.id) std::swap(a,b);
    for (unsigned i=0; i<c.position.size(); ++i) {
      const auto step=c.position[i];
      const double t=double(step)/Cut::D;
      Lift knot;
      knot.vertex=sample(points[a].vertex,points[b].vertex,c,t,c.id+i);
      if (a) knot.p[a-1]=Cut::D-step;
      if (b) knot.p[b-1]=step;
      const double depth=t*(1.-t)*c.length*c.length*double(1u<<30);
      if (!(depth>=1. && depth < double(Id(1)<<59))) throw std::runtime_error("Invalid lift");
      knot.z=-std::llround(depth);
      insert(knot);
    }
  }
};
