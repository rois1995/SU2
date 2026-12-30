/*!
 * \file CNativeLocalBLSections.inc
 * \brief Local changes of section topology after the collision and clearance sweep.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */
namespace {
namespace front {

struct Site {
  uint32_t column;
  Point p;
  Vec3 normal;
  double step;
};

using Sites = std::unordered_map<Id, Site>;
using Bindings = std::unordered_map<uint32_t, SU2Native3D::FacetBinding>;

void ShareRidgeMetrics(World& world, const BLWallFrame& frame, const std::vector<const Tensor*>& local,
                       std::vector<Tensor>& tensors) {
  struct Sample {
    uint32_t v;
    Tensor m;
  };
  std::vector<Sample> send;
  for (uint32_t v = 0; v < local.size(); ++v)
    if (frame.crease_kind[v] == 1 && local[v]) send.push_back({v, *local[v]});
  const auto samples = world.size == 1 ? std::move(send) : CPassiveComm::Allgatherv(send, nullptr, world.comm);
  std::vector<bool> known(local.size());
  for (const auto& s : samples) {
    auto& t = tensors[s.v];
    const auto& m = s.m;
    if (known[s.v] && (t.xx != m.xx || t.xy != m.xy || t.xz != m.xz || t.yy != m.yy || t.yz != m.yz || t.zz != m.zz))
      throw std::runtime_error("Inconsistent BL ridge tensor across ranks.");
    t = m;
    known[s.v] = true;
  }
  for (uint32_t v = 0; v < local.size(); ++v)
    if (frame.crease_kind[v] == 1 && !known[v]) throw std::runtime_error("Missing BL ridge sensor.");
}

struct Incidence {
  FaceKey face;
  int orientation;  // +1, -1 for an old face and +2, -2 for a new face

  template <class Stream>
  void Fields(Stream& stream) {
    stream(face.v, orientation);
  }
};

void Trace(std::vector<Incidence>& entries, const Cell& t, int side) {
  const int tag = side < 0 ? 1 : 2;
  for (unsigned j = 0; j < 4; ++j) {
    const auto a = t.v[(j + 1) % 4].id, b = t.v[(j + 2) % 4].id, c = t.v[(j + 3) % 4].id;
    const bool odd = ((a > b) + (a > c) + (b > c) + j) % 2;
    entries.push_back({MakeFaceKey(a, b, c), odd ? -tag : tag});
  }
}

// Each internal face has one incident tetrahedron per side. Check multiplicity
// before cancelling opposite signs, including pairs on different ranks.
bool MatchingFaces(std::vector<Incidence>& entries) {
  std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) { return a.face.v < b.face.v; });
  for (size_t i = 0; i < entries.size();) {
    const auto key = entries[i].face;
    if (key.v[0] == key.v[1] || key.v[1] == key.v[2]) return false;
    bool seen[2][2]{};
    do {
      const auto orientation = entries[i++].orientation;
      if (!orientation || orientation < -2 || orientation > 2) return false;
      bool& present = seen[std::abs(orientation) - 1][orientation > 0];
      if (present) return false;
      present = true;
    } while (i < entries.size() && entries[i].face == key);
    if (seen[0][1] - seen[0][0] != seen[1][1] - seen[1][0]) return false;
  }
  return true;
}

bool SameBoundary(World& world, std::vector<Incidence>& entries) {
  if (world.size == 1) return MatchingFaces(entries);
  std::vector<std::vector<Incidence>> target;
  rows::Local(world, [&] {
    target.resize(world.size);
    for (const auto& e : entries) target[FaceKeyHash{}(e.face) % world.size].push_back(e);
    std::vector<Incidence>().swap(entries);
  });
  entries = world.exchange(target);
  return !world.reduce<unsigned>(!MatchingFaces(entries), CPassiveComm::Op::MAX);
}

