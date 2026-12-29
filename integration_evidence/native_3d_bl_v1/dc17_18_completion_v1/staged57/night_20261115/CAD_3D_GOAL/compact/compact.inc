size_t PatchRepair::CompactCADWall() {
  const auto& points=mesh_.points_;
  const auto& cells=mesh_.cells_;
  auto column=forecast::load();
  std::map<Id,Slot> slots;
  for (Slot i=0;i<points.size();++i) {
    const auto& row=points[i];
    if (!row.surface || row.removed) continue;
    auto it=column.find(row.node.id);
    if (it==column.end()) continue;
    auto& c=it->second;
    if (row.node.p.x!=c.wall.x || row.node.p.y!=c.wall.y || row.node.p.z!=c.wall.z ||
        !slots.emplace(row.node.id,i).second) throw std::runtime_error("Mismatched column");
    c.skin.tensor=row.tensor;
  }
  if (slots.size()!=column.size()) throw std::runtime_error("Missing surface points");
  const auto get=[&](Id id)->const PointRow& { return points.at(slots.at(id)); };
  std::map<Id,double> shortest;
  std::set<Id> failed;
  size_t initial=0,ia=0,il=0,wide=0,valid_triangles=0,top_fail=0,base_fail=0;
  auto skin=[&](Id id) {return column.at(id).skin.node.p;};
  for (const auto parent:mesh_.PhysicalFaces()) {
    const auto face=mesh_.SurfaceFaceAt(parent);
    if (geometry_.CADFaceForFacet(face.facet)<0) continue;
    const auto& t=face.v;
    const auto a=skin(t[0]),b=skin(t[1]),c=skin(t[2]);
    for (unsigned j=0;j<3;++j) {
      auto& s=column.at(t[j]).area;
      s[0]+=(b.y-a.y)*(c.z-a.z)-(b.z-a.z)*(c.y-a.y);
      s[1]+=(b.z-a.z)*(c.x-a.x)-(b.x-a.x)*(c.z-a.z);
      s[2]+=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
      const auto length=Mesh::TrialLength(get(t[j]),get(t[(j+1)%3]));
      for (Id v : {t[j],t[(j+1)%3]}) {
        auto it=shortest.emplace(v,length).first;
        it->second=std::min(it->second,length);
      }
    }
  }
  for (auto& [id,c]:column) {
    auto n=c.area;
    const double r=std::hypot(n[0],n[1],n[2]);
    if (!(r>0)) throw std::runtime_error("Degenerate forecast");
    for (auto& x:n) x/=r;
    forecast::Constrain(c.skin.tensor,n,std::max(2.*c.last,5.e-4));
  }
  const auto first=[&](const Ids& t) {
    return forecast::first_row({&get(t[2]),&get(t[1]),&get(t[0])},
                              {&column.at(t[2]),&column.at(t[1]),&column.at(t[0])});
  };
  const auto end_load=[&](const Ids& t) {
    double worst=0;
    for (int j=0;j<3;++j) {
      const auto a=t[j], b=t[(j+1)%3];
      worst=std::max(worst,Mesh::TrialLength(column.at(a).skin,column.at(b).skin));
    }
    return worst/SU2Native3D::MaximumMetricEdge;
  };
  for (const auto parent:mesh_.PhysicalFaces()) {
    const auto f=mesh_.SurfaceFaceAt(parent);
    if (geometry_.CADFaceForFacet(f.facet)<0) continue;
    ++initial;
    const bool a=first(f.v)>1, l=end_load(f.v)>1;
    ia+=a; il+=l;
    if (a || l) failed.insert(f.v.begin(),f.v.end());
  }
  std::vector<std::tuple<bool,double,Id>> order;
  for (const auto& [id,s]:shortest)
    if (s<ShortEdge) order.emplace_back(!failed.count(id),s,id);
  std::sort(order.begin(),order.end());
  std::cout << "WALL_SEED panels=" << initial << " first=" << ia << " front=" << il
            << " choices=" << order.size() << " urgent=" << failed.size() << std::endl;
  if (initial!=20902 || ia<1060 || ia>2846) throw std::runtime_error("Wrong first prism inventory");
  ++mesh_.sweep_;
  index_.emplace(mesh_,ContactFreshLimit,&stats_.surface);
  contact_.emplace(ContactContext{*index_,remote_});
  size_t accepted=0, calls=0,max_in=0,max_out=0, eligible=0, loops=0, surface=0, offers=0;
  std::ofstream record("removals.csv");
  record.exceptions(std::ios::badbit|std::ios::failbit);
  record<<"vertex,shortest,initial_risk,old,volume,accepted\n"<<std::setprecision(17);
  for (const auto& [regular,len,id]:order) {
    const Slot center=slots.at(id);
    const auto& p=points[center];
    if (p.removed || !p.surface || p.unresolved || p.border || geometry_.Dimension(id)!=2 ||
        geometry_.FrozenSeamPoint(id)) continue;
    ++eligible;
    const auto star=mesh_.Star(center);
    std::set<Slot> core(star.begin(),star.end());
    if (core.empty() || core.size()>SU2Native3D::MaximumCavityCells) continue;
    CADWallDisk disk;
    int support=-1;
    double tol=0;
    bool ok=true;
    std::map<Id,Point> coords;
    for (auto sc:star) {
      const auto& row=cells[sc];
      for (unsigned k=0;k<4;++k) {
        if (row.neighbors[k]!=Physical || row.vertices[k]==center) continue;
        const auto f=mesh_.SurfaceFaceAt({sc,k});
        const int cad=geometry_.CADFaceForFacet(f.facet);
        if (cad<0 || (support>=0 && (cad!=support || tol!=geometry_.Tolerance(f.facet))) || !disk.Add(f)) {
          ok=false;
          break;
        }
        support=cad;
        tol=geometry_.Tolerance(f.facet);
        for (auto v:f.v) if (v!=id) {
          const auto key=EdgeOf(id,v);
          if (geometry_.Feature(key) || geometry_.FrozenSeamEdge(key) || geometry_.FindTrace(key) ||
              get(v).border || get(v).unresolved) ok=false;
          disk.slots.emplace(v,slots.at(v));
          coords.emplace(v,get(v).node.p);
        }
      }
      if (!ok) break;
    }
    if (!ok || support<0 || disk.old.size()<3 || !disk.Close(true)) continue;
    ++loops;
    const auto predicted=[&](const Ids& t) {
      for (unsigned j=0;j<3;++j) {
        const auto a=t[j],b=t[(j+1)%3];
        const auto key=EdgeOf(a,b);
        if (disk.rim.count(key)) continue;
        const double l=Mesh::TrialLength(get(a),get(b));
        if (l<HandoverMetricEdge || l>LongEdge ||
            (geometry_.Dimension(a)<2 && geometry_.Dimension(b)<2) ||
            geometry_.Feature(key) || geometry_.FrozenSeamEdge(key) || geometry_.FindTrace(key))
          return std::numeric_limits<double>::infinity();
      }
      const double a=first(t), b=end_load(t);
      wide++;
      top_fail+=b>1;
      base_fail+=a>1;
      valid_triangles+=a<=1 && b<=1;
      return std::max(a,b);
    };
    const auto wall=disk.Triangulate(geometry_,support,SurfaceDistanceFactor*tol,coords,&calls,predicted);
    if (wall.empty()) continue;
    ++surface;
    if (wall.size()+2!=disk.old.size()) throw std::runtime_error("Invalid star boundary");
    for (const auto& f:wall)
      for (int j=0;j<3;++j) {
        const auto a=f.v[j],b=f.v[(j+1)%3];
        if (disk.rim.count(EdgeOf(a,b))) continue;
        const Slot v=slots.at(b);
        for (const auto sc:mesh_.Star(slots.at(a))) {
          const auto& row=cells[sc];
          if (std::find(row.vertices.begin(),row.vertices.end(),v)!=row.vertices.end()) core.insert(sc);
        }
      }
    if (core.size()>SU2Native3D::MaximumCavityCells) continue;
    if (offers==PatchAttemptsPerPass) continue;
    ++offers;
    const bool committed=FillCADWall(core,disk.old,wall,max_in,max_out,nullptr,0.,&id);
    record<<id<<','<<len<<','<<!regular<<','<<disk.old.size()<<','<<core.size()<<','<<committed<<'\n';
    if (committed) {
      if (!points[center].removed || geometry_.Find(id)) throw std::runtime_error("Center survived");
      ++accepted;
    }
  }
  record.close();
  size_t final=0,fa=0,fl=0;
  for (const auto parent:mesh_.PhysicalFaces()) {
    const auto f=mesh_.SurfaceFaceAt(parent);
    if (geometry_.CADFaceForFacet(f.facet)<0) continue;
    ++final;
    fa+=first(f.v)>1; fl+=end_load(f.v)>1;
  }
  std::cout<<"WALL_PROPOSALS screened="<<wide<<" first="<<base_fail<<" front="<<top_fail
           <<" compatible="<<valid_triangles<<std::endl;
  std::cout<<"WALL_STARS eligible="<<eligible<<" loops="<<loops<<" surface="<<surface<<" offers="<<offers
           <<" accepted="<<accepted<<" calls="<<calls<<" max_in="<<max_in<<" max_out="<<max_out
           <<" first="<<fa<<" front="<<fl<<" panels="<<final<<std::endl;
  if (fa>ia || fl>il || final+accepted*2!=initial) throw std::runtime_error("Nonmonotone proposal");
  return accepted;
}
