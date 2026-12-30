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
  int sign;
};

// The replacement must have exactly the old oriented boundary. Only faces
// whose IDs change and the newly generated cells enter this identity.
void Trace(std::vector<Incidence>& entries, const Cell& t, int side) {
  for (unsigned j = 0; j < 4; ++j) {
    const auto a = t.v[(j + 1) % 4].id, b = t.v[(j + 2) % 4].id, c = t.v[(j + 3) % 4].id;
    const bool odd = ((a > b) + (a > c) + (b > c) + j) % 2;
    entries.push_back({MakeFaceKey(a, b, c), odd ? -side : side});
  }
}

bool SameBoundary(World& world, std::vector<Incidence>& entries) {
  const auto compact = [](std::vector<Incidence>& list) {
    std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.face.v < b.face.v; });
    size_t n = 0;
    for (size_t i = 0; i < list.size();) {
      auto entry = list[i++];
      while (i < list.size() && entry.face == list[i].face) entry.sign += list[i++].sign;
      if (entry.sign) list[n++] = entry;
    }
    list.resize(n);
  };
  compact(entries);
  if (world.size > 1) {
    entries = CPassiveComm::Allgatherv(entries, nullptr, world.comm);
    compact(entries);
  }
  return entries.empty();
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
  void Normals(unsigned k, const std::vector<Vec3>& ray, const std::vector<double>& cut,
               const std::vector<double>& h, const Extension& smooth, const std::vector<uint32_t>& panels) {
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
    for (size_t i = 0; i < smooth.free.size(); ++i)
      mid[smooth.free[i]] = Add(mid[smooth.free[i]], motion[i]);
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

  void Grow(const std::vector<double>& reach) {
    const size_t n = reach.size();
    std::vector<uint8_t> fixed = frame.crease_kind;
    result.released.resize(n);
    for (const auto v : frame.rim) fixed[v] = 1;
    std::vector<Vec3> ray(n);
    std::vector<double> cut = reach, step(n);
    for (size_t v = 0; v < n; ++v) {
      step[v] = First(v);
      ray[v] = Scale(frame.growth_dir[v], std::min(Miter(v), 2.85));
      if (!open[v]) continue;
      double d = 0., h = step[v];
      for (unsigned k = 1; k <= result.vertex_layers[v]; ++k) {
        const auto next = d + ColumnStep(h, frame.t_loc[v] - d);
        if (k > 1 && next * layout.sector[layout.line[v]].opening >= 1.) {
          cut[v] = d;
          break;
        }
        d = next;
        h *= specs[frame.vertex_spec[v]].growth;
      }
    }
    const Extension smooth(wall, layout, fixed, ray, reach, open);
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
        const auto& sector = open[v] ? layout.sector[layout.line[v]] : straight;
        const auto growth = specs[frame.vertex_spec[v]].growth;
        current[v] = previous[v].Advance(sector, id, point, h, growth, First(v));
        radius[v] = current[v].radius;
        const auto arc = current[v].arc;
        if (arc.intervals && !previous[v].arc.intervals) {
          center[v] = regular[v];
          result.released[v] = uint8_t(k);
        }
        const auto scale = k == 1 ? Miter(v) : std::min(Miter(v), 2.85);
        regular[v] = Add(regular[v], Scale(frame.growth_dir[v], h * scale));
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
      if (renamed) Trace(entries, t, -1);
      Replace(t, row.panel);
      if (renamed) Trace(entries, t, 1);
    }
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
      const auto remained = Close(vertices, target, map(wall.vertex_ids, source), [&](const auto& cell) {
        Emit(panel, cell, 0);
      });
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
        v.p = skin.coords[i->second];
      }
    }
  }
};
}  // namespace front
}  // namespace
