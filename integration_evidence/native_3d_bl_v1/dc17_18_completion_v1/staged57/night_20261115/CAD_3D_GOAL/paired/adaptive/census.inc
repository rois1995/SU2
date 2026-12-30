// Each row owns an assessment. A shared geometric edge may have different row tensors.
struct Failure {
  Id id, v[4];
  Point p[4];
  double q, j, volume, length[6], tangent[6], normal[6];
  uint32_t panel;
  uint8_t level, marker, skin, stop, crease, partial;
  uint8_t station[4], role[6], reserved[4];
};
static_assert(sizeof(Failure) == 328);
struct Census {
  std::vector<uint8_t> causes;
  std::ofstream data;
  std::array<Ledger, 258> totals{};
  std::array<double, 258> volumes{};
  const WallSurfaceMesh* wall;
  const BLWallFrame* frame;
  const BLExtrusionResult* extrusion;

  void Start(const WallSurfaceMesh& w, const BLWallFrame& f, const BLExtrusionResult& x, int rank) {
    totals = {};
    volumes = {};
    wall = &w;
    frame = &f;
    extrusion = &x;
    causes.resize(x.outer_skin.coords.size());
    for (uint32_t i=0; i<causes.size(); ++i)
      causes[i]=Bit(study::reason.at(x.source.empty() ? i : x.source.at(i)));
    for (uint32_t i=0; i<x.primary.size(); ++i) causes.at(x.Primary(i)) |= Bit(study::reason.at(i));
    data.exceptions(std::ios::failbit | std::ios::badbit);
    data.open("failed-" + study::tag + "-" + std::to_string(rank) + ".bin", std::ios::binary);
  }

  void Cell(const OwnedCell& row, uint8_t k, uint32_t panel, const Corners& corner,
            const Vec3& axis, const std::array<double,4>& step, unsigned middle = 0, bool strip = false) {
    const auto& v = row.cell.v;
    if (!row.sensor_present || Orientation(v[0].p, v[1].p, v[2].p, v[3].p) <= 0)
      throw std::runtime_error("Invalid final cell");
    const auto a = Sub(v[1].p, v[0].p), b = Sub(v[2].p, v[0].p), c = Sub(v[3].p, v[0].p);
    const double volume = Dot(a, Cross(b, c)) / 6.;
    if (!(volume > 0.)) throw std::runtime_error("Unresolved floating volume");
    unsigned skin = 0;
    for (unsigned i = 0; i < 4; ++i)
      if (extrusion->outer_skin.id_to_index.count(v[i].id)) skin |= Bit(i);
    const unsigned region = k ? k : (skin ? 256 : 257);
    volumes[region] += volume;
    Quality check;
    check.Count(row);
    totals[region].add(check, 1);
    if (!check.any) return;

    Failure r{};
    r.id = row.cell.id;
    r.panel = panel;
    r.level = k;
    r.volume = volume;
    r.skin = skin;
    r.marker = k ? wall->tri_spec.at(panel) : 255;
    const auto shape = NodalMeasures(row);
    r.q = shape.mean_ratio;
    r.j = shape.minimum_scaled_jacobian;
    for (unsigned i = 0; i < 4; ++i) {
      r.v[i] = v[i].id;
      r.p[i] = v[i].p;
      if (k) {
        if (corner[i] == 3) r.station[i] = 255;           // H9 interior apex
        else if (corner[i] >= 6) r.station[i] = middle;  // common midsection
        else if (v[i].id > study::first) {
          r.station[i] = study::level.at(v[i].id - study::first);
          if (!r.station[i] || r.station[i] > k) throw std::logic_error("BL station");
        } else if (wall->vertex_ids.at(wall->triangles.at(panel).at(corner[i])) != v[i].id) {
          throw std::logic_error("BL wall corner");
        }
      }
      if (skin & Bit(i)) {
        const auto top = extrusion->outer_skin.id_to_index.at(v[i].id);
        r.stop |= causes.at(top);
      }
    }
    if (k) {
      for (auto col : wall->triangles.at(panel)) {
        r.crease |= Bit(frame->crease_kind.at(col));
        if (strip) {
          const auto& t = wall->triangles.at(panel);
          if (std::none_of(corner.begin(),corner.end(),[&](unsigned j) {return t.at(j)==col;})) continue;
        }
        r.partial += extrusion->vertex_layers.at(col) < k;
      }
    }
    if (strip) r.crease |= 128;
    unsigned index = 0;
    for (unsigned i = 1; i < 4; ++i) {
      for (unsigned j = 0; j < i; ++j, ++index) {
        r.length[index] = NodalEdgeLength(row, i, j);
        if (!k) continue;
        const int gap = std::abs(int(r.station[i]) - int(r.station[j]));
        if (corner[i] == 3 || corner[j] == 3) r.role[index] = 5;
        else if (gap > 1) r.role[index] = 4;
        else if (!gap) r.role[index] = 1;
        else if (corner[i] == corner[j] && study::Radial(v[i].id,v[j].id)) r.role[index] = 2;
        else r.role[index] = 3;
        const auto d = Sub(v[i].p, v[j].p);
        const double dn = Dot(d, axis);
        r.normal[index] = std::abs(dn) * 2. / (step[i] + step[j]);
        const auto dt = Sub(d, Scale(axis, dn));
        if (Norm(dt) > 0.) {
          OwnedCell tangent;
          tangent.cell.v[0].p = {0, 0, 0};
          tangent.cell.v[1].p = {dt[0], dt[1], dt[2]};
          tangent.sensor[0] = row.sensor[i];
          tangent.sensor[1] = row.sensor[j];
          r.tangent[index] = NodalEdgeLength(tangent, 0, 1);
        }
      }
    }
    data.write(reinterpret_cast<const char*>(&r), sizeof r);
  }