struct Sections {
  const WallSurfaceMesh& wall;
  const BLWallFrame& frame;
  const std::vector<BLWallSpec>& specs;
  const std::vector<std::vector<Id>>& stations;
  const std::vector<unsigned>& order;
  const Bindings& owners;
  bool retain;
  BLExtrusionResult& result;
  BLStitchResult& stitched;
  Owned& cells;
  Id point, cell;
  Layout layout;
  Sites sites;
  std::unordered_map<Id, Arc> replacement;
  std::vector<uint8_t> open;
  std::vector<Section> current;
  std::vector<BLExtrudedTet> additional;
  std::vector<Incidence> entries;
  size_t generated = 0;
  std::vector<std::pair<Cell*, Cell>> edited{};

  // Ordinary cells retain their addresses in Owned throughout a proposal.
  // Trial strips and caps occupy a disjoint suffix of its global ID range.
  void Restore(const WallSurfaceMesh& skin, Id last) {
    for (auto i = edited.rbegin(); i != edited.rend(); ++i) *i->first = i->second;
    cells.erase(cells.upper_bound(last), cells.end());
    for (const auto& strip : result.strips) {
      if (!stitched.protection.cell_layer.erase(strip.cell.id))
        throw std::logic_error("Lost BL strip protection during withdrawal.");
    }
    stitched.inserted_bl_tets -= result.strips.size();
    stitched.protection.outer_skin_tets.clear();
    result.outer_skin = skin;
    result.extra_sites = 0;
    result.strips.clear();
    result.panel_normal.clear();
    result.source.clear();
    result.skin_normal.clear();
    result.released.clear();
  }

  static Id Take(Id& last) {
    if (last == std::numeric_limits<Id>::max()) throw std::overflow_error("BL identifier range exhausted.");
    return ++last;
  }

  unsigned Corner(uint32_t f, uint32_t v) const {
    const auto& t = wall.triangles[f];
    for (unsigned j = 0; j < 3; ++j)
      if (t[j] == v) return j;
    throw std::logic_error("BL site outside incident panel.");
  }

  // Every new cell is numbered in the replicated traversal. Only its panel
  // owner inserts the cell into the distributed mesh.
  void Emit(uint32_t panel, const std::array<Id, 4>& vertices, uint8_t level, Vec3 normal = {}) {
    const Id id = Take(cell);
    if (level) ++generated;
    const bool own = owners.count(panel);
    if (!own && !(level && retain)) return;
    OwnedCell row;
    row.cell.id = id;
    row.sensor_present = true;
    uint8_t corners = 0;
    for (unsigned j = 0; j < 4; ++j) {
      const auto& s = sites.at(vertices[j]);
      row.cell.v[j] = {vertices[j], s.p};
      row.sensor[j] = result.wall_sensors[s.column];
      corners |= uint8_t(Corner(panel, s.column) << (2 * j));
    }
    if (level && retain) additional.push_back({row.cell, level, panel, wall.tri_spec[panel], false, false});
    if (!own) return;
    Trace(entries, row.cell, 1);
    if (!cells.emplace(id, std::move(row)).second) throw std::logic_error("Duplicate BL front cell.");
    if (level) {
      result.strips.push_back({{id, panel, level, corners}, normal});
      stitched.protection.cell_layer.emplace(id, level);
      ++stitched.inserted_bl_tets;
    }
  }

  double First(uint32_t v) const {
    return frame.h0_loc.size() == wall.coords.size() ? frame.h0_loc[v] : specs[frame.vertex_spec[v]].h0;
  }
  double Miter(uint32_t v) const { return v < frame.miter_scale.size() ? frame.miter_scale[v] : 1.; }

