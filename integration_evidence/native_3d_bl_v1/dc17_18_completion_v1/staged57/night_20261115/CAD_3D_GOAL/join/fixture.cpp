#include <queue>
#include "Eigen/SparseCholesky"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <vector>

using Id = uint64_t;
struct Point { double x, y, z; };
struct Tensor { double xx, xy, xz, yy, yz, zz; };
using Vec3 = std::array<double,3>;
struct WallSurfaceMesh {
  std::vector<Point> coords;
  std::vector<std::array<uint32_t,3>> triangles;
};
#include "base.inc"
#include "CNativeLocalBLFront.inc"

void Require(bool ok) {
  if (!ok) throw std::logic_error("Invalid adaptive front");
}

using Tet = std::array<Id,4>;
using Face = std::array<Id,3>;

template<class Function>
int Test(Function run) {
  try {
    run();
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "SECTIONS " << e.what() << std::endl;
    return 1;
  }
}

extern "C" int Run(unsigned nv, unsigned nf, unsigned nr, unsigned layers, unsigned width,
                   const double* coords, const uint32_t* faces, const uint32_t* folds, const uint8_t* kind,
                   const double* metric, const double* law, const uint32_t* last, const uint32_t* rank,
                   const uint32_t* counts, const double* normals, const uint8_t* side,
                   size_t count, Tet* cells, size_t cover, Face* skin) {
  return Test([&] {
    WallSurfaceMesh wall;
    std::vector<Tensor> field;
    std::vector<front::Ridge> ridges;
    for (unsigned i = 0; i < nv; ++i) {
      auto x = coords + 3*i;
      wall.coords.push_back({x[0],x[1],x[2]});
      auto m = metric + 6*i;
      field.push_back({m[0],m[1],m[2],m[3],m[4],m[5]});
    }
    for (unsigned i = 0; i < nf; ++i) {
      auto t = faces + 3*i;
      wall.triangles.push_back({t[0],t[1],t[2]});
    }
    for (unsigned i = 0; i < nr; ++i) {
      auto e = folds + 4*i;
      ridges.push_back({e[0],e[1],e[2],e[3]});
    }
    front::Layout layout;
    layout.Build(wall, ridges, std::vector<uint8_t>(kind,kind+nv), field);
    auto key = [&](unsigned v, unsigned k) { return Id(v)*(layers+1)+k; };
    for (unsigned f = 0; f < nf; ++f)
      for (unsigned j = 0; j < 3; ++j) {
        const auto v = wall.triangles[f][j];
        if (counts[key(v,last[v])]) Require(layout.side[f][j] == side[3*f+j]);
      }
    std::vector<front::Section> low(nv), high(nv);
    std::vector<unsigned> selected;
    for (unsigned v = 0; v < nv; ++v) {
      if (layout.line[v] == UINT32_MAX) {
        Require(counts[key(v,last[v])] == 0);
        continue;
      }
      const auto& arc = layout.sector[layout.line[v]];
      for (unsigned j = 0; j < 2; ++j) {
        const auto d = arc.Direction(j);
        const auto* n = normals + v*6 + j*3;
        const double err = Norm(Sub(d, Vec3{n[0],n[1],n[2]}));
        Require(err < 1.e-10);
      }
    }
    std::vector<std::array<bool,2>> reverse;
    for (const auto& ridge : ridges) {
      std::array<bool,2> one{};
      for (unsigned i = 0; i < 2; ++i) {
        const auto v = ridge[i];
        const auto& t = wall.triangles[ridge[2]];
        const auto slot = std::find(t.begin(),t.end(),v)-t.begin();
        Require(slot < 3);
        one[i] = layout.side[ridge[2]][slot];
        selected.push_back(v);
      }
      reverse.push_back(one);
    }
    std::sort(selected.begin(),selected.end());
    selected.erase(std::unique(selected.begin(),selected.end()),selected.end());
    const front::Sector regular{};
    size_t produced = 0, outer = 0;
    for (unsigned k = 1; k <= layers; ++k) {
      for (auto v : selected) {
        const auto& sector = layout.line[v] == UINT32_MAX ? regular : layout.sector[layout.line[v]];
        const auto* target = law + 3*v;
        const double requested = k == 1 ? target[0] : low[v].step*target[1];
        const double delta = k > last[v] ? 0. : ColumnStep(requested,target[2]-low[v].depth);
        const Id id = key(v,k)*width;
        Id end = id-1;
        high[v] = low[v].Advance(sector,id,end,delta,target[1],target[0]);
        const auto actual = std::min(k,last[v]);
        Require(high[v].arc.intervals == counts[key(v,actual)]);
        Require(high[v].arc.first == key(v,actual)*width && high[v].level == actual);
        Require(std::abs(high[v].step - target[0]*std::pow(target[1],int(actual)-1)) <= 2.e-14*requested);
        if (k > last[v]) Require(high[v].depth == low[v].depth && high[v].arc.first == low[v].arc.first);
      }
      for (unsigned i = 0; i < ridges.size(); ++i) {
        const auto a = ridges[i][0], b = ridges[i][1];
        const auto pair = [&](const std::vector<front::Section>& section) {
          return std::array<front::Arc,2>{{section[a].Path(a,reverse[i][0]),section[b].Path(b,reverse[i][1])}};
        };
        auto order = [&](unsigned v) {
          return std::make_pair(low[v].depth+.5*(high[v].depth-low[v].depth),rank[v]);
        };
        front::Connect(pair(low),pair(high),unsigned(order(b)<order(a)),[&](Tet t, size_t, unsigned) {
          Require(produced < count);
          cells[produced++] = t;
        });
        if (k == layers) front::Cover(pair(high),[&](Face t, size_t, unsigned) {
          Require(outer < cover);
          skin[outer++] = t;
        });
      }
      high.swap(low);
    }
    Require(produced == count && outer == cover);
    std::cout << "SECTIONS lines=" << layout.sector.size() << " strip=" << produced << " triangles=" << outer << std::endl;
  });
}

