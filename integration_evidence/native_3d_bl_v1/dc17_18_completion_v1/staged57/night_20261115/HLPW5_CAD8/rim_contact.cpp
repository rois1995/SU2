// Compare every potentially touching pair from the full snapshot with both SU2 predicates.
#include "CNativePredicates3D_internal.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>

using namespace SU2Native3D;

int main() {
  std::ifstream input("pairs.dat");
  input.exceptions(std::ios::badbit | std::ios::failbit);
  size_t nv, n, k;
  input >> nv >> n >> k;
  if (n != 69 || !k || k > 100000 || nv > 4*(n+k)) throw std::runtime_error("pair fixture size");
  std::map<Id,Point> nodes;
  for (size_t i = 0; i < nv; ++i) {
    Id id;
    Point p;
    input >> id >> p.x >> p.y >> p.z;
    if (!nodes.emplace(id,p).second) throw std::runtime_error("duplicate vertex");
  }
  std::vector<Cell> cells(n+k);
  for (size_t i = 0; i < cells.size(); ++i) {
    auto& t = cells[i];
    t.id = i;
    for (auto& v : t.v) {
      input >> v.id;
      v.p = nodes.at(v.id);
    }
    const auto& v = t.v;
    if (Orientation(v[0].p,v[1].p,v[2].p,v[3].p) <= 0) throw std::runtime_error("nonpositive tet");
  }
  size_t checked = 0;
  for (size_t i = 0; i < n; ++i)
    for (size_t j = i+1; j < cells.size(); ++j) {
      bool fast = ConformingDisjoint(cells[i],cells[j]);
      bool exact = ConformingDisjointExactPath(cells[i],cells[j]);
      if (!fast || !exact) {
        std::cerr << "invalid " << i << " " << j << " fast=" << fast << " exact=" << exact << '\n';
        return 1;
      }
      ++checked;
    }
  if (checked != n*k+n*(n-1)/2 || ConformingDisjoint(cells.front(),cells.front()))
    throw std::runtime_error("pair coverage");
  std::cout << "fresh=" << n << " kept=" << k << " checked=" << checked << " conflicts=0\n";
}