  void ConnectRidges(const std::vector<Section>& previous, unsigned k) {
    for (const auto& e : frame.ridges) {
      const auto a = e[0], b = e[1], f = e[2];
      if (!current[a].arc.intervals && !current[b].arc.intervals) continue;
      const auto ends = [&](const std::vector<Section>& level) {
        const auto arc = [&](uint32_t v) { return level[v].Path(v, layout.side[f][Corner(f, v)]); };
        return std::array<Arc, 2>{arc(a), arc(b)};
      };
      const auto mid = [&](unsigned v) {
        const auto base = previous[v].depth;
        // Use the identical rounded key as AdvanceTriangle on both sheets.
        const double step = ColumnStep(current[v].step, frame.t_loc[v] - base);
        return std::make_pair(base + .5 * step, order[v]);
      };
      Connect(ends(previous), ends(current), unsigned(mid(b) < mid(a)),
              [&](const std::array<Id, 4>& tet, size_t moving, unsigned) {
                const auto n = Add(sites.at(tet[moving]).normal, sites.at(tet[3]).normal);
                if (!(Norm(n) > 0.)) throw std::logic_error("Undefined BL sector normal.");
                Emit(f, tet, uint8_t(k), Normalize(n));
              });
    }
  }

  void Replace(Cell& t, uint32_t panel) const {
    for (auto& vertex : t.v) {
      const auto found = replacement.find(vertex.id);
      if (found != replacement.end()) {
        const auto& arc = found->second;
        const auto v = sites.at(arc.first).column;
        vertex.id = arc.PointId(layout.side[panel][Corner(panel, v)] ? arc.intervals : 0);
      }
      const auto site = sites.find(vertex.id);
      if (site != sites.end()) vertex.p = site->second.p;
    }
  }

  // Predict the panel frame at the commanded half-step, independent of
  // the subsequent constrained motion and the chosen tetrahedralization.
  void Normals(unsigned k, const std::vector<Vec3>& ray, const std::vector<double>& cut, const std::vector<double>& h,
               const Extension& smooth, const std::vector<uint32_t>& panels) {
    const auto nv = ray.size();
    std::vector<double> radius(nv);
    std::vector<Point> mid(nv);
    for (size_t v = 0; v < nv; ++v) {
      const double first = First(v);
      const double d = (h[v] - first) / (specs[frame.vertex_spec[v]].growth - 1.) + .5 * h[v];
      if (open[v]) radius[v] = std::max(0., d - cut[v]);
      const auto origin = Add(wall.coords[v], Scale(frame.growth_dir[v], first * Miter(v)));
      mid[v] = Add(origin, Scale(ray[v], d - first - radius[v]));
    }
    const auto motion = smooth.Solve(radius);
    for (size_t i = 0; i < smooth.free.size(); ++i) mid[smooth.free[i]] = Add(mid[smooth.free[i]], motion[i]);
    for (auto f : panels) {
      std::array<Point, 3> face;
      for (unsigned j = 0; j < 3; ++j) {
        const auto v = wall.triangles[f][j];
        face[j] = mid[v];
        if (radius[v] > 0.) {
          const auto& sector = layout.sector[layout.line[v]];
          face[j] = Add(face[j], Scale(sector.Direction(layout.side[f][j]), radius[v]));
        }
      }
      const auto area = Cross(Sub(face[1], face[0]), Sub(face[2], face[0]));
      if (!(Norm(area) > 0.)) throw std::runtime_error("Undefined BL section normal.");
      result.panel_normal.emplace((uint64_t(f) << 8) | k, Normalize(area));
    }
  }

  // Maximal displacement from the unbranched ray per unit of angular radius.
  // On a short arc with both end projections positive the minimum projection
  // is attained at one of its ends. Otherwise use the triangle inequality.
  double Support(size_t v) const {
    const auto& arc = layout.sector.at(layout.line.at(v));
    const auto ray = Scale(frame.growth_dir[v], std::min(Miter(v), 2.85));
    const auto a = arc.start, b = arc.Direction(1.);
    if (std::min(Dot(a, ray), Dot(b, ray)) <= 0.) return 1. + Norm(ray);
    return std::max({1., Norm(Sub(a, ray)), Norm(Sub(b, ray))});
  }

