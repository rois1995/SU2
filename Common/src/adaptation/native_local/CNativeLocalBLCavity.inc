/*!
 * \file CNativeLocalBLCavity.inc
 * \brief Reconnect an exterior cavity to a visible vertex with a minimum cut.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace SU2NativeLocal3D {
namespace transition {
constexpr double Never = std::numeric_limits<double>::infinity();

// The small directed graph consists of the edge stars of a single tetrahedron.
// The source side of the final residual cut is the set to be retriangulated.
class Cut {
  struct Arc {
    size_t to, reverse;
    double residual;
  };
  std::vector<std::vector<Arc>> edge;
  std::vector<size_t> parent, next;

 public:
  static constexpr size_t Source = 0, Sink = 1;
  explicit Cut(size_t n) : edge(n), parent(n), next(n) {}

  void Add(size_t from, size_t to, double capacity) {
    if (capacity == 0.) return;
    if (!(capacity > 0.) || from == to) throw std::logic_error("Invalid BL cavity arc.");
    edge[from].push_back({to, edge[to].size(), capacity});
    edge[to].push_back({from, edge[from].size() - 1, 0.});
  }

  bool Selected(size_t i) const { return parent[i] != edge.size(); }

  double Solve() {
    std::vector<size_t> queue;
    queue.reserve(edge.size());
    double cost = 0.;
    for (;;) {
      std::fill(parent.begin(), parent.end(), edge.size());
      parent[Source] = Source;
      queue.assign(1, Source);
      for (size_t i = 0; i < queue.size() && !Selected(Sink); ++i) {
        const auto v = queue[i];
        for (size_t j = 0; j < edge[v].size(); ++j) {
          const auto& arc = edge[v][j];
          if (!arc.residual || Selected(arc.to)) continue;
          parent[arc.to] = v;
          next[arc.to] = j;
          queue.push_back(arc.to);
        }
      }
      if (!Selected(Sink)) return cost;
      double flow = Never;
      for (size_t i = Sink; i != Source; i = parent[i]) flow = std::min(flow, edge[parent[i]][next[i]].residual);
      if (flow == Never) return Never;
      for (size_t i = Sink; i != Source; i = parent[i]) {
        auto& arc = edge[parent[i]][next[i]];
        arc.residual -= flow;
        edge[i][arc.reverse].residual += flow;
      }
      cost += flow;
    }
  }
};

struct Loss {
  double cost = 0.;
  std::array<double, 3> worst{1., 1., 1.};
  unsigned shape = 0, large = 0, either = 0, severe = 0, long_tail = 0;

  Loss() = default;
  Loss(const Mesh& mesh, Vertices t) {
    using namespace SU2Native3D;
    const auto m = mesh.Shape(t);
    if (!(m.mean_ratio > 0. && m.minimum_scaled_jacobian > 0.)) {
      cost = Never;
      return;
    }
    double length = 0.;
    for (unsigned j = 1; j < 4; ++j)
      for (unsigned k = 0; k < j; ++k) length = std::max(length, mesh.Length({t[j], t[k]}));
    shape = m.mean_ratio < MinimumMeanRatio || m.minimum_scaled_jacobian < MinimumScaledJacobian;
    large = length > MaximumMetricEdge;
    either = shape || large;
    if (!either) return;
    severe = m.mean_ratio < .25 * MinimumMeanRatio || m.minimum_scaled_jacobian < .25 * MinimumScaledJacobian;
    long_tail = length > 4.;
    cost = double(shape + large + either);
    worst = {std::max(1., MinimumMeanRatio / m.mean_ratio),
             std::max(1., MinimumScaledJacobian / m.minimum_scaled_jacobian), std::max(1., length / MaximumMetricEdge)};
    for (auto r : worst) {
      const auto gap = std::log(r);
      cost += gap * gap;
    }
  }

  void Add(const Loss& item) {
    cost += item.cost;
    shape += item.shape;
    large += item.large;
    either += item.either;
    severe += item.severe;
    long_tail += item.long_tail;
    for (size_t j = 0; j < worst.size(); ++j) worst[j] = std::max(worst[j], item.worst[j]);
  }

  bool Improves(const Loss& old, size_t work) const {
    if (!(cost < old.cost * (1. - 2. * work * std::numeric_limits<double>::epsilon()))) return false;
    for (size_t j = 0; j < worst.size(); ++j)
      if (worst[j] > old.worst[j]) return false;
    return shape <= old.shape && large <= old.large && either <= old.either && severe <= old.severe &&
           long_tail <= old.long_tail;
  }
};

struct Change {
  std::vector<Slot> old;
  std::vector<Vertices> fresh;
  double gain = 0.;
};

struct Moves {
  size_t seeds = 0, trials = 0, infeasible = 0, refused = 0, done = 0, erased = 0, made = 0, widest = 0;
};

class Cavity {
  Mesh& mesh;
  std::vector<Slot> cells;
  std::vector<size_t> index;
  std::vector<Loss> loss;
  Moves& moves;

  void Gather(Slot seed) {
    const auto& rows = mesh.Cells();
    if (index.size() < rows.size()) index.resize(rows.size(), Cut::Sink);
    const auto t = rows[seed].vertices;
    cells.assign(1, seed);
    index[seed] = 2;
    loss.clear();
    for (size_t i = 0; i < cells.size(); ++i) {
      const auto& c = rows[cells[i]];
      loss.emplace_back(mesh, c.vertices);
      bool member[4];
      unsigned count = 0;
      for (unsigned j = 0; j < 4; ++j) {
        member[j] = std::find(t.begin(), t.end(), c.vertices[j]) != t.end();
        count += member[j];
      }
      // Traverse only through a face that contains a whole edge of the seed.
      for (unsigned j = 0; j < 4; ++j) {
        const auto other = c.neighbors[j];
        if (other < 0 || count - member[j] < 2 || index[other] != Cut::Sink) continue;
        index[other] = cells.size() + 2;
        cells.push_back(Slot(other));
      }
    }
  }

  void Cone(Slot apex, size_t room, Change& best) {
    ++moves.trials;
    Cut graph(cells.size() + 2);
    const auto& rows = mesh.Cells();
    const auto outside = [&](int32_t c) { return c < 0 ? Cut::Sink : index[c]; };
    const auto point = [&](Slot v) { return mesh.Points()[v].node.p; };
    const auto visit = [&](size_t i, auto accept) {
      const auto& c = rows[cells[i]];
      for (unsigned j = 0; j < 4; ++j) {
        auto child = c.vertices;
        child[j] = apex;
        if (std::count(child.begin(), child.end(), apex) == 1) accept(outside(c.neighbors[j]), child);
      }
    };
    for (size_t i = 0; i < cells.size(); ++i) {
      graph.Add(Cut::Source, i + 2, i ? loss[i].cost : Never);
      visit(i, [&](size_t to, const Vertices& t) {
        const auto positive = SU2Native3D::Orientation(point(t[0]), point(t[1]), point(t[2]), point(t[3])) > 0;
        graph.Add(i + 2, to, positive ? Loss(mesh, t).cost : Never);
      });
    }
    if (graph.Solve() == Never) {
      ++moves.infeasible;
      return;
    }
    Loss before, after;
    Change change;
    for (size_t i = 0; i < cells.size(); ++i) {
      if (!graph.Selected(i + 2)) continue;
      before.Add(loss[i]);
      change.old.push_back(cells[i]);
      visit(i, [&](size_t to, const Vertices& t) {
        if (graph.Selected(to)) return;
        change.fresh.push_back(t);
        after.Add(Loss(mesh, t));
      });
    }
    const auto next = change.fresh.size();
    if (!next || next > room + change.old.size() || !after.Improves(before, next + change.old.size())) return;
    change.gain = before.cost - after.cost;
    if (change.gain > best.gain) best = std::move(change);
  }

 public:
  Cavity(Mesh& volume, Moves& report) : mesh(volume), moves(report) {}

  bool Replace(Slot seed, unsigned stamp, size_t& room) {
    ++moves.seeds;
    Gather(seed);
    const auto& rows = mesh.Cells();
    Change best;
    const auto& source = rows[seed];
    for (auto other : source.neighbors) {
      if (other < 0) continue;
      for (auto v : rows[other].vertices)
        if (std::find(source.vertices.begin(), source.vertices.end(), v) == source.vertices.end()) Cone(v, room, best);
    }
    for (auto c : cells) index[c] = Cut::Sink;
    if (best.old.empty()) return false;
    if (mesh.ReplaceCells(best.old, best.fresh, stamp) != Refusal::None) {
      ++moves.refused;
      return false;
    }
    ++moves.done;
    moves.erased += best.old.size();
    moves.made += best.fresh.size();
    moves.widest = std::max(best.old.size(), moves.widest);
    room += best.old.size();
    room -= best.fresh.size();
    return true;
  }
};

Moves Reconnect(Mesh& mesh, size_t room) {
  Moves stats;
  Cavity patch(mesh, stats);
  const auto& rows = mesh.Cells();
  for (unsigned stamp = 1; stamp <= CapSweepLimit; ++stamp) {
    std::vector<std::tuple<double, std::array<Id, 4>, Slot>> queue;
    for (Slot i = 0; i < rows.size(); ++i) {
      if (!rows[i].live) continue;
      const auto t = rows[i].vertices;
      const auto loss = Loss(mesh, t);
      if (!loss.either) continue;
      std::array<Id, 4> key;
      for (unsigned j = 0; j < 4; ++j) key[j] = mesh.Points()[t[j]].node.id;
      std::sort(key.begin(), key.end());
      queue.emplace_back(-loss.cost, key, i);
    }
    std::sort(queue.begin(), queue.end());
    const auto before = stats.done;
    for (const auto& entry : queue) {
      const auto c = std::get<2>(entry);
      if (rows[c].live && rows[c].stamp != stamp) patch.Replace(c, stamp, room);
    }
    if (before == stats.done) break;
  }
  return stats;
}
}  // namespace transition

BLReconnections ReconnectBLExterior(World& world, const WallSurfaceMesh& skin, Owned& outer, IdSequence& ids,
                                    double clearance, MemoryBudget& budget) {
  const size_t limit = transfer_memory::Add(transfer_memory::Mul(4, outer.size()), 1000);
  if (world.size > 1) {
    BlockedFaces faces;
    const auto bytes =
        transfer_memory::Mul(skin.triangles.size(), sizeof(BlockedFaces::value_type) + 4 * sizeof(void*));
    const auto retained = budget.caller_bytes;
    budget.caller_bytes = transfer_memory::Add(retained, bytes);
    budget.Require(world, transfer_memory::Add(budget.caller_bytes, budget.OwnedBytes(outer.size())),
                   "BL interface exceeds storage admission.");
    LocalStep(world, [&] {
      for (const auto& t : skin.triangles) {
        std::array<Id, 3> face{skin.vertex_ids.at(t[0]), skin.vertex_ids.at(t[1]), skin.vertex_ids.at(t[2])};
        std::sort(face.begin(), face.end());
        if (!faces.insert(face).second) throw std::logic_error("Duplicate BL interface triangle.");
      }
    });
    for (unsigned r = 0; r < FocusShiftRounds; ++r)
      Focus(world, outer, budget, false, SIZE_MAX, true, false, false, &faces);
    budget.caller_bytes = retained;
  }
  BLReconnections changes;
  LocalStep(world, [&] {
    if (outer.empty()) return;
    const auto before = outer.size();
    if (before > limit) throw std::length_error("BL exterior migration exhausted local capacity.");
    CoreOptions options;
    options.min_euclidean_tet_ratio = clearance;
    Mesh mesh(outer, true, options);
    mesh.Check();
    const auto moves = transition::Reconnect(mesh, limit - before);
    mesh.Check();
    mesh.WriteBack(outer, ids);
    if (outer.size() + moves.erased != before + moves.made || outer.size() > limit)
      throw std::logic_error("Invalid BL exterior cavity count.");
    changes = {moves.done, moves.erased, moves.made};
  });
  return changes;
}
}  // namespace SU2NativeLocal3D
