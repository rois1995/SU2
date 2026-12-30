/*!
 * \brief Bounded tetrahedralization of a CAD cavity with a prescribed oriented skin.
 * \note Included in the private namespace of CNativeLocalCore3DPatch.cpp.
 */
class CADCavityFill {
  // A signed face number denotes the parity of the outward vertex order.
  using Mask = uint64_t;
  using Tet = std::array<unsigned, 4>;
  using Faces = std::array<int, 4>;
  static constexpr unsigned MaxNodes = 48;
  static constexpr unsigned MaxCells = SU2Native3D::MaximumReplacementCells;

  static Mask Bit(unsigned i) { return Mask{1} << i; }

  static int Face(unsigned a, unsigned b, unsigned c) {
    const bool odd = (a > b) ^ (a > c) ^ (b > c);
    const int i = std::min({a, b, c}), k = std::max({a, b, c});
    const int j = a + b + c - i - k;
    const int index = 1 + i + j * (j - 1) / 2 + k * (k - 1) * (k - 2) / 6;
    return odd ? -index : index;
  }

  static Faces Outward(const Tet& t) {
    return {Face(t[1], t[2], t[3]), Face(t[0], t[3], t[2]), Face(t[0], t[1], t[3]), Face(t[0], t[2], t[1])};
  }

  struct Side {
    Mask outside[2] = {};
    Mask apex[2] = {};
    int needed = 0;
    int kept = -1;
    std::array<unsigned char, 3> nodes{};
  };

  std::vector<SU2Native3D::Node> vertices_;
  std::vector<Side> sides_;
  std::vector<int> front_;
  std::vector<Tet> fill_;
  unsigned work_ = 0;

  Mask Outside(int f) const { return sides_[std::abs(f)].outside[f < 0]; }
  Mask Choices(int f) const { return sides_[std::abs(f)].apex[f < 0]; }

  unsigned Local(Id id) const {
    const auto it = std::lower_bound(vertices_.begin(), vertices_.end(), id,
                                     [](const SU2Native3D::Node& v, Id key) { return v.id < key; });
    return it != vertices_.end() && it->id == id ? static_cast<unsigned>(it - vertices_.begin()) : MaxNodes;
  }

  Tet FromFace(int f, unsigned opposite) const {
    const auto& v = sides_[std::abs(f)].nodes;
    return {opposite, v[0], v[f < 0 ? 2 : 1], v[f < 0 ? 1 : 2]};
  }

  // Exclude edges which pass through an unrelated face of the shell.
  bool Crosses(unsigned a, unsigned b) const {
    const Mask ends = Bit(a) | Bit(b);
    for (int f : front_) {
      if (!(Outside(f) & ends) || !(Outside(-f) & ends)) continue;
      const auto& v = sides_[std::abs(f)].nodes;
      bool positive = false, negative = false;
      for (unsigned i = 0; i < 3; ++i) {
        const int edge = Face(a, b, v[i]);
        const Mask next = Bit(v[(i + 1) % 3]);
        positive |= (Outside(edge) & next) != 0;
        negative |= (Outside(-edge) & next) != 0;
      }
      if (!positive || !negative) return true;
    }
    return false;
  }

  using Filter = std::function<bool(const std::array<Id, 4>&)>;
  void Candidates(double minimum, const SurfaceEdge* remove, const Filter& allowed) {
    const unsigned n = vertices_.size();
    std::array<Mask, MaxNodes> edges{};
    for (unsigned a = 0; a < n; ++a)
      for (unsigned b = a + 1; b < n; ++b)
        // B4.1 eliminates its old chord completely. A CAD disk may retain a chord inside the volume.
        if ((!remove || EdgeOf(vertices_[a].id, vertices_[b].id) != *remove) && !Crosses(a, b))
          edges[a] |= Bit(b);

    for (unsigned a = 0; a < n; ++a) {
      for (unsigned b = a + 1; b < n; ++b) {
        if (!(edges[a] & Bit(b))) continue;
        const Mask common = edges[a] & edges[b];
        for (unsigned c = b + 1; c < n; ++c) {
          if (!(common & Bit(c))) continue;
          const int f = Face(a, b, c);
          Mask ends = common & edges[c] & (Outside(f) | Outside(-f));
          for (; ends; ends &= ends - 1) {
            const unsigned d = First(ends);
            Tet t{a, b, c, d};
            if (!(Outside(f) & Bit(d))) std::swap(t[0], t[1]);
            const Faces faces = Outward(t);
            Mask covered = Bit(a) | Bit(b) | Bit(c) | Bit(d);
            for (int face : faces) covered |= Outside(face);
            if (covered != Bit(n) - 1) continue;  // A vertex would be buried in this tetrahedron.
            if (CADTetRatio(vertices_[t[0]].p, vertices_[t[1]].p, vertices_[c].p, vertices_[d].p) < minimum) continue;
            if (allowed && !allowed({vertices_[t[0]].id, vertices_[t[1]].id, vertices_[c].id, vertices_[d].id}))
              continue;
            for (unsigned i = 0; i < 4; ++i) sides_[std::abs(faces[i])].apex[faces[i] < 0] |= Bit(t[i]);
          }
        }
      }
    }
  }

  static unsigned First(Mask x) {
    unsigned i = 0;
    while ((x & 1) == 0) {
      ++i;
      x >>= 1;
    }
    return i;
  }

  bool Compatible(const Faces& faces) const {
    for (int f : faces) {
      const int required = sides_[std::abs(f)].needed;
      if (required ? required != f : !Choices(-f)) return false;
    }
    return true;
  }