extern "C" int Finish(size_t count, const Face* initial, const Face* dest, const Face* keys, size_t limit,
                      Tet* links, size_t coarse, Face* remaining) {
  return Test([&] {
    size_t m = 0, n = 0;
    for (size_t i = 0; i < count; ++i) {
      auto f = initial[i];
      if (front::Close(f,dest[i],keys[i],[&](Tet t) {
            Require(m < limit);
            links[m++] = t;
          })) {
        Require(n < coarse);
        remaining[n++] = f;
      }
    }
    Require(m == limit && n == coarse);
  });
}
extern "C" int Motion(unsigned nv, unsigned nf, unsigned nr, unsigned layers, unsigned width,
                      const double* coords, const uint32_t* faces, const uint32_t* folds, const uint8_t* kind,
                      const double* metric, const double* law, const uint32_t* last, const uint32_t* rank,
                      const uint32_t* counts, const double* normals, const uint8_t* side,
                      const uint8_t* fixed, const Vec3* ray, const double* reach, const Vec3* first,
                      size_t count, const Id* sites, Vec3* points, uint8_t* movable) {
  return Test([&] {
    WallSurfaceMesh wall;
    std::vector<Tensor> field;
    std::vector<front::Ridge> ridges;
    for (unsigned i = 0; i < nv; ++i) {
      auto x = coords + 3*i;
      wall.coords.push_back({x[0],x[1],x[2]});
      auto m = metric + 6*i;
      field.push_back({m[0],m[1],m[2],m[3],m[4],m[5]});
    }
    for (unsigned i = 0; i < nf; ++i) {
      auto t = faces + 3*i;
      wall.triangles.push_back({t[0],t[1],t[2]});
    }
    for (unsigned i = 0; i < nr; ++i) {
      auto e = folds + 4*i;
      ridges.push_back({e[0],e[1],e[2],e[3]});
    }
    front::Layout layout;
    layout.Build(wall, ridges, std::vector<uint8_t>(kind,kind+nv), field);
    std::vector<uint8_t> open(nv);
    for (unsigned v = 0; v < nv; ++v) {
      const auto i = layout.line[v];
      open[v] = i != UINT32_MAX && last[v] > 1 && reach[v]*layout.sector[i].opening >= 1.;
      Require(bool(open[v]) == bool(counts[Id(v)*(layers+1)+last[v]]));
    }
    front::Extension smooth(wall, layout, {fixed,fixed+nv}, {ray,ray+nv}, {reach,reach+nv}, open);
    std::vector<front::Section> section(nv);
    std::vector<double> radius(nv);
    std::vector<uint8_t> mobile(nv);
    std::vector<Vec3> change(nv);
    for (auto v : smooth.free) mobile[v] = 1;
    const front::Sector regular{};
    size_t i = 0;
    for (unsigned k = 1; k <= layers; ++k) {
      for (unsigned v = 0; v < nv; ++v) {
        if (k > last[v]) continue;
        const auto s = layout.line[v];
        const auto& arc = s == UINT32_MAX ? regular : layout.sector[s];
        const auto* target = law + 3*v;
        const auto step = k == 1 ? target[0] : section[v].step*target[1];
        const auto delta = ColumnStep(step,target[2]-section[v].depth);
        Id end = 0;
        section[v] = section[v].Advance(arc,0,end,delta,target[1],target[0]);
        radius[v] = section[v].radius;
      }
      const auto field = smooth.Solve(radius);
      for (size_t j = 0; j < smooth.free.size(); ++j) change[smooth.free[j]] = field[j];
      while (i < count && (sites[i]/width)%(layers+1) == k) {
        const auto v = unsigned(sites[i]/width/(layers+1));
        const auto j = unsigned(sites[i]%width);
        Require(v < nv && k <= last[v] && j <= section[v].arc.intervals);
        auto p = Add(first[v], Scale(ray[v], section[v].depth - law[3*v] - radius[v]));
        p = Add(p,change[v]);
        if (radius[v] > 0.) {
          const auto& arc = layout.sector[layout.line[v]];
          p = Add(p,Scale(arc.Direction(double(j)/section[v].arc.intervals),radius[v]));
        }
        points[i] = p;
        movable[i] = k > 1 && (radius[v] > 0. || mobile[v]);
        ++i;
      }
    }
    Require(i == count);
    std::cout << "SECTIONS sites=" << i << " free=" << smooth.free.size() << std::endl;
  });
}
