// Diagnostic only. Discovery sees just local owned tetrahedra and the STEP adapter.
  const auto baseline = Measure(0, Mesh(source, true, opts), g, focus);
  for (const std::string mode : {"disk_lower","disk_higher","halo_lower","halo_higher"}) {
    MemoryBudget budget{size_t(19073) << 20, 0, sizeof(Owned::value_type) + 4 * sizeof(void*)};
    auto rows = initial;
    auto geometry = g;
    size_t moved = 0;
    const auto t0 = w.seconds();
    const auto sent = w.bytes_sent;
    auto exchange = [&](std::vector<Id> local) {
      std::vector<std::vector<Id>> bucket(w.size);
      bucket[1-w.rank] = local;
      const auto received = w.exchange(bucket, nullptr, budget.ceiling, budget.OwnedBytes(rows.size()));
      local.insert(local.end(),received.begin(),received.end());
      return local;
    };
    std::vector<Id> triples;
    for(const auto& item:rows) {
      const auto& row=item.second;
      for(unsigned k=0;k<4;++k) {
        if(!row.physical[k].present || !geometry.facets.count(row.physical[k].facet)) continue;
        const auto side = OrientedFace({0,1,2,3},k);
        const auto& v = row.cell.v;
        if(Tri13Pt(geometry.model,fixture_face,v[side[0]].p,v[side[1]].p,v[side[2]].p)<=geometry.Tolerance()) continue;
        for(auto j:side) triples.push_back(v[j].id);
      }
    }
    const auto faces = exchange(triples);
    std::map<SurfaceEdge,unsigned> incidence_bad;
    auto edge=[](Id a, Id b){return SurfaceEdge{std::min(a,b),std::max(a,b)};};
    for(size_t i=0;i<faces.size();i+=3)
      for(unsigned j=0;j<3;++j) ++incidence_bad[edge(faces[i+j],faces[i+(j+1)%3])];
    std::set<Id> wanted;
    auto expand = [&](bool halo) {
      std::set<Id> added;
      for (const auto& item:rows) {
        const auto& v=item.second.cell.v;
        bool hit=false;
        unsigned n=0;
        for(unsigned i=0;i<4;++i) {
          n+=wanted.count(v[i].id);
          if (!halo) for(unsigned j=i+1;j<4;++j) {
            const auto e=edge(v[i].id,v[j].id);
            auto it=incidence_bad.find(e);
            if(it!=incidence_bad.end() && it->second==2 && !geometry.Feature(e)) hit=true;
          }
        }
        if (hit || n>=3) for(auto p:v) added.insert(p.id);
      }
      const auto joined=exchange({added.begin(),added.end()});
      wanted.insert(joined.begin(),joined.end());
    };
    expand(false);
    if(mode.find("halo")==0) expand(true);
    BorderMeeting chosen;
    for (Id id : wanted) chosen.points.push_back({id, 0, 1, false, false});
    auto direction = mode.find("higher")!=std::string::npos ? Direction::Higher : Direction::Lower;
    moved = ShiftBorders(w, rows, chosen, direction, budget).sent;
    // Source is used here for the independent check only.
    std::set<Id> expected;
    for (const auto& [id, r] : source)
      for (const auto& p : r.cell.v)
        if (wanted.count(p.id)) expected.insert(id);