  void Retained(const Owned& layers, const std::vector<BLWallSpec>& specs, const Owned& outer, int rank) {
    const auto visit = [&](const BLRowCell& source, const Vec3* angular) {
      auto found = layers.find(source.id);
      if (found == layers.end()) {
        if (angular) throw std::logic_error("Missing angular cell");
        return;
      }
      const RowMetric field(*wall, *frame, specs, *extrusion, source, angular);
      auto row = found->second;
      Corners corner;
      std::array<double,4> height;
      for (unsigned j = 0; j < 4; ++j) {
        const auto c = corner[j] = Column(source.corners, j);
        row.sensor[j] = field.At(c, row.sensor[j]);
        const auto& h = field.spacing;
        height[j] = c < 3 ? h[c] : (h[0] + h[1] + h[2]) / 3.;
      }
      Cell(row, source.level, source.panel, corner, field.axis, height, 0, angular!=nullptr);
    };
    for (const auto& source : extrusion->local_rows) visit(source,nullptr);
    for (const auto& strip : extrusion->strips) visit(strip.cell,&strip.normal);
    for (const auto& entry : outer) Cell(entry.second, 0, UINT32_MAX, {}, {}, {});
    data.close();
    std::ofstream out("census-" + study::tag + "-" + std::to_string(rank) + ".csv");
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out.precision(17);
    size_t count = 0;
    for (unsigned k = 1; k < totals.size(); ++k) {
      const auto& t = totals[k];
      if (k < 256) {
        for (auto member : {&Ledger::count, &Ledger::q, &Ledger::jac, &Ledger::length, &Ledger::shape, &Ledger::any})
          if (t.*member != original[k].*member - retired[k].*member + inserted[k].*member)
            throw std::logic_error("Incorrect BL ledger at " + std::to_string(k));
        count += t.count;
      }
      if (t.count) out << k << t << ',' << volumes[k] << '\n';
    }
    if (count != layers.size() || totals[256].count + totals[257].count != outer.size())
      throw std::logic_error("Missing final cells");
    out.close();
  }
};
Census census;
