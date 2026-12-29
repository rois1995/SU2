  // Recheck the 97 original intervals after a cold CAD reload, including the native-to-chain map.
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
    for (const auto& pair:state.Surface()) for (unsigned j=0;j<3;j++) {
      const auto& f=pair.second;
      Edge e{f.v[j],f.v[(j+1)%3]};
      std::sort(e.begin(),e.end());
      const auto it=active.find(e);
      if (it!=active.end()) it->second.push_back(f.facet);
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
