static std::vector<Tensor> WallMetrics(World& world, const Owned& cells, const WallSurfaceMesh& wall) {
  const size_t n = wall.coords.size();
  const double absent = -std::numeric_limits<double>::infinity();
  using Packed = std::array<double,6>;
  const auto pack = [](Tensor m) { return Packed{m.xx,m.xy,m.xz,m.yy,m.yz,m.zz}; };
  Packed missing;
  missing.fill(absent);
  std::vector<Packed> local(n,missing), all(n,missing);
  for (const auto& entry : cells) {
    const auto& row = entry.second;
    if (!row.sensor_present) throw std::runtime_error("Missing pre-BL tensor");
    for (unsigned j = 0; j < 4; ++j) {
      auto hit = wall.id_to_index.find(row.cell.v[j].id);
      if (hit == wall.id_to_index.end()) continue;
      auto& slot = local.at(hit->second);
      if (slot != missing && slot != pack(row.sensor[j])) throw std::runtime_error("Nonunique wall tensor");
      slot = pack(row.sensor[j]);
    }
  }
#ifdef HAVE_MPI
  if (world.size > 1) {
    if (n > size_t(std::numeric_limits<int>::max())/6) throw std::overflow_error("Too many wall metrics");
    MPI_Allreduce(local.data(),all.data(),int(6*n),MPI_DOUBLE,MPI_MAX,world.comm);
  } else
#endif
    all = local;
  std::vector<Tensor> out(n);
  for (size_t j = 0; j < n; ++j) {
    const auto& m = all[j];
    if (m == missing || (local[j] != missing && m != local[j])) throw std::runtime_error("Unmatched wall metric");
    out[j] = Tensor{m[0],m[1],m[2],m[3],m[4],m[5]};
  }
  return out;
}

// Close the lowest available column first. Only the original growth sequence is admissible.
static std::vector<unsigned> CompatibleEnds(World& world, const Owned& cells, const WallSurfaceMesh& wall,
    const BLWallFrame& frame, const std::vector<BLWallSpec>& specs, const std::vector<Vector>& normal, unsigned layers) {
  const auto sensor = WallMetrics(world,cells,wall);
  const Growth plan(wall,frame,specs,layers);
  const auto& x = wall.coords;
  const auto n = x.size();
  const auto growth = [&](size_t i) { return specs.at(frame.vertex_spec[i]).growth; };
  const auto step = [&](size_t i, unsigned k) { return frame.h0_loc[i]*std::pow(growth(i),double(k-1)); };
  const auto depth = [&](size_t i, unsigned k) {
    if (k == plan.end[i]) return plan.height[i];
    const auto g = growth(i);
    return frame.h0_loc[i]*(g == 1. ? k : (std::pow(g,double(k))-1.)/(g-1.));
  };
  const auto point = [&](size_t i, double z) {
    const double h = std::min(z,frame.h0_loc[i]), m = frame.miter_scale[i];
    return Add(x[i],Scale(frame.growth_dir[i],h*m+(z-h)*std::min(m,2.85)));
  };
  const auto middle = [&](size_t i, unsigned k) {
    const double d = step(i,k), g = growth(i);
    const double before = g == 1. ? (k-1)*d : (d-frame.h0_loc[i])/(g-1.);
    return point(i,before+.5*d);
  };
  auto end = plan.end;
  struct Side { uint32_t v, other; };
  std::vector<std::vector<Side>> ring(n);
  for (const auto& t : wall.triangles)
    for (int j = 0; j < 3; ++j) {
      ring[t[j]].push_back({t[(j+1)%3],t[(j+2)%3]});
      ring[t[j]].push_back({t[(j+2)%3],t[(j+1)%3]});
    }
  size_t evaluations = 0;
  const auto length = [&](uint32_t i, unsigned ki, Side side) {
    ++evaluations;
    const auto j = side.v, kj = end[j], k = std::max(ki,kj);
    const auto a = middle(i,k);
    const auto b = middle(j,k);
    const auto c = middle(side.other,k);
    const auto area = Cross(Sub(b,a),Sub(c,a));
    if (!(Norm(area)>0)) throw std::runtime_error("Singular projected wall triangle");
    const auto axis = Normalize(area);
    OwnedCell edge{};
    for (unsigned p = 0; p < 2; ++p) {
      const auto v = p ? j : i, last = p ? kj : ki;
      edge.cell.v[p].p = point(v,depth(v,last));
      Tensor row = sensor[v], skin = row;
      Constrain(row,axis,step(v,k));
      Constrain(skin,normal[v],std::max(2.*step(v,last),5.e-4));
      const auto& m = sensor[v];
      edge.sensor[p] = Tensor{row.xx+(skin.xx-m.xx),row.xy+(skin.xy-m.xy),row.xz+(skin.xz-m.xz),
                              row.yy+(skin.yy-m.yy),row.yz+(skin.yz-m.yz),row.zz+(skin.zz-m.zz)};
    }
    const double value = NodalEdgeLength(edge,0,1);
    if (!std::isfinite(value)) throw std::runtime_error("Invalid terminal metric length");
    return value;
  };
  using Item = std::pair<double,uint32_t>;
  std::priority_queue<Item,std::vector<Item>,std::greater<Item>> queue;
  for (uint32_t i = 0; i < n; ++i) {
    if (!end[i]) throw std::runtime_error("No admissible first row");
    queue.emplace(plan.height[i],i);
  }
  const auto limit = SU2Native3D::MaximumMetricEdge;
  std::vector<uint8_t> closed(n);
  size_t reductions = 0;
  double previous = 0;
  while (!queue.empty()) {
    const auto [low,j] = queue.top();
    queue.pop();
    if (closed[j]) continue;
    if (low < previous || low != depth(j,end[j])) throw std::runtime_error("Height queue lost order");
    previous = low;
    closed[j] = 1;
    for (const auto& from : ring[j]) {
      const auto i = from.v;
      if (closed[i] || end[i] == 1 || length(i,end[i],{j,from.other}) <= limit) continue;
      // Do not exchange a long edge with a new violation on another settled neighbor.
      for (unsigned candidate = end[i]-1; candidate && depth(i,candidate) >= low; --candidate) {
        if (length(i,candidate,{j,from.other}) > limit) continue;
        bool legal = true;
        for (const auto& side : ring[i]) {
          if (!closed[side.v]) continue;
          if (length(i,candidate,side) > std::max(limit,length(i,end[i],side))) {
            legal = false;
            break;
          }
        }
        if (!legal) continue;
        end[i] = candidate;
        queue.emplace(depth(i,candidate),i);
        ++reductions;
        break;
      }
    }
  }
  if (!world.rank) {
    std::ofstream out("exits.csv");
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out << "wall,max_steps,planned,requested,available,selected\n" << std::setprecision(17);
    for (size_t i = 0; i < n; ++i)
      out << wall.vertex_ids[i] << ',' << plan.end[i] << ',' << end[i] << ',' << frame.t_loc[i] << ','
          << plan.height[i] << ',' << depth(i,end[i]) << '\n';
    std::cout << "TERMINAL offers=" << evaluations << " changes=" << reductions << std::endl;
  }
  return end;
}