  // A candidate on an interior face needs a neighbour on the opposite side.
  void Prune() {
    std::vector<int> unsupported;
    for (unsigned i = 1; i < sides_.size(); ++i) {
      const auto& side = sides_[i];
      if (side.needed) unsupported.push_back(-side.needed);
      else if (side.apex[0] && !side.apex[1]) unsupported.push_back(i);
      else if (side.apex[1] && !side.apex[0]) unsupported.push_back(-int(i));
    }
    while (!unsupported.empty()) {
      const int f = unsupported.back();
      unsupported.pop_back();
      while (Mask choices = Choices(f)) {
        const auto tet = FromFace(f, First(choices));
        const auto faces = Outward(tet);
        for (unsigned i = 0; i < 4; ++i) {
          const int face = faces[i];
          auto& side = sides_[std::abs(face)];
          Mask& apex = side.apex[face < 0];
          apex &= ~Bit(tet[i]);
          if (!apex && !side.needed && Choices(-face)) unsupported.push_back(-face);
        }
      }
    }
  }

  bool Search(Mask used) {
    int selected = 0;
    Mask choices = 0;
    unsigned least = MaxNodes + 1;
    for (int f : front_) {
      const auto& side = sides_[std::abs(f)];
      if (side.needed != f) continue;
      Mask feasible = 0;
      unsigned count = 0;
      for (Mask m = Choices(f); m && count < least; m &= m - 1) {
        if (++work_ > 2000000) return false;
        const unsigned apex = First(m);
        if (!Compatible(Outward(FromFace(f, apex)))) continue;
        feasible |= Bit(apex);
        ++count;
      }
      if (!count) return false;
      if (count < least) {
        selected = f;
        choices = feasible;
        least = count;
        if (least == 1) break;
      }
    }
    if (!selected) return used == Bit(vertices_.size()) - 1;
    if (fill_.size() == MaxCells) return false;

    const int kept = sides_[std::abs(selected)].kept;
    while (choices) {
      const unsigned apex = kept >= 0 && (choices & Bit(kept)) ? static_cast<unsigned>(kept) : First(choices);
      choices &= ~Bit(apex);
      const auto tet = FromFace(selected, apex);
      const auto faces = Outward(tet);
      const auto previous = front_.size();
      Mask next = used;
      for (unsigned i = 0; i < 4; ++i) {
        next |= Bit(tet[i]);
        int& required = sides_[std::abs(faces[i])].needed;
        if (required) {
          required = Closed;
        } else {
          required = -faces[i];
          front_.push_back(required);
        }
      }
      fill_.push_back(tet);
      if (Search(next)) return true;
      fill_.pop_back();
      front_.resize(previous);
      for (int f : faces) {
        int& required = sides_[std::abs(f)].needed;
        required = required == Closed ? f : 0;
      }
    }
    return false;
  }

  static constexpr int Closed = 1 << 20;

 public:
  bool Solve(const std::vector<Cell>& old, const std::vector<Ids>& shell, double minimum, std::vector<Cell>& out,
             const SurfaceEdge* remove = nullptr, const Node* inserted = nullptr,
             const Id* skip = nullptr, const Filter& allowed = {}) {
    std::map<Id, SU2Native3D::Node> nodes;
    for (const auto& cell : old)
      for (const auto& v : cell.v) nodes.emplace(v.id, v);
    if (skip && !nodes.erase(*skip)) return false;
    if (inserted && !nodes.emplace(inserted->id, *inserted).second) return false;
    const unsigned n = nodes.size();
    if (n < 4 || n > MaxNodes || shell.empty() || shell.size() > 4 * MaxCells) return false;
    for (const auto& entry : nodes) vertices_.push_back(entry.second);
    sides_.resize(1 + Face(n - 3, n - 2, n - 1));
    for (unsigned a = 0; a < n; ++a)
      for (unsigned b = a + 1; b < n; ++b)
        for (unsigned c = b + 1; c < n; ++c) {
          auto& side = sides_[Face(a, b, c)];
          side.nodes = {static_cast<unsigned char>(a), static_cast<unsigned char>(b), static_cast<unsigned char>(c)};
          for (unsigned d = c + 1; d < n; ++d) {
            const auto sign = SU2Native3D::Orientation(vertices_[a].p, vertices_[b].p, vertices_[c].p, vertices_[d].p);
            if (!sign) continue;
            side.outside[sign < 0] |= Bit(d);
            sides_[Face(a, b, d)].outside[sign > 0] |= Bit(c);
            sides_[Face(a, c, d)].outside[sign < 0] |= Bit(b);
            sides_[Face(b, c, d)].outside[sign > 0] |= Bit(a);
          }
        }
    for (const auto& triangle : shell) {
      const unsigned a = Local(triangle[0]), b = Local(triangle[1]), c = Local(triangle[2]);
      if (a == MaxNodes || b == MaxNodes || c == MaxNodes || a == b || b == c || c == a) return false;
      const int f = Face(a, b, c);
      auto& side = sides_[std::abs(f)];
      if (side.needed) return false;
      side.needed = f;
      front_.push_back(f);
    }
    for (const auto& cell : old) {
      Tet t{};
      for (unsigned i = 0; i < 4; ++i) t[i] = Local(cell.v[i].id);
      if (std::find(t.begin(), t.end(), MaxNodes) != t.end()) continue;
      const auto faces = Outward(t);
      for (unsigned i = 0; i < 4; ++i) {
        auto& side = sides_[std::abs(faces[i])];
        if (side.needed == faces[i]) side.kept = t[i];
      }
    }
    Candidates(minimum, remove, allowed);
    Prune();
    if (!Search(0)) return false;
    for (const auto& tet : fill_) {
      Cell cell;
      for (unsigned i = 0; i < 4; ++i) cell.v[i] = vertices_[tet[i]];
      out.push_back(cell);
    }
    return true;
  }
};
