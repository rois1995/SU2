#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <deque>
#include <iostream>
#include <vector>
struct Point {
  double x, y, z;
};
#include "core.inc"
using namespace coverage;
int main() {
  const Grid grid(4.), uv(8.);
  const I k = uv.Coord(4.), r = grid.Radius(.02);
  const std::array<Point, 4> box{{{0, 0, 0}, {4, 0, 0}, {4, 4, 0}, {0, 4, 0}}};
  const std::array<Point, 4> gap{{{.47, 1.73, 0}, {.69, 1.73, 0}, {.69, 1.95, 0}, {.47, 1.95, 0}}};
  Targets wall;
  for (int i = 0; i < 4; ++i) {
    const int j = (i + 1) % 4;
    wall.push_back({{grid.Position(box[i]), grid.Position(box[j]), grid.Position(gap[j])}, 0});
    wall.push_back({{grid.Position(box[i]), grid.Position(gap[j]), grid.Position(gap[i])}, 0});
  }
  const BVH tree(wall);
  Atlas atlas(grid, tree, r);
  atlas.radius = r;
  auto& t = atlas.boundaries.emplace_back();
  auto loop = [&](Trim& trim, const auto& xy) {
    trim.band = 4;
    for (int i = 0; i < 4; ++i)
      for (auto v : {i, (i + 1) % 4}) trim.ring.push_back({uv.Coord(xy[v].x), uv.Coord(xy[v].y)});
    trim.index(0, 8);
  };
  loop(t, box);
  loop(t.holes.emplace_back(), gap);
  Net net;
  const I pad = t.band + 128;
  net.box = {-pad, k + pad, -pad, k + pad};
  const auto pos = [&](int i) { return grid.Coord(((k + 2 * pad) * (i / 5.) - pad) / uv.scale); };
  for (int i = 0; i < 6; ++i)
    for (int j = 0; j < 6; ++j) net.c[i][j] = {pos(i), pos(j), 0};
  atlas.Tile(net, false);
  std::cout << "tiles " << atlas.tiles << " targets " << atlas.inside.size() << " clipped " << atlas.clipped.size()
            << std::endl;
  const BVH target(std::move(atlas.inside));
  Cover f{target};
  int passed = 0;
  for (auto& a : wall) {
    const bool ok = f.prove(a, r);
    passed += ok;
    std::cout << ok << " visits " << f.visits << " clip " << atlas.edge_work << std::endl;
  }
  const bool bridge = f.prove({{grid.Position(box[0]), grid.Position(box[2]), grid.Position(box[3])}, 0}, r);
  std::cout << "complete " << passed << "/8 bridge " << bridge << std::endl;
  assert(passed == 8 && !bridge);
}
