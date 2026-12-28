// Private two-worker cut of a global crop. The set of cells outside the crop is unknown.
using Tri = std::array<Id, 3>;

static Tri triangle(const OwnedCell& row, unsigned k) {
  Tri t{};
  size_t j = 0;
  for (unsigned i = 0; i < 4; ++i)
    if (i != k) t[j++] = row.cell.v[i].id;
  std::sort(t.begin(), t.end());
  return t;
}

static Owned collect(World& w, const Owned& rows, MemoryBudget& budget) {
  std::vector<std::vector<OwnedCell>> send(w.size);
  for (const auto& [id, row] : rows) send[0].push_back(row);
  auto received = w.exchange(send, nullptr, budget.ceiling, budget.OwnedBytes(rows.size()));
  Owned all;
  for (auto& row : received) Require(all.emplace(row.cell.id, std::move(row)).second, "duplicate cell across ranks");
  return all;
}

static void Compare(World& w, const Owned& source, SnapshotCADGeometry& g, const Edges& focus, Id last,
                    CoreOptions opts) {
  Require(w.size == 2, "two workers required");
  std::cout << std::setprecision(11);
  // Pin a deterministic split at the midpoint of the highest-error edge, independent of the checkpoint rank count.
  const double cut = (g.points.at(323).node.p.x + g.points.at(368).node.p.x) / 2;
  Owned initial;
  std::map<Tri, unsigned> incidence;
  std::set<Id> needed;
  Id maxcell = 0;
  for (const auto& [cid, row] : source) {
    maxcell = std::max(cid, maxcell);
    double x = 0;
    for (unsigned k = 0; k < 4; ++k) {
      x += row.cell.v[k].p.x * .25;
      const auto t = triangle(row, k);
      ++incidence[t];
      if (!row.physical[k].present) continue;
      for (auto e : focus) {
        if (std::binary_search(t.begin(), t.end(), e[0]) && std::binary_search(t.begin(), t.end(), e[1])) {
          needed.insert(row.cell.v[k].id);
          needed.insert(e.begin(), e.end());
        }
      }
    }
    if (int(x >= cut) == w.rank) initial.emplace(cid, row);
  }
  std::set<Id> link = needed, wall;
  for (const auto& [id, r] : source) {
    std::set<Id> vertices;
    for (const auto& p : r.cell.v) vertices.insert(p.id);
    for (unsigned k = 0; k < 4; ++k)
      if (r.physical[k].present) {
        auto t = triangle(r, k);
        wall.insert(t.begin(), t.end());
      }
    for (auto e : focus)
      if (vertices.count(e[0]) && vertices.count(e[1])) link.insert(vertices.begin(), vertices.end());
  }
  const auto baseline = Measure(0, Mesh(source, true, opts), g, focus);
  for (const std::string mode : {"cut", "focus", "target", "volume", "link"}) {
    auto wanted = needed;
    for (Id v : link)
      if (mode == "link" || (mode == "volume" && !wall.count(v))) wanted.insert(v);
    std::set<Id> expected;
    for (const auto& [id, r] : source)
      for (const auto& p : r.cell.v)
        if (wanted.count(p.id)) expected.insert(id);
    MemoryBudget budget{size_t(19073) << 20, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
    auto rows = initial;
    auto geometry = g;
    size_t moved = 0;
    const auto t0 = w.seconds();
    const auto sent = w.bytes_sent;
    if (mode == "focus") {
      // Only for the border meeting, keep the outer cut out of the list of unmatched partition faces.
      constexpr Id exterior = std::numeric_limits<Id>::max() - 1;
      for (auto& [id, row] : rows)
        for (unsigned k = 0; k < 4; ++k)
          if (!row.physical[k].present && incidence.at(triangle(row, k)) == 1) row.physical[k] = {true, exterior};
      for (int pass = 0; pass < 2; ++pass)
        moved += FocusBorders(w, rows, budget, true, SIZE_MAX, true, true, true).shift.sent;
      for (auto& [id, row] : rows)
        for (auto& b : row.physical)
          if (b.present && b.facet == exterior) b = {};
    } else if (mode != "cut") {
      // The fixture knows the union of the complete stars. Production must discover it collectively.
      BorderMeeting chosen;
      for (Id id : wanted) chosen.points.push_back({id, 0, 1, false, false});
      moved = ShiftBorders(w, rows, chosen, Direction::Lower, budget).sent;
    }
    const double seconds = w.seconds() - t0;
    const auto bytes = w.bytes_sent - sent;
    const auto biggest = w.maximum(int(rows.size()));
    const auto moveCount = w.sum(int(moved));
    const auto payload = w.sum(int(bytes));
    const auto shiftTime = w.reduce<double>(seconds, CPassiveComm::Op::MAX);
    size_t here = 0;
    for (Id cid : expected) here += rows.count(cid);
    const int complete = w.sum(here == expected.size());
    const auto before = collect(w, rows, budget);
    if (w.rank == 0) {
      Require(before.size() == source.size(), "cell lost during shift");
      for (const auto& [cid, row] : source) {
        const auto& copy = before.at(cid);
        for (unsigned i = 0; i < 4; ++i) {
          const auto &a = row.cell.v[i], &b = copy.cell.v[i];
          Require(a.id == b.id && a.p.x == b.p.x && a.p.y == b.p.y && a.p.z == b.p.z, "shifted point changed");
          Require(row.physical[i].present == copy.physical[i].present &&
                      (!row.physical[i].present || row.physical[i].facet == copy.physical[i].facet),
                  "binding changed");
        }
      }
      std::cout << "PARTITION " << mode << " cut_x=" << cut << " start0=" << initial.size() << " rank0=" << rows.size()
                << " required=" << expected.size() << " here=" << here << " complete=" << complete
                << " moved=" << moveCount << " max_mean=" << double(biggest) * 2 / source.size()
                << " payload=" << payload << " shift_time=" << shiftTime << std::endl;
    }
    if (mode != "cut" && mode != "focus") Require(complete == 1, "incomplete target");
    IdSequence pids(w.rank, w.size, last + 1), cids(w.rank, w.size, maxcell + 1);
    for (int step = 1; step <= 2; ++step) {
      auto remote = GatherRemoteSurface(w, rows, SurfaceContactMargin(g.Tolerance()), budget,
                                        budget.OwnedBytes(rows.size()), true, true);
      Mesh m(rows, true, opts);
      if (w.rank == 0 && step == 1) {
        std::cout << "DEPENDENCIES " << mode << " border";
        for (const auto& v : m.Points())
          if (link.count(v.node.id) && v.border) std::cout << " " << v.node.id << (v.surface ? "s" : "i");
        std::cout << std::endl;
      }
      const auto n = SurfaceFixtureAccess::Replay(m, geometry, pids, 4 * source.size(), true, &remote);
      m.Check();
      m.WriteBack(rows, cids);
      const auto contact = VerifyPassContact(w, rows, budget, budget.OwnedBytes(rows.size()) + remote.Bytes(), true);
      const auto checks = w.sum(int(contact.verify_calls));
      const auto peak = w.maximum(int(budget.maximum_bytes));
      const auto accepted = w.sum(int(n));
      const auto all = collect(w, rows, budget);
      if (w.rank == 0) {
        std::cout << "POST " << mode << " step=" << step << " patch=" << accepted << " contacts=" << checks
                  << " peak=" << peak << std::endl;
        const auto a = Measure(step, Mesh(all, true, opts), geometry, focus);
        Require(a.fixed == baseline.fixed && a.constrained == baseline.constrained, "exterior changed");
      }
    }
  }
}
