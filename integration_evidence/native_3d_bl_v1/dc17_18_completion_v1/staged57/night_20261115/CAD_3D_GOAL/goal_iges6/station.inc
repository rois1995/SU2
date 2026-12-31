// Use coordinates from the final incident cells, independent of the growth loop's depth accumulator.
struct March {
  std::vector<std::array<double,49>> sums;
  std::vector<uint64_t> marks;
  std::unordered_set<Id> rays;
  struct Error {
    double absolute = 0., relative = 0., scale = 0.;
    Id worst = 0;
    uint32_t v = 0, k = 0;
  };
  std::array<Error,2> errors{};

  void Init(size_t n, const std::vector<BLWallSpec>& specs) {
    marks.assign(n,0);
    rays.clear();
    errors = {};
    sums.resize(specs.size());
    for (size_t s = 0; s < specs.size(); ++s) {
      const long double g = specs[s].growth;
      if (!(g >= 1.)) throw std::logic_error("Invalid BL growth in station audit");
      for (unsigned k = 0; k < sums[s].size(); ++k)
        sums[s][k] = g == 1. ? k : std::expm1(k*std::log(g))/(g-1.);
    }
  }

  void See(const WallSurfaceMesh& wall, const BLWallFrame& frame, const BLExtrusionResult& result,
           uint32_t v, const Node& n) {
    if (n.id <= study::first) return;
    const unsigned k = study::level.at(n.id-study::first);
    if (!k || k > result.vertex_layers.at(v) || k > 48) throw std::logic_error("BL line depth");
    const unsigned release = result.released.empty() ? 0 : result.released.at(v);
    const bool fan = release && k >= release;
    const uint64_t bit = uint64_t{1} << (k-1);
    if (fan ? !rays.insert(n.id).second : (marks[v] & bit) != 0) return;
    marks[v] |= bit;
    const double h0 = frame.h0_loc.at(v), m = frame.miter_scale.at(v);
    const auto& sum = sums.at(frame.vertex_spec.at(v));
    const auto depth = [&](unsigned i) { return std::min(frame.t_loc.at(v), h0*sum[i]); };
    const auto offset = [&](unsigned i) {
      const double first = depth(1);
      return first*m + (depth(i)-first)*std::min(m,2.85);
    };
    Vec3 axis = frame.growth_dir.at(v);
    Point origin = wall.coords.at(v);
    double target = offset(k);
    if (fan) {
      origin = Add(origin, Scale(axis,offset(release-1)));
      target = depth(k)-depth(release-1);
      axis = study::rays.at(n.id).axis;
    }
    const double step = depth(k)-depth(k-1);
    const double diff = std::abs(Dot(Sub(n.p, origin),axis) - target);
    const double scale = (Norm(Sub(n.p,Point{}))+Norm(Sub(origin,Point{}))+target) *
                         (k+1)*std::numeric_limits<double>::epsilon();
    if (!(step > 0. && scale > 0. && diff >= 0.)) throw std::logic_error("BL step reconstruction");
    auto& e = errors[fan];
    e.absolute = std::max(e.absolute,diff);
    e.relative = std::max(e.relative,diff/step);
    if (diff/scale > e.scale) {
      e.scale = diff/scale;
      e.worst = n.id;
      e.v = v;
      e.k = k;
    }
  }

  void Report(World& world, const BLWallFrame& frame, const BLExtrusionResult& x, bool final) const {
    const auto all = CPassiveComm::Allgatherv(marks,nullptr,world.comm);
    std::vector<Id> own(rays.begin(),rays.end());
    auto ids = CPassiveComm::Allgatherv(own,nullptr,world.comm);
    std::sort(ids.begin(),ids.end());
    ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
    std::vector<Error> local(errors.begin(),errors.end());
    const auto peaks = CPassiveComm::Allgatherv(local,nullptr,world.comm);
    if (world.rank) return;
    size_t normal = 0, opened = x.extra_sites, missing = 0, capped = 0;
    double ratio = 1.;
    if (all.size() != marks.size()*world.size) throw std::logic_error("Station ownership");
    for (size_t i = 0; i < marks.size(); ++i) {
      const unsigned k = x.vertex_layers[i];
      const unsigned cut = x.released.empty() ? 0 : x.released[i];
      const unsigned plain = cut ? cut-1 : k;
      normal += plain;
      opened += k-plain;
      if (frame.miter_scale[i] > 2.85 && plain > 1) {
        capped += plain-1;
        ratio = std::min(ratio,2.85/frame.miter_scale[i]);
      }
      uint64_t bits = 0;
      for (size_t j = i; j < all.size(); j += marks.size()) bits |= all[j];
      missing += bits != (uint64_t{1} << k)-1;
    }
    bool ok = !missing && ids.size() == opened && ids.size() == study::rays.size();
    std::ostringstream line;
    line.precision(12);
    line << "BL_PROGRESSION stage=" << study::tag << " final=" << final << " regular=" << normal << " capped=" << capped << " min_scale=" << ratio
         << " fan=" << ids.size() << " required=" << opened << " missing=" << missing;
    for (unsigned f : {0u,1u}) {
      Error worst;
      double a = 0., r = 0.;
      for (size_t i = f; i < peaks.size(); i += 2) {
        const auto& e = peaks[i];
        if (e.scale > worst.scale) worst = e;
        a = std::max(a,e.absolute);
        r = std::max(r,e.relative);
      }
      line << " abs" << f << "=" << a << " step" << f << "=" << r << " eps" << f << "=" << worst.scale
           << " worst" << f << "=" << worst.worst << "," << worst.v << "," << worst.k;
      ok &= worst.scale <= 128.;
    }
    std::cout << line.str() << " ok=" << ok << std::endl;
  }
};
