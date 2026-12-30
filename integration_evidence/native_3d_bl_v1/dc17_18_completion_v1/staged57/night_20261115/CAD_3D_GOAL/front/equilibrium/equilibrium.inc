// Each incident has its own prescribed four tensors, including on shared edges.
namespace equilibrium {
using Vector = Eigen::Vector3d;
using Matrix = Eigen::Matrix3d;
using SU2Native3D::Tetrahedron;

struct Direction {
  Vector gradient = Vector::Zero();
  Matrix hessian = Matrix::Zero();

  void Add(double residual, const Vector& derivative) {
    gradient += residual * derivative;
    hessian.noalias() += derivative * derivative.transpose();
  }

  void Accumulate(const OwnedCell& row, unsigned pivot, double q, double j, double length) {
    const auto& v = row.cell.v;
    if (q > 0. || j > 0.) {
      Tetrahedron tet;
      Matrix m = Matrix::Zero();
      for (unsigned i = 0; i < 4; ++i) {
        tet[i] = v[i].p;
        m += .25 * front::MatrixOf(row.sensor[i]);
      }
      const Tensor mean{m(0,0),m(0,1),m(0,2),m(1,1),m(1,2),m(2,2)};
      const auto shape = SU2Native3D::LinearizeMetricShape(tet, mean);
      for (unsigned i = 0; i < 2; ++i) {
        const double gap = i ? j : q;
        if (gap <= 0.) continue;
        const double scale = 1. - shape.residual[i];
        if (scale > 0.) Add(gap, Eigen::Map<const Vector>(shape.derivative[i][pivot].data()) / scale);
      }
    }
    if (length <= 0.) return;
    double longest = 0.;
    unsigned a = 0, b = 0;
    for (unsigned i = 1; i < 4; ++i)
      for (unsigned k = 0; k < i; ++k) {
        const double size = NodalEdgeLength(row, i, k);
        if (size > longest) { longest = size; a = i; b = k; }
      }
    if (pivot != a && pivot != b) return;
    const auto dx = Sub(v[a].p, v[b].p);
    const Eigen::Map<const Vector> e(dx.data());
    const Vector u = front::MatrixOf(row.sensor[a]) * e, w = front::MatrixOf(row.sensor[b]) * e;
    const double s = std::sqrt(e.dot(u)), t = std::sqrt(e.dot(w));
    if (!(s > 0. && t > 0.)) return;
    // L = 2/3 (s+t-st/(s+t)). Differentiate the same varying-endpoint length as the gate.
    const double h = (s + t) * (s + t);
    Add(length, ((a == pivot ? 2. : -2.) / (3. * longest)) * ((1. - t*t/h) * u/s + (1. - s*s/h) * w/t));
  }
};

struct Score {
  Quality strict;
  double cost = 0.;
  unsigned severe = 0, over4 = 0;

  void Count(const OwnedCell& row, unsigned pivot, Direction* direction) {
    Quality one;
    one.Count(row);
    if (!one.any) return;
    strict.q += one.q;
    strict.jac += one.jac;
    strict.shape += one.shape;
    strict.large += one.large;
    strict.any += one.any;
    strict.qmin = std::min(strict.qmin, one.qmin);
    strict.jmin = std::min(strict.jmin, one.jmin);
    strict.lmax = std::max(strict.lmax, one.lmax);
    severe += one.qmin < .25 * MinimumMeanRatio || one.jmin < .25 * MinimumScaledJacobian;
    over4 += one.lmax > 4.;
    const double q = std::log(MinimumMeanRatio / one.qmin);
    const double j = std::log(MinimumScaledJacobian / one.jmin);
    const double l = std::log(one.lmax / MaximumMetricEdge);
    cost += .5 * (q*q + j*j + l*l);
    if (direction) direction->Accumulate(row, pivot, q, j, l);
  }

  bool Preserves(const Score& old) const {
    return strict.Preserves(old.strict) && severe <= old.severe && over4 <= old.over4;
  }
};

struct Incident {
  SU2Native3D::Cell cell;
  std::array<Tensor,4> sensor;
  Vec3 normal;
  double trust, clearance;
  uint32_t slot;
  uint8_t pivot, group;
  template<class Stream>
  void Fields(Stream& s) { s(cell, sensor, normal, trust, clearance, slot, pivot, group); }
};

struct Slot {
  Point current{};
  uint32_t color = 0;
  bool moved = false;
};

struct Stars {
  std::unordered_set<Id> needed;
  std::unordered_map<Id,uint32_t> index;
  std::vector<std::vector<Incident>> send;
  std::vector<Slot> slots;
  std::vector<Incident> incident;
  std::vector<size_t> first;
  double outer_floor = 0.;

  void Prepare(World& world, double floor) {
    outer_floor = floor;
    std::vector<Id> local(needed.begin(), needed.end());
    auto all = CPassiveComm::Allgatherv(local, nullptr, world.comm);
    Local(world, [&] {
      std::sort(all.begin(), all.end());
      all.erase(std::unique(all.begin(), all.end()), all.end());
      if (all.size() >= UINT32_MAX) throw std::length_error("BL motion support too large");
      index.reserve(all.size());
      for (auto id : all) index.emplace(id, index.size());
      slots.resize(all.size());
      send.resize(world.size);
    });
  }