  std::vector<double> Plan(const std::vector<std::vector<uint32_t>>& neighbors, const std::vector<double>& reach,
                           const std::vector<double>& step, const std::vector<uint8_t>& active,
                           const std::vector<uint8_t>& blocked) {
    const auto n = reach.size();
    open.assign(n, 0);
    using Event = std::pair<double, uint32_t>;
    std::priority_queue<Event, std::vector<Event>, std::greater<Event>> queue;
    std::vector<double> distance(n, std::numeric_limits<double>::infinity());
    for (uint32_t v = 0; v < n; ++v) {
      // A column that has no further commanded station ended normally.
      const bool stopped = !active[v] && ColumnStep(step[v], frame.t_loc[v] - reach[v]) > 0.;
      const bool constrained = blocked[v] || (v < wall.plane_normal.size() && Norm(wall.plane_normal[v]) > .5);
      const auto i = layout.line[v];
      const bool eligible = i != UINT32_MAX && result.vertex_layers[v] > 1 && !constrained;
      if (stopped || (frame.crease_kind[v] && !eligible)) {
        distance[v] = 0.;
        queue.emplace(0., v);
      }
      open[v] = eligible && reach[v] * layout.sector[i].opening >= 1.;
    }
    while (!queue.empty()) {
      const auto [d, v] = queue.top();
      queue.pop();
      if (d != distance[v]) continue;
      for (const auto w : neighbors[v]) {
        const auto offered = d + Norm(Sub(wall.coords[v], wall.coords[w]));
        if (offered < distance[w]) {
          distance[w] = offered;
          queue.emplace(offered, w);
        }
      }
    }

    std::vector<double> cut = reach;
    for (size_t v = 0; v < n; ++v) {
      if (!open[v]) continue;
      const auto& arc = layout.sector[layout.line[v]];
      const double room = distance[v] / Support(v);
      double d = 0., h = First(v);
      open[v] = 0;
      for (unsigned k = 1; k <= result.vertex_layers[v]; ++k) {
        const auto next = d + ColumnStep(h, frame.t_loc[v] - d);
        const auto remaining = reach[v] - d;
        if (k > 1 && next * arc.opening >= 1. && remaining <= room) {
          if (remaining * arc.opening >= 1.) {
            cut[v] = d;
            open[v] = 1;
          }
          break;
        }
        d = next;
        h *= specs[frame.vertex_spec[v]].growth;
      }
    }
    return cut;
  }

