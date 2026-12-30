struct Ledger {
  Id q = 0, j = 0, length = 0, shape = 0, any = 0;
  double low_q = MinimumMeanRatio, low_j = MinimumScaledJacobian, high = Limit, physical = 1. / 250.;

  void add(const Quality& value) {
    unsigned flags = value.flags();
    q += bool(flags & 1);
    j += bool(flags & 2);
    length += bool(flags & 4);
    shape += bool(flags & 3);
    any += bool(flags);
    low_q = std::min(low_q, value.q);
    low_j = std::min(low_j, value.j);
    high = std::max(high, value.length);
    physical = std::min(physical, value.euclidean);
  }

  unsigned compare(const Ledger& before, bool outside) const {
    unsigned reason = 0;
    if (outside && physical < before.physical) reason |= Physical;
    if (low_q < before.low_q || low_j < before.low_j) reason |= Shape;
    if (high > before.high) reason |= Size;
    if (q > before.q || j > before.j || length > before.length || shape > before.shape || any > before.any)
      reason |= Number;
    return reason;
  }
};

Id panel(const Parent& p) { return p.terminal >> 32; }

unsigned tag(const Parent& p, unsigned j) { return (p.terminal >> (8 * j)) & 255; }

// Positions on the reference triangle at the previous (0..2) and current (3..5)
// station. A finished ray (6..8) contributes the same vertex on both sections.
Coordinate reference(unsigned label) {
  const auto point = [](unsigned a) {
    if (a >= 9) throw std::runtime_error("Invalid column index");
    return Coordinate{(a % 3 == 1) * Cut::D, (a % 3 == 2) * Cut::D, (a / 3 == 1) * Cut::D};
  };
  const auto a = point(label & 15), b = point(label >> 4);
  return {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2};
}

bool section(const Parent& p, unsigned k) {
  const auto [i, j] = sides[k];
  if (!p.layer) return (p.terminal & (1u << i)) && (p.terminal & (1u << j));
  if (p.layer == 1) return false;
  const auto a = tag(p, i), b = tag(p, j);
  if (a % 16 != a / 16 || b % 16 != b / 16) return false;
  const auto u = (a % 16) / 3, v = (b % 16) / 3;
  return !(p.fixed & (1u << k)) && (u == v || u == 2 || v == 2);
}

struct Stencil {
  struct Mark {
    Edge positions;
    Cut* cut;
  };
  Id first, last, layer;
  Children initial;
  Ledger before;
  std::vector<Mark> marks;
  Id known = 0, accepted = 0;
  unsigned first_refusal = 0;

  void init(const Parent* cells, Id start, Id end, std::map<Edge, Cut>& cuts) {
    first = start;
    last = end;
    layer = cells[first].layer;
    initial.cells.clear();
    std::map<Id, unsigned> index;
    std::set<Edge> present;
    for (Id i = first; i < last; ++i) {
      const auto& p = cells[i];
      Local local;
      std::array<const Tensor*, 4> tensors;
      for (unsigned j = 0; j < 4; ++j) {
        const auto id = p.ids[j];
        const auto [it, added] = index.emplace(id, unsigned(index.size()));
        local[j] = it->second;
        Lift v{{id, p.x[j], p.m[j]}};
        if (layer)
          v.p = reference(tag(p, j));
        else if (j)
          v.p[j - 1] = Cut::D;
        if (added)
          initial.points.push_back(v);
        else if (initial.points[local[j]].p != v.p)
          throw std::runtime_error("Ambiguous column coordinates");
        tensors[j] = &p.m[j];
      }
      const auto value = measure(p.x, tensors);
      if (value.flags() != p.flags || !(Orientation(p.x[0], p.x[1], p.x[2], p.x[3]) > 0))
        throw std::runtime_error("Source sign or quality changed");
      before.add(value);
      if (!initial.orient(local)) throw std::runtime_error("Degenerate reference interval");
      initial.cells.push_back(local);
      for (unsigned k = 0; k < 6; ++k) {
        const auto edge = key(p, k);
        auto hit = cuts.find(edge);
        if (hit == cuts.end() || !hit->second.marked || !present.insert(edge).second) continue;
        marks.push_back({{index.at(edge[0]), index.at(edge[1])}, &hit->second});
      }
    }
    if (marks.empty() || marks.size() > 6 || layer == 1) throw std::runtime_error("Unexpected section mask");
    if (initial.orient(initial.cells.front()) < 0)
      for (auto& v : initial.points) std::swap(v.p[0], v.p[1]);
    for (auto cell : initial.cells)
      if (initial.orient(cell) <= 0) throw std::runtime_error("Non-convex reference interval");
    std::sort(marks.begin(), marks.end(), [](const Mark& a, const Mark& b) {
      if (a.cut->length != b.cut->length) return a.cut->length > b.cut->length;
      return a.cut->ends < b.cut->ends;
    });
  }

  unsigned active() const {
    unsigned bits = 0;
    for (unsigned i = 0; i < marks.size(); ++i)
      if (marks[i].cut->marked) bits |= 1u << i;
    return bits;
  }

  Children build(unsigned bits) const {
    Children trial = initial;
    for (unsigned i = 0; i < marks.size(); ++i)
      if (bits & (1u << i)) trial.split(marks[i].positions, *marks[i].cut);
    Ledger after;
    for (const auto& local : trial.cells) {
      Tetrahedron x;
      std::array<const Tensor*, 4> m;
      for (unsigned j = 0; j < 4; ++j) {
        const auto& vertex = trial.points[local[j]].vertex;
        x[j] = vertex.x;
        m[j] = &vertex.m;
      }
      if (!(Orientation(x[0], x[1], x[2], x[3]) > 0)) {
        trial.reasons |= Sign;
        continue;
      }
      const auto value = measure(x, m);
      after.add(value);
      trial.flags.push_back(value.flags());
    }
    trial.reasons |= after.compare(before, !layer);
    return trial;
  }

  unsigned choose(std::array<Id, 32>& statistics) {
    const unsigned all = active();
    unsigned best = 0;
    for (unsigned set = all; set; set = (set - 1) & all) {
      if (__builtin_popcount(set) < __builtin_popcount(best)) continue;
      const Id bit = Id(1) << set;
      if (!(known & bit)) {
        const auto trial = build(set);
        if (!known) first_refusal = trial.reasons;
        ++statistics.at(trial.reasons);
        known |= bit;
        if (!trial.reasons) accepted |= bit;
      }
      if (!(accepted & bit)) continue;
      if (set == all) return all;
      if (__builtin_popcount(set) > __builtin_popcount(best) || (set & (1u << __builtin_ctz(set ^ best)))) best = set;
    }
    return best;
  }
};