  void Route(const OwnedCell& row, uint8_t group, double step, const std::array<Vec3,4>& axes, unsigned fixed) {
    const auto& nodes = row.cell.v;
    Tetrahedron p;
    for (unsigned i = 0; i < 4; ++i) p[i] = nodes[i].p;
    const auto ratio = TetHeightRatio(p[0],p[1],p[2],p[3]);
    const double floor = group < 4 ? front::LayerFloor(p, step, outer_floor) : std::min(outer_floor, ratio);
    for (uint8_t i = 0; i < 4; ++i) {
      auto pos = index.find(nodes[i].id);
      if (pos == index.end()) continue;
      const auto slot = pos->second;
      double trust = step;
      for (unsigned j = 0; j < 4; ++j) {
        if (i == j) continue;
        if (row.physical[j].present) fixed |= Bit(i);
        trust = std::min(trust, Norm(Sub(p[i],p[j])));
      }
      send[slot % send.size()].push_back({row.cell, row.sensor, axes[i], fixed & Bit(i) ? 0. : trust,
                                        floor, slot, i, group});
    }
  }

  // Orient the conflict graph by global ID. No two vertices of a color share a tetrahedron.
  using Edge = std::array<uint32_t,2>;
  unsigned Color(World& world) {
    incident = world.exchange_bounded(send);
    std::vector<std::vector<Incident>>().swap(send);
    std::vector<Edge> local;
    Local(world, [&] {
      std::sort(incident.begin(),incident.end(),[](const Incident& a, const Incident& b) {
        return std::tie(a.slot,a.cell.id) < std::tie(b.slot,b.cell.id);
      });
      for (size_t i = 0; i < incident.size(); ++i) {
        const auto& t = incident[i];
        if (!i || incident[i-1].slot != t.slot) first.push_back(i);
        else if (incident[i-1].cell.id == t.cell.id) throw std::logic_error("Duplicate BL star cell");
        for (const auto& v : t.cell.v) {
          const auto it = index.find(v.id);
          if (it != index.end() && it->second < t.slot) local.push_back({t.slot,it->second});
        }
      }
      first.push_back(incident.size());
      std::sort(local.begin(),local.end());
      local.erase(std::unique(local.begin(),local.end()),local.end());
    });
    if (world.reduce<uint64_t>(first.size()-1,CPassiveComm::Op::SUM) != slots.size())
      throw std::logic_error("Incomplete BL star routing");
    auto edges = CPassiveComm::Allgatherv(local, nullptr, world.comm);
    unsigned colors = 0;
    Local(world, [&] {
      std::sort(edges.begin(), edges.end());
      std::vector<uint32_t> forbidden;
      size_t edge = 0;
      for (uint32_t i = 0; i < slots.size(); ++i) {
        while (edge < edges.size() && edges[edge][0] == i) {
          const auto j = edges[edge++][1];
          forbidden.at(slots[j].color) = i;
        }
        auto& c = slots[i].color;
        while (c < forbidden.size() && forbidden[c] == i) ++c;
        if (c == forbidden.size()) forbidden.push_back(UINT32_MAX);
      }
      if (edge != edges.size()) throw std::logic_error("Invalid BL motion coloring");
      colors = forbidden.size();
    });
    return colors;
  }

  Point Current(const Node& node) const {
    auto hit = index.find(node.id);
    if (hit == index.end()) return node.p;
    const auto& s = slots[hit->second];
    return s.moved ? s.current : node.p;
  }

  using Costs = std::array<Score,6>;
  bool Evaluate(size_t star, Point x, Costs& scores, Direction* direction = nullptr) const {
    for (size_t i = first[star]; i < first[star+1]; ++i) {
      const auto& t = incident[i];
      OwnedCell row;
      row.cell = t.cell;
      row.sensor_present = true;
      row.sensor = t.sensor;
      auto& v = row.cell.v;
      for (unsigned j = 0; j < 4; ++j) {
        if (j == t.pivot) { v[j].p = x; continue; }
        v[j].p = Current(v[j]);
        const auto chord = Sub(t.cell.v[t.pivot].p, t.cell.v[j].p);
        if (Dot(Sub(x, v[j].p), chord) < .5 * Dot(chord, chord)) return false;
      }
      if (!IsPositiveTet(v[0].p, v[1].p, v[2].p, v[3].p) ||
          TetHeightRatio(v[0].p, v[1].p, v[2].p, v[3].p) < t.clearance) return false;
      scores[t.group].Count(row,t.pivot,direction);
    }
    return true;
  }

