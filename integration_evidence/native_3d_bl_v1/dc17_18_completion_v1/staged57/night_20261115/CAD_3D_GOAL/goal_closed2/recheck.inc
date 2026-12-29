  // Recheck the 97 original intervals on a fresh promotion, including the native-to-chain map.
  {
    const auto& state = *pending.original->Parameters();
    const auto& owners = state.CADAttachment()->facet_to_cad_face;
    std::ifstream input("recovered.csv");
    std::string line;
    std::getline(input, line);
    if (line != "a,b,f,g,edge,t0,t1,t,dx,dy,dz,trace,split") throw std::runtime_error("Curve table schema");
    std::map<Edge,std::vector<Id>> active;
    while (std::getline(input,line)) {
      std::replace(line.begin(),line.end(),',',' ');
      std::istringstream row(line);
      Edge e{};
      if (!(row >> e[0] >> e[1]) || !active.emplace(e,std::vector<Id>{}).second)
        throw std::runtime_error("Duplicate recovery");
    }
    if (!input.eof() || active.size()!=97) throw std::runtime_error("Lost original traces");
    active.emplace(Edge{600,601},std::vector<Id>{});
    for (const auto& pair:state.Surface()) for (unsigned j=0;j<3;j++) {
      const auto& f=pair.second;
      Edge e{f.v[j],f.v[(j+1)%3]};
      std::sort(e.begin(),e.end());
      const auto it=active.find(e);
      if (it!=active.end()) it->second.push_back(f.facet);
    }
    {
    const Edge joint{600,601};
    const auto& range_faces = active.at(joint);
    const auto& a = *state.Find(joint[0]);
    const auto& b = *state.Find(joint[1]);
    if (range_faces.size()!=2 || !state.Coverage().traces.count(joint) || !state.Mobility().features.count(joint))
      throw std::runtime_error("Missing trim crossing on the reference");
    const auto& model = *state.CADAttachment()->model;
    const auto propose = [&](const auto& x, const auto& y) {
      const auto& p = x.node.p;
      const auto& q = y.node.p;
      auto cut = SU2NativeCAD::ProjectCurveSplit(state, x, y, range_faces[0], range_faces[1],
                                                {UINT64_MAX, {.5*(p.x+q.x), .5*(p.y+q.y), .5*(p.z+q.z)}});
      if (!cut.interval || !cut.point || !SU2NativeGeometry::IsCADBinding(cut.point->binding))
        throw std::runtime_error("Trim proposal lacks a supported point");
      return *cut.point;
    };
    const auto corner = propose(a,b);
    const auto reverse = propose(b,a);
    Point xyz{};
    if (corner.binding.dimension!=0 || reverse.binding.dimension!=0 ||
        corner.binding.feature!=reverse.binding.feature || !model.EvaluateVertex(int(corner.binding.feature),xyz) ||
        std::hypot(xyz.x-890.437147395,xyz.y-44.5658870419,xyz.z-107.571018853) > 1e-6 ||
        corner.node.p.x!=xyz.x || corner.node.p.y!=xyz.y || corner.node.p.z!=xyz.z)
      throw std::runtime_error("Wrong trim vertex");
    const auto left = propose(a,corner);
    const auto right = propose(corner,b);
    if (left.binding.dimension!=1 || left.binding.feature!=69 || right.binding.dimension!=1 || right.binding.feature!=70)
      throw std::runtime_error("Lost native curve after the crossing");
    auto altered = std::make_shared<SU2NativeCAD::CADReferenceAttachment>(*state.CADAttachment());
    const auto& check = active.at(Edge{676,677});
    altered->facet_to_cad_face.at(check[0]) = owners.at(check[1]);
    bool rejected = false;
    try {
      state.WithCADAttachment(altered);
    } catch (const std::invalid_argument&) {
      rejected = true;
    }
    if (!rejected) throw std::runtime_error("Corrupted support accepted");
    if (SU2_MPI::GetRank()==0)
      std::cout << "CREASEREF additions=" << active.size() << " features=" << state.Mobility().features.size()
                << " traces=" << state.Coverage().traces.size() << " vertex=" << corner.binding.feature
                << " children=" << left.binding.feature << ',' << right.binding.feature << " reject=1" << std::endl;
    active.erase(joint);
    }
    std::ofstream out("curvecheck-"+std::to_string(SU2_MPI::GetRank())+".csv");
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out << std::setprecision(17) << "a,b,f,g,edge,t0,t1,t,dx,dy,dz,trace,split,segments,member,u\n";
    for (const auto& pair:active) {
      const auto& e=pair.first;
      const auto& parents=pair.second;
      if (parents.size()!=2 || !state.Coverage().traces.count(e) || !state.Mobility().features.count(e))
        throw std::runtime_error("Recovered curve lost incident traces");
      const auto& a=*state.Find(e[0]);
      const auto& b=*state.Find(e[1]);
      const Point mid{.5*(a.node.p.x+b.node.p.x),.5*(a.node.p.y+b.node.p.y),.5*(a.node.p.z+b.node.p.z)};
      const auto cut=SU2NativeCAD::ProjectCurveSplit(state,a,b,parents[0],parents[1],{0,mid});
      if (!cut.interval || !cut.interval->is_cad || !cut.point)
        throw std::runtime_error("Missing projection on reopened CAD interval "+std::to_string(e[0]));
      const auto& r=*cut.interval;
      const auto& binding=cut.point->binding;
      const auto& model=*state.CADAttachment()->model;
      const auto p=cut.point->node.p;
      Point q{},tangent{};
      if (binding.dimension!=1 || !SU2NativeGeometry::IsCADBinding(binding) ||
          !model.EvaluateEdge(int(binding.feature),binding.u,q,tangent) ||
          std::hypot(q.x-p.x,q.y-p.y,q.z-p.z)>state.GeometryTolerance())
        throw std::runtime_error("Invalid reopened curve point");
      std::vector<SU2NativeCAD::CADCurveChainSegment> chain;
      const auto range=state.ResolveCADCurveInterval(a,b,parents[0],parents[1],nullptr,nullptr,nullptr,&chain);
      if (!range || range->edge!=r.edge || range->first!=r.first || range->last!=r.last)
        throw std::runtime_error("Inconsistent curve interval");
      double parameter=binding.u;
      if (!chain.empty()) {
        auto part=std::find_if(chain.begin(),chain.end(),[&](const auto& seg){return Id(seg.edge_id)==binding.feature;});
        if (part==chain.end() || binding.u<part->t_lo || binding.u>part->t_hi)
          throw std::runtime_error("Point outside chain member");
        const auto f=(binding.u-part->t_lo)/(part->t_hi-part->t_lo);
        parameter=double(part-chain.begin())+(part->dir>0?f:1.-f);
      } else if (binding.feature!=r.edge) throw std::runtime_error("Wrong single edge");
      if (!(std::min(r.first,r.last)<parameter && parameter<std::max(r.first,r.last)))
        throw std::runtime_error("Point outside oriented interval");
      out << e[0] << ',' << e[1] << ',' << owners.at(parents[0]) << ',' << owners.at(parents[1]) << ','
          << r.edge << ',' << r.first << ',' << r.last << ',' << parameter << ','
          << p.x-mid.x << ',' << p.y-mid.y << ',' << p.z-mid.z << ",1,1," << chain.size() << ','
          << binding.feature << ',' << binding.u << '\n';
    }
    out.close();
  }
  {
    SU2NativeGeometry::AtlasBudget test;
    test.maximum_bytes = ceiling;
    test.caller_bytes = held;
    test.maximum_integer_bits = SU2NativeLocal3D::SurfaceAtlasIntegerBits();
    test.maximum_work = SU2NativeGeometry::MappedFacetReference::ClearanceWork;
    SU2NativeLocal3D::StateSurfaceGeometry local(pending.original, std::move(test));
    const auto& state = *pending.original->Parameters();
    const auto check_rim = [&](Edge ids, int face, bool exceeds) {
      auto a = state.Find(ids[0])->node.p;
      auto b = state.Find(ids[1])->node.p;
      const Point mid{.5*(a.x+b.x),.5*(a.y+b.y),.5*(a.z+b.z)};
      for (const auto* panel : state.IncidentFaces(ids)) {
        if (!panel || local.CADFaceForFacet(panel->facet) != face) continue;
        const auto quick = local.CADWallDistance(panel->facet,mid,nullptr);
        const auto samples = local.Samples(*panel);
        for (size_t j=0;j<3;++j) {
          const auto third = panel->v[(j+2)%3];
          if (third==ids[0] || third==ids[1]) continue;
          const double observed = samples.distances[j+1];
          const double limit = local.Limit(*panel);
          if (!std::isfinite(observed) || !std::isfinite(quick) || (observed>limit)!=exceeds ||
              (quick>limit)!=exceeds || (!exceeds && std::max(observed,quick)>.000051))
            throw std::runtime_error("Wrong distance request on a trimmed STEP support");
          return;
        }
      }
      throw std::runtime_error("Missing primary STEP support in distance control");
    };
    check_rim({25790,25791},30,false);
    check_rim({25790,25791},29,false);
    check_rim({5604,5605},25,true);
    check_rim({5764,5765},20,true);
    std::cout << "RIM_DISTANCE checks=4" << std::endl;
  }