  void Grow(const std::vector<double>& reach, const std::unordered_map<Id, Point>& moved,
            const std::vector<double>& cut, const std::vector<double>& next_step, const std::vector<uint8_t>& active) {
    const size_t n = reach.size();
    std::vector<uint8_t> fixed = frame.crease_kind;
    result.released.resize(n);
    for (const auto v : frame.rim) fixed[v] = 1;
    std::vector<Vec3> ray(n);
    std::vector<double> step(n), support = reach;
    for (size_t v = 0; v < n; ++v) {
      step[v] = First(v);
      ray[v] = Scale(frame.growth_dir[v], std::min(Miter(v), 2.85));
      if (!active[v] && ColumnStep(next_step[v], frame.t_loc[v] - reach[v]) > 0.) fixed[v] = 1;
      if (open[v]) support[v] = reach[v] - cut[v];
    }
    const Extension smooth(wall, layout, fixed, ray, support, open);
    auto changed = open;
    for (auto v : smooth.free) changed[v] = 1;
    std::vector<uint32_t> panels;
    for (uint32_t f = 0; f < wall.triangles.size(); ++f) {
      const auto& t = wall.triangles[f];
      if (owners.count(f) && (changed[t[0]] || changed[t[1]] || changed[t[2]])) panels.push_back(f);
    }
    std::vector<uint8_t> ridge(n, 0);
    for (const auto& e : frame.ridges) ridge[e[0]] = ridge[e[1]] = 1;
    std::vector<Section> previous(n);
    current.resize(n);
    auto regular = wall.coords;
    std::vector<Point> center(n);
    std::vector<double> radius(n);
    for (uint32_t v = 0; v < n; ++v) {
      previous[v].arc.first = wall.vertex_ids[v];
      if (ridge[v]) sites.emplace(wall.vertex_ids[v], Site{v, regular[v], {}, 0.});
    }
    const Sector straight{};
    for (unsigned k = 1; k <= result.layers_built; ++k) {
      for (uint32_t v = 0; v < n; ++v) {
        current[v] = previous[v];
        if (k > 1) step[v] *= specs[frame.vertex_spec[v]].growth;
        if (k > result.vertex_layers[v]) continue;
        const double h = ColumnStep(step[v], frame.t_loc[v] - previous[v].depth);
        const auto id = stations[k - 1][v];
        const bool born = open[v] && previous[v].depth >= cut[v];
        const auto& sector = born ? layout.sector[layout.line[v]] : straight;
        const auto growth = specs[frame.vertex_spec[v]].growth;
        current[v] = previous[v].Advance(sector, id, point, h, growth, First(v));
        radius[v] = current[v].radius;
        const auto arc = current[v].arc;
        if (arc.intervals && !previous[v].arc.intervals) {
          if (previous[v].depth != cut[v]) throw std::logic_error("Incorrect BL aperture station.");
          center[v] = regular[v];
          result.released[v] = uint8_t(k);
        }
        const auto scale = k == 1 ? Miter(v) : std::min(Miter(v), 2.85);
        regular[v] = Add(regular[v], Scale(frame.growth_dir[v], h * scale));
        const auto adjusted = moved.find(id);
        if (adjusted != moved.end()) regular[v] = adjusted->second;
        if (!arc.intervals) {
          if (ridge[v]) sites.emplace(id, Site{v, regular[v], {}, 0.});
          continue;
        }
        replacement.emplace(id, arc);
        result.extra_sites += arc.intervals;
        for (unsigned j = 0; j <= arc.intervals; ++j) {
          const auto dir = sector.Direction(double(j) / arc.intervals);
          sites.emplace(arc.PointId(j), Site{v, Add(center[v], Scale(dir, radius[v])), dir, step[v]});
        }
      }
      if (k > 1) {
        const auto motion = smooth.Solve(radius);
        for (size_t i = 0; i < smooth.free.size(); ++i) {
          const uint32_t v = smooth.free[i];
          if (k <= result.vertex_layers[v])
            sites.emplace(current[v].arc.first, Site{v, Add(regular[v], motion[i]), frame.growth_dir[v], step[v]});
        }
        Normals(k, ray, cut, step, smooth, panels);
        ConnectRidges(previous, k);
      }
      previous.swap(current);
    }
    current.swap(previous);
    for (uint32_t v = 0; v < n; ++v)
      if (current[v].depth != reach[v] || open[v] != bool(current[v].arc.intervals))
        throw std::logic_error("Inconsistent depth or branch on the BL front.");
    for (const auto& row : result.local_rows) {
      auto& t = cells.at(row.id).cell;
      const auto& face = wall.triangles[row.panel];
      if (!changed[face[0]] && !changed[face[1]] && !changed[face[2]]) continue;
      const bool renamed = std::any_of(t.v.begin(), t.v.end(), [&](const Node& v) { return replacement.count(v.id); });
      edited.emplace_back(&t, t);
      if (renamed) Trace(entries, t, -1);
      Replace(t, row.panel);
      if (renamed) Trace(entries, t, 1);
    }
  }

  void Retain() {
    for (auto& t : result.tets) Replace(t.cell, t.wall_tri);
    result.tets.insert(result.tets.end(), additional.begin(), additional.end());
  }

