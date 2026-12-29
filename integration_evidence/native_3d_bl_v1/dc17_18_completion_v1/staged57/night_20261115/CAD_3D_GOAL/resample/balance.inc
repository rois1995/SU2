size_t PatchRepair::BalanceCADWall() {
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
  std::set<Id> failed;
  size_t initial=0,ia=0,il=0;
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
  if (initial!=20902 || slots.size()!=10570) throw std::runtime_error("Mismatched wall");
  std::cout << "WALL_SEED panels=" << initial << " first=" << ia << " front=" << il
            << " urgent=" << failed.size() << std::endl;
  ++mesh_.sweep_;
  index_.emplace(mesh_,ContactFreshLimit,&stats_.surface);
  contact_.emplace(ContactContext{*index_,remote_});
  std::ofstream record("drops.csv");
  record.exceptions(std::ios::badbit|std::ios::failbit);
  record<<"id,panels,old_score,new_score,first_before,first_after,long_before,long_after,in,out\n"
        <<std::setprecision(17);
  size_t fixed=0,triangulated=0,eligible=0,removed=0,calls=0,fills=0;
  size_t remain_first=ia,remain_front=il;
  for (const Id id:failed) {
    const Slot center=slots.at(id);
    const auto& old=points.at(center);
    std::vector<Slot> star;
    if (old.removed || old.node.id!=id || !old.surface) throw std::logic_error("Lost star");
    if (old.border || old.unresolved || geometry_.FrozenSeamPoint(id) || geometry_.Dimension(id)!=2 ||
        !CollectStars({center},PatchMaximumCells,star) || star.empty()) {
      ++fixed;
      continue;
    }
    std::sort(star.begin(),star.end());
    CADWallDisk disk;
    int support=-1;
    double tol=0, prior=0;
    bool ok=true;
    std::map<Id,Point> coords;
    size_t fb=0,lb=0;
    for (Slot sc:star) {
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
          if (geometry_.Feature(key) || geometry_.FrozenSeamEdge(key) || geometry_.FindTrace(key)) ok=false;
          disk.slots.emplace(v,slots.at(v));
          coords.emplace(v,get(v).node.p);
        }
        if (!ok) break;
        const double a=first(f.v), b=end_load(f.v);
        prior=std::max({prior,a,b});
        fb+=a>1;
        lb+=b>1;
      }
      if (!ok) break;
    }
    if (!ok || prior<=1 || !disk.Close(true)) continue;
    ++eligible;
    const auto score=[&](const Ids& t) {
      return std::max(first(t),end_load(t));
    };
    const auto wall=disk.Triangulate(geometry_,support,SurfaceDistanceFactor*tol,coords,&calls,score);
    if (wall.empty()) continue;
    if (wall.size()+2!=disk.old.size()) throw std::logic_error("Broken fan");
    ++triangulated;
    size_t fa=0,la=0;
    double after=0;
    std::set<Slot> core(star.begin(),star.end());
    for (const auto& face:wall) {
      fa+=first(face.v)>1;
      la+=end_load(face.v)>1;
      after=std::max(after,score(face.v));
      for (unsigned i=0;i<3;++i) {
        const auto e=EdgeOf(face.v[i],face.v[(i+1)%3]);
        if (disk.rim.count(e)) continue;
        if (geometry_.Feature(e) || geometry_.FrozenSeamEdge(e) || geometry_.FindTrace(e)) ok=false;
        for (Slot sc:mesh_.Star(slots.at(e[0]))) {
          const auto& row=cells[sc];
          if (row.live && std::find(row.vertices.begin(),row.vertices.end(),slots.at(e[1]))!=row.vertices.end())
            core.insert(sc);
        }
      }
    }
    if (!ok || fa>fb || la>lb || !(after<prior) || core.size()>SU2Native3D::MaximumCavityCells) continue;
    ++fills;
    size_t before_cells=0,after_cells=0;
    if (!FillCADWall(core,disk.old,wall,before_cells,after_cells,nullptr,0.,center)) continue;
    if (geometry_.Find(id) || !points[center].removed) throw std::logic_error("Surviving centre");
    ++removed;
    slots.erase(id);
    column.erase(id);
    remain_first-=fb-fa;
    remain_front-=lb-la;
    record<<id<<','<<disk.old.size()<<','<<prior<<','<<after<<','<<fb<<','<<fa<<','<<lb<<','<<la
          <<','<<before_cells<<','<<after_cells<<'\n';
  }
  record.close();
  size_t fa=0,fl=0,final=0;
  for (const auto parent:mesh_.PhysicalFaces()) {
    const auto f=mesh_.SurfaceFaceAt(parent);
    if (geometry_.CADFaceForFacet(f.facet)<0) continue;
    ++final;
    fa+=first(f.v)>1;
    fl+=end_load(f.v)>1;
  }
  std::cout<<"WALL_STEP fixed="<<fixed<<" eligible="<<eligible<<" triangulated="<<triangulated
           <<" fills="<<fills<<" removed="<<removed<<" calls="<<calls<<" first="<<fa
           <<" front="<<fl<<" panels="<<final<<std::endl;
  if (final+2*removed!=initial || fa!=remain_first || fl!=remain_front) throw std::logic_error("Bad sweep");
  return removed;
}
