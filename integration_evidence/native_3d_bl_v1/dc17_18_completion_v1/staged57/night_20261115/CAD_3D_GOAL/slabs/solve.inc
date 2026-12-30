void testPrism() {
  // Adjacent levels need independent side counts. A macrocell must cover
  // the entire reference prism and retain every side point.
  Children out;
  out.cells = {{0, 1, 2, 3}, {3, 1, 2, 4}, {3, 4, 2, 5}};
  for (unsigned i = 0; i < 6; ++i) {
    Point p{i % 3 == 1 ? 9. : 0., i % 3 == 2 ? 1. : 0., i >= 3 ? 1. : 0.};
    out.points.push_back({{i, p, {1, 0, 0, 1, 0, 1}}, reference(17 * i)});
  }
  Id last = 0;
  for (Edge side : {Edge{4, 5}, Edge{3, 4}, Edge{1, 2}, Edge{0, 1}}) {
    Cut cut;
    cut.ends = side;
    const double r = side[0] >= 3 ? 81. : 36.;
    cut.rates.push_back({r, r});
    cut.length = std::sqrt(r);
    cut.place(last);
    out.split(side, cut);
  }
  Id volume = 0;
  std::set<unsigned> used;
  bool crosses = false;
  for (const auto& t : out.cells) {
    if (out.orient(t) <= 0) throw std::runtime_error("Folded test prism");
    volume += out.orient(t);
    used.insert(t.begin(), t.end());
    bool low = false, high = false;
    for (auto j : t) {
      const auto& p = out.points[j].p;
      low |= p[0] + p[1] + p[2] < Cut::D;
      high |= p[0] + p[1] + p[2] > Cut::D;
    }
    crosses |= low && high;
  }
  if (!crosses || volume != 3 * (Id(1) << 60) || used.size() != 6 + last)
    throw std::runtime_error("Incomplete prism reconnection");
}

void solve(const Parent* cells, Id size) {
  testPrism();
  std::map<Edge, Cut> cuts;
  for (Id j = 0; j < size; ++j) {
    const auto& p = cells[j];
    if (p.owner >= 6 || (p.layer && !panel(p))) throw std::runtime_error("Invalid interval");
    if (!(p.flags & 4)) continue;
    for (unsigned k = 0; k < 6; ++k)
      if (section(p, k)) {
        const auto [a, b] = sides[k];
        const double length = MetricLength(p.x[a], p.x[b], p.m[a], p.m[b]);
        if (length > Limit) {
          auto& cut = cuts[key(p, k)];
          cut.length = std::max(cut.length, length);
        }
      }
  }
  std::vector<Edge> spans;
  for (Id i = 0, j; i < size; i = j) {
    const auto& p = cells[i];
    j = i + 1;
    if (p.layer)
      while (j < size && cells[j].layer == p.layer && panel(cells[j]) == panel(p)) ++j;
    bool touched = false;
    for (Id l = i; l < j; ++l) {
      const auto& row = cells[l];
      if (row.owner != p.owner) throw std::runtime_error("Split panel owner");
      for (unsigned k = 0; k < 6; ++k) {
        auto hit = cuts.find(key(row, k));
        if (hit == cuts.end()) continue;
        touched = true;
        hit->second.add(row, k);
        if (!section(row, k)) hit->second.blocked = true;
      }
    }
    if (touched) spans.push_back({i, j});
  }

  Id blocked = 0, open = 0, candidate = 0, wide = 0;
  std::map<Edge, unsigned> reasons;
  for (auto& [edge, c] : cuts) {
    wide += c.length > 2 * Limit;
    if (c.blocked || !c.bl) {
      reasons[edge] = 4;
      ++blocked;
    } else if (!c.closed()) {
      reasons[edge] = 8;
      ++open;
    } else
      c.place(candidate);
  }
  std::cout << "EDGES band=" << size << " long=" << cuts.size() << " over_two=" << wide << " fixed=" << blocked
            << " open=" << open << " requested_points=" << candidate << std::endl;

  std::vector<Stencil> work;
  work.reserve(spans.size());
  for (const auto& range : spans) {
    bool active = false;
    for (Id j = range[0]; j < range[1] && !active; ++j)
      for (unsigned k = 0; k < 6; ++k) {
        auto hit = cuts.find(key(cells[j], k));
        if (hit != cuts.end() && hit->second.marked) {
          active = true;
          break;
        }
      }
    if (active) {
      work.emplace_back();
      work.back().init(cells, range[0], range[1], cuts);
    }
  }
  unsigned rounds = 0;
  std::array<std::array<Id, 32>, 2> stats{}, initial{};
  while (true) {
    std::vector<Cut*> drop;
    for (auto& s : work) {
      unsigned del = s.active() & ~s.choose(stats[s.layer > 0]);
      if (!rounds) ++initial[s.layer > 0][s.first_refusal];
      while (del) {
        auto* cut = s.marks[__builtin_ctz(del)].cut;
        reasons[cut->ends] |= s.layer ? 1 : 2;
        drop.push_back(cut);
        del &= del - 1;
      }
    }
    if (drop.empty()) break;
    for (auto* c : drop) c->marked = false;
    ++rounds;
  }
  for (unsigned k = 0; k <= 1; ++k)
    for (unsigned i = 0; i < stats[k].size(); ++i)
      if (stats[k][i])
        std::cout << "PATTERN " << (k ? "layer" : "outer") << ' ' << i << ' ' << initial[k][i] << ' ' << stats[k][i]
                  << '\n';

  std::ofstream a("knots.bin", std::ios::binary), b("new.bin", std::ios::binary),
      cfile("requests.bin", std::ios::binary);
  Id kept = 0, shared = 0, interface = 0, bridged = 0, modified = 0, emitted = 0, multiple = 0, total = 0;
  double worst = 0.;
  for (const auto& [edge, c] : cuts) {
    const auto refusal = reasons[edge];
    if (bool(refusal) == c.marked) throw std::runtime_error("Section decision mismatch");
    write(cfile, edge);
    write(cfile, c.length);
    write(cfile, Id(c.position.size()));
    write(cfile, Id(refusal));
    if (!c.marked) continue;
    for (unsigned i = 0; i < c.position.size(); ++i) {
      write(a, c.id + i);
      write(a, c.ends);
      write(a, double(c.position[i]) / Cut::D);
    }
    worst = std::max(worst, c.length);
    total += c.position.size();
    multiple += c.position.size() > 1;
    ++kept;
    shared += (c.ranks & (c.ranks - 1)) != 0;
    interface += c.outer && c.bl;
    bridged += c.bridge;
  }
  for (const auto& s : work)
    if (s.active()) {
      const auto out = s.build(s.active());
      if (out.reasons) throw std::runtime_error("Unstable decision");
      modified += s.last - s.first;
      for (size_t i = 0; i < out.cells.size(); ++i) {
        write(b, s.first);
        write(b, s.last);
        for (auto j : out.cells[i]) write(b, out.points[j].vertex.id);
        write(b, Id(out.flags[i]));
        ++emitted;
      }
    }
  a.close();
  b.close();
  cfile.close();
  if (!a || !b || !cfile) throw std::runtime_error("Incomplete output");
  std::cout << "KNOTS total=" << total << " multicut=" << multiple << " longest=" << worst << " kept=" << kept
            << " cross_owner=" << shared << " interface=" << interface << " bridge=" << bridged
            << " modified=" << modified << " new=" << emitted << " rounds=" << rounds << std::endl;
}
