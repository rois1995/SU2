#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <optional>
#include <random>
#include <set>
#include <unordered_map>
#include <vector>
#include <iostream>
using Id = uint64_t;
constexpr size_t PatchOptimizerWork = 200;
#include "constraints.inc"
int main() {
  using Held = MotionSearch::Held;
  std::mt19937 generator(981);
  size_t feasible = 0;
  for (size_t trial = 0; trial < 400; ++trial) {
    Held wall;
    for (Id j = 0; j < 7; ++j) if (generator()&1) wall.insert(j);
    MotionSearch search{wall, {}, {}, {}};
    std::array<Id, 7> ids{0, 1, 2, 3, 4, 5, 6};
    std::vector<MotionChoices> rows;
    auto random_rule = [&](auto nodes, unsigned n, unsigned valid) {
      const auto rule = MotionChoices::Build(nodes, n, [=](unsigned mask) { return valid & (1u << mask); });
      for (unsigned m = 0; m < (1u<<nodes.size()); ++m) {
        Held h;
        for (size_t i = 0; i < nodes.size(); ++i) if (m & (1u << i)) h.insert(nodes[i]);
        assert(bool(rule.valid & (1u << rule.Mask(h))) == bool(valid & (1u << (m&n))));
      }
      rows.push_back(rule);
    };
    for (size_t i = 0; i <= trial % 15; ++i) {
      std::shuffle(ids.begin(), ids.end(), generator);
      if (i%2) random_rule(std::array<Id,3>{ids[0],ids[1],ids[2]}, generator()&7, generator()&255);
      else random_rule(std::array<Id,4>{ids[0],ids[1],ids[2],ids[3]}, generator()&15, generator()&65535);
    }
    std::optional<Held> best;
    for (unsigned i = 0; i < 128; ++i) {
      Held h;
      for (unsigned j = 0; j < 7; ++j) if (i & (1u << j)) h.insert(j);
      if (std::all_of(rows.begin(), rows.end(), [&](const auto& r) { return r.valid & (1u << r.Mask(h)); }) &&
          (!best || search.Better(h,*best))) best=h;
    }
    Held answer{32};
    for (unsigned k = 0; k < 2; ++k) {
      assert(MotionSearch::Solve(rows, wall, answer) == bool(best));
      assert(answer == (best ? *best : Held{32}));
      std::reverse(rows.begin(), rows.end());
    }
    feasible += bool(best);
  }
  std::cout << "400 exact optima and reverse input order, feasible " << feasible << std::endl;
}