  void Join() {
    auto& skin = result.outer_skin;
    const auto n = wall.coords.size();
    const auto hub = skin.vertex_ids;
    const auto base = skin.coords;
    result.source.resize(n);
    std::iota(result.source.begin(), result.source.end(), uint32_t(0));
    result.skin_normal.resize(n);
    std::vector<uint32_t> far(n);
    for (uint32_t v = 0; v < n; ++v) {
      const auto arc = current[v].arc;
      if (!arc.intervals) {
        const auto pos = sites.emplace(hub[v], Site{v, base[v], {}, 0.}).first;
        skin.coords[v] = pos->second.p;
        continue;
      }
      // The old outer vertex becomes an interior vertex of the bridge.
      sites.emplace(hub[v], Site{v, base[v], {}, 0.});
      skin.vertex_ids[v] = arc.first;
      skin.coords[v] = sites.at(arc.first).p;
      result.skin_normal[v] = sites.at(arc.first).normal;
      for (unsigned j = 1; j <= arc.intervals; ++j) {
        const auto id = arc.PointId(j);
        const auto& site = sites.at(id);
        if (skin.coords.size() >= UINT32_MAX) throw std::overflow_error("BL skin index range exhausted.");
        far[v] = uint32_t(skin.coords.size());
        skin.coords.push_back(site.p);
        skin.vertex_ids.push_back(id);
        result.source.push_back(v);
        result.skin_normal.push_back(site.normal);
      }
    }
    skin.plane_normal.clear();
    skin.cad_normal.clear();
    skin.cad_has_diff.clear();
    skin.cad_k1.clear();
    skin.cad_k2.clear();
    skin.BuildIndex();
    for (uint32_t f = 0; f < wall.triangles.size(); ++f) {
      auto& triangle = skin.triangles[f];
      for (unsigned j = 0; j < 3; ++j)
        if (open[triangle[j]] && layout.side[f][j]) triangle[j] = far[triangle[j]];
    }
    const auto join = [&](uint32_t panel, const Panel& t, bool strip) {
      const Panel source = {result.source[t[0]], result.source[t[1]], result.source[t[2]]};
      const auto map = [&](const std::vector<Id>& field, const Panel& face) {
        return std::array<Id, 3>{{field[face[0]], field[face[1]], field[face[2]]}};
      };
      auto vertices = map(skin.vertex_ids, t);
      const auto target = map(hub, source);
      const auto remained =
          Close(vertices, target, map(wall.vertex_ids, source), [&](const auto& cell) { Emit(panel, cell, 0); });
      if (remained == strip || (remained && vertices != target))
        throw std::logic_error("Unmatched coarse face in BL transition.");
    };
    for (uint32_t f = 0; f < wall.triangles.size(); ++f) {
      const auto& t = wall.triangles[f];
      if (open[t[0]] || open[t[1]] || open[t[2]]) join(f, skin.triangles[f], false);
    }
    for (const auto& edge : frame.ridges) {
      const auto a = edge[0], b = edge[1], f = edge[2];
      if (!open[a] && !open[b]) continue;
      const auto path = [&](uint32_t v) { return current[v].Path(v, layout.side[f][Corner(f, v)]); };
      Cover({path(a), path(b)}, [&](const auto& face, size_t, unsigned) {
        const Panel t{skin.id_to_index.at(face[0]), skin.id_to_index.at(face[1]), skin.id_to_index.at(face[2])};
        skin.triangles.push_back(t);
        skin.tri_spec.push_back(wall.tri_spec[f]);
        join(f, t, true);
      });
    }
    auto& touched = stitched.protection.outer_skin_tets;
    touched.clear();
    for (auto& [id, row] : cells) {
      if (stitched.protection.IsProtectedCell(id)) continue;
      for (auto& v : row.cell.v) {
        const auto i = skin.id_to_index.find(v.id);
        if (i == skin.id_to_index.end()) continue;
        touched.insert(id);
        const auto p = skin.coords[i->second];
        if (p.x == v.p.x && p.y == v.p.y && p.z == v.p.z) continue;
        if (edited.empty() || edited.back().first != &row.cell) edited.emplace_back(&row.cell, row.cell);
        v.p = p;
      }
    }
  }
};
}  // namespace front
}  // namespace