  bool Move(size_t star, Node& output) const {
    const auto& base = incident[first[star]];
    const auto& seed = base.cell.v[base.pivot];
    double scale = base.trust;
    Vec3 axis{};
    for (size_t i = first[star]; i < first[star+1]; ++i) {
      const auto& t = incident[i];
      const auto& v = t.cell.v[t.pivot];
      if (v.id != seed.id || Sub(v.p,seed.p) != Vec3{}) throw std::logic_error("Conflicting BL star coordinates");
      scale = std::min(scale,t.trust);
      if (t.group >= 4) continue;
      if (t.normal == Vec3{} || (axis != Vec3{} && axis != t.normal)) return false;
      axis = t.normal;
    }
    if (!(scale > 0.)) return false;
    Costs old;
    Direction dir;
    const auto x = Current(seed);
    if (!Evaluate(star,x,old,&dir)) throw std::logic_error("Inconsistent BL displacement constraints");
    if (dir.gradient.squaredNorm() == 0.) return false;
    Matrix basis = Matrix::Identity();
    const Eigen::Map<const Vector> n(axis.data());
    if (n.squaredNorm() > 0.) basis.noalias() -= n*n.transpose()/n.squaredNorm();
    Matrix system = basis*dir.hessian*basis;
    system.diagonal().array() += 1./(scale*scale);
    const Eigen::LLT<Matrix> factor(system);
    if (factor.info() != Eigen::Success) return false;
    Vector delta = -basis*factor.solve(basis*dir.gradient);
    if (!delta.allFinite()) return false;
    if (delta.norm() > scale) delta *= scale/delta.norm();
    const double slope = dir.gradient.dot(delta);
    if (!(slope < 0.)) return false;
    const Vec3 step{delta[0], delta[1], delta[2]};
    for (double alpha = 1.; alpha > std::numeric_limits<double>::epsilon(); alpha *= .5) {
      const auto trial = Add(x,Scale(step,alpha));
      if (Sub(trial,x) == Vec3{}) break;
      const auto motion = Sub(trial,seed.p);
      if (Norm(motion) > scale) continue;
      if (std::abs(Dot(motion,axis)) > 64.*std::numeric_limits<double>::epsilon()*
                                         (Norm(Sub(seed.p, Point{})) + scale)) continue;
      Costs next;
      if (!Evaluate(star,trial,next)) continue;
      double diff = 0.;
      bool accepted = true;
      for (size_t i = 0; i < old.size(); ++i) {
        accepted &= next[i].Preserves(old[i]);
        diff += next[i].cost - old[i].cost;
      }
      if (accepted && diff < 0. && diff <= 1.e-4*alpha*slope) {
        output = {seed.id,trial};
        return true;
      }
    }
    return false;
  }

  void Solve(World& world) {
    const auto colors = Color(world);
    std::vector<std::vector<size_t>> bucket(colors);
    for (size_t j = 0; j + 1 < first.size(); ++j)
      bucket[slots[incident[first[j]].slot].color].push_back(j);
    const double start = world.seconds();
    for (unsigned sweep = 0; sweep < 4; ++sweep) {
      size_t count = 0;
      for (unsigned i = 0; i < colors; ++i) {
        const auto color = sweep % 2 ? colors-1-i : i;
        std::vector<Node> local;
        Local(world, [&] {
          for (size_t j : bucket[color]) {
            Node update;
            if (Move(j,update)) local.push_back(update);
          }
        });
        const auto updates = CPassiveComm::Allgatherv(local,nullptr,world.comm);
        count += updates.size();
        for (const auto& v : updates) {
          auto& s = slots.at(index.at(v.id));
          if (s.color != color) throw std::logic_error("Unexpected BL motion color");
          s.current = v.p;
          s.moved = true;
        }
      }
      if (!world.rank)
        std::cout << "BL_SWEEP index=" << sweep << " candidates=" << slots.size()
                  << " colors=" << colors << " moved=" << count << " elapsed=" << world.seconds()-start << std::endl;
      if (!count) break;
    }
    double residual = 0., ratio = 0.;
    Local(world,[&] {
      for (size_t j = 0; j + 1 < first.size(); ++j) {
        const auto& t = incident[first[j]];
        const auto& v = t.cell.v[t.pivot];
        const auto now = Current(v);
        if (Sub(now,v.p) == Vec3{}) continue;
        Costs costs;
        if (!Evaluate(j,now,costs)) throw std::logic_error("Invalid final BL star");
        for (size_t i = first[j]; i < first[j+1]; ++i) {
          const auto& r = incident[i];
          if (!r.trust) throw std::logic_error("BL motion reached a fixed point");
          residual = std::max(residual,std::abs(Dot(Sub(now,v.p),r.normal)));
          ratio = std::max(ratio,Norm(Sub(now,v.p))/r.trust);
        }
      }
    });
    std::cout << "BL_RELAX rank=" << world.rank << " cells=" << incident.size()
              << " stars=" << first.size()-1 << " residual=" << residual << " ratio=" << ratio << std::endl;
    std::vector<Incident>().swap(incident);
  }

  void Install(Owned& mesh) const {
    for (auto& entry : mesh) {
      auto& row = entry.second;
      bool changed = false;
      for (auto& v : row.cell.v) {
        const auto p = Current(v);
        changed |= Sub(p,v.p) != Vec3{};
        v.p = p;
      }
      if (changed) ++row.version;
    }
  }
};
}  // namespace equilibrium
