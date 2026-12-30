  static constexpr int64_t D = 1 << 20;
  std::vector<int64_t> position;

  double span(int64_t i, int64_t j) const {
    const double a = double(i) / D, b = double(j) / D;
    double longest = 0.;
    for (const auto& rate : rates) {
      const auto x = (1. - a) * rate[0] + a * rate[1];
      const auto y = (1. - b) * rate[0] + b * rate[1];
      longest = std::max(longest, (b - a) * (2./3.) * (x + y + std::sqrt(x*y)) / (std::sqrt(x) + std::sqrt(y)));
    }
    return longest;
  }

  // Subdivide in the common metric arc of all incident tetrahedra, using the
  // same physical positions for the differing one-sided row tensors.
  void place(Id& last) {
    auto fill = [&](auto& recurse, int64_t start, int64_t end, unsigned n) -> bool {
      if (n == 1) return span(start, end) <= Limit;
      const unsigned lower = n/2;
      int64_t lo = start, hi = end;
      auto error = [&](int64_t k) {
        return span(start, k) * (n - lower) - span(k, end) * lower;
      };
      while (hi > lo + 1) {
        const auto k = (lo + hi) / 2;
        if (error(k) < 0.) lo = k; else hi = k;
      }
      const auto split = std::abs(error(lo)) <= std::abs(error(hi)) ? lo : hi;
      if (!(split > start && split < end)) throw std::runtime_error("Indistinguishable chord samples");
      if (!recurse(recurse, start, split, lower)) return false;
      position.push_back(split);
      return recurse(recurse, split, end, n - lower);
    };
    if (!(length > Limit && length < D * Limit)) throw std::runtime_error("Invalid chord request");
    for (unsigned n = std::ceil(length/Limit); !fill(fill, 0, D, n); ++n) position.clear();
    id = First + last + 1;
    last += position.size();
    marked = true;
  }
};
