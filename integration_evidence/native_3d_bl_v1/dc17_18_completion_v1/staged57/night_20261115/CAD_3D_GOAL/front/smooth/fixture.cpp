#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <type_traits>
#include <vector>

using V=std::array<double,3>;
struct Wall {
  std::vector<uint64_t> vertex_ids{0,7,8};
  std::vector<V> coords{{0.,0.,0.},{0.,1.,0.},{1.,0.,0.}};
  std::vector<std::array<uint32_t,3>> triangles{{0,1,2}};
  std::vector<uint32_t> tri_spec{1};
  std::vector<uint8_t> cad_has_diff{0,1,1};
  std::vector<V> plane_normal{{0.,1.,0.},{},{}},cad_normal{{},{0.,1.,0.},{1.,0.,0.}};
  std::vector<double> cad_k1{0.,3.,1.},cad_k2{0.,.0625,.27};
};

void sample(Wall& wall, bool restore_frame) {
  const std::vector<double> altitudes{.25,.25,.125};
  const std::string frame_path="frame.bin";
#include "wall.inc"
}

int main() {
  Wall original;
  sample(original,false);
  auto trial=original;
  trial.cad_normal[1][1]=.9;
  trial.cad_k2[2]=0.;
  sample(trial,true);
  if (trial.cad_normal!=original.cad_normal || trial.cad_k2!=original.cad_k2) return 1;
  const auto refuses=[](Wall bad) {
    try { sample(bad,true); } catch (const std::exception&) { return true; }
    return false;
  };
  trial.vertex_ids[2]=15;
  if (!refuses(trial)) return 2;
  trial=original;
  trial.triangles[0][1]=2;
  if (!refuses(trial)) return 3;
  trial=original;
  trial.cad_has_diff[0]=1;
  if (!refuses(trial)) return 4;
  std::ofstream("frame.bin",std::ios::binary|std::ios::app).put('X');
  if (!refuses(original)) return 5;
  std::ofstream("frame.bin",std::ios::binary|std::ios::trunc).put('X');
  if (!refuses(original)) return 6;
  std::cout << "Exact differential and plane data restored. Wrong identifiers, triangle, support, trailing byte and short file refused.\n";
}
