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
    using SU2Native3D::SurfaceFace;
    using SU2NativeGeometry::EdgeTrace;
    SU2NativeGeometry::AtlasBudget verify;
    verify.maximum_bytes = ceiling;
    verify.caller_bytes = held;
    verify.maximum_integer_bits = SU2NativeLocal3D::SurfaceAtlasIntegerBits();
    // Same wall and surface reservation as the original eight-edge trial in 689881.
    verify.maximum_work = 65ull * 1224216 * SU2NativeGeometry::MappedFacetReference::ClearanceWork;
    SU2NativeLocal3D::StateSurfaceGeometry local(pending.original, verify);
    const auto& state = *pending.original->Parameters();
    const auto& owners = state.CADAttachment()->facet_to_cad_face;
    size_t parents_ok = 0, children_ok = 0, remapped = 0, blocked = 0;
    Id fresh = 219474;
    std::optional<SU2Native3D::BoundaryPoint> other;
    for (const auto& query : std::vector<std::array<Id,4>>{
           {600,601,0,63},{5601,5602,1,113},{5622,5623,0,97},{5646,5647,0,96},
           {5755,5756,0,93},{5779,5780,0,92},{8233,9675,1,137},{25533,42443,1,139}}) {
      const auto [i,j,dim,feature] = query;
      const auto sides = state.IncidentFaces({i,j});
      if (!sides[0] || !sides[1]) throw std::runtime_error("Missing trim parents");
      const auto& a = *state.Find(i);
      const auto& b = *state.Find(j);
      auto cut = local.Place({a.node,b.node},{*sides[0],*sides[1]},fresh++);
      const auto mid = cut.point;
      if (!cut.Accepted() || mid.binding.dimension!=dim || mid.binding.feature!=feature ||
          !SU2NativeGeometry::IsCADBinding(mid.binding) || cut.children.size()!=2) {
        std::cout << "TRACE_PARENT_FAILED " << i << " " << j << " " << int(cut.refusal) << " " << cut.reason << std::endl;
        continue;
      }
      ++parents_ok;
      if (i == 600) other = mid;
      const auto retained = cut.children;
      local.Accept(std::move(cut));
      for (Id end : Edge{i,j}) {
        const auto& outer = *state.Find(end);
        const Edge parent{end,mid.node.id};
        std::array<SurfaceFace,2> pair{*sides[0],*sides[1]};
        for (auto& f : pair) std::replace(f.v.begin(),f.v.end(),end == i ? j : i,mid.node.id);
        const auto child = local.Place({outer.node,mid.node},pair,fresh++);
        if (!child.Accepted() || child.children.size()!=2 || !SU2NativeGeometry::IsCADBinding(child.point.binding)) {
          std::cout << "TRACE_CHILD_FAILED " << end << " " << mid.node.id << " " << int(child.refusal)
                    << " " << child.reason << std::endl;
          continue;
        }
        const auto& p = child.point;
        std::map<Edge,EdgeTrace> inherited;
        std::string reason;
        if (!SU2NativeGeometry::SplitCADFeatureTrace(state.Geometry(),state.Mobility(),retained.at(parent),parent,
                                                     p.node.id,p.node.p,inherited,verify,reason))
          throw std::runtime_error("Raw CAD split failed. " + reason);
        for (const auto& [key,trace] : child.children) {
          const auto& former = inherited.at(key);
          if (!state.Geometry().EqualTraces(former,trace,verify,reason)) throw std::runtime_error("Changed trace. " + reason);
          const auto before = former.pieces.at(0).facet;
          const auto after = trace.pieces.at(0).facet;
          if (before!=after) ++remapped;
          if (end == 5622) {
            if (owners.at(before)!=24 || owners.at(after)!=17 || p.binding.dimension!=1 || p.binding.feature!=113)
              throw std::runtime_error("Changed chart on the wrong side of STEP vertex 97");
            auto damaged = other.value();
            damaged.node.id = p.node.id;
            SU2Native3D::BoundaryPoints points{{end,outer},{mid.node.id,mid},{p.node.id,damaged}};
            auto bad = trace;
            try {
              state.BindCADTraceEnds(key,bad,points,verify);
            } catch (const std::invalid_argument&) {
              ++blocked;
            }
          }
        }
        ++children_ok;
      }
    }
    std::cout << "TRACE_SUPPORT parents=" << parents_ok << " children=" << children_ok
              << " changed=" << remapped << " rejected=" << blocked << std::endl;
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
