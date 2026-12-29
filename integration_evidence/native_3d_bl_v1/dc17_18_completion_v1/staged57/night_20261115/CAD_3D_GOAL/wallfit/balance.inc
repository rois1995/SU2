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
  balance::check();
  std::cout << "WALL_SEED panels=" << initial << " first=" << ia << " front=" << il
            << " urgent=" << failed.size() << std::endl;
  if (initial!=20902 || ia!=1060 || il!=1042 || failed.size()!=1995)
    throw std::runtime_error("Mismatched control forecast");
  ++mesh_.sweep_;
  index_.emplace(mesh_,ContactFreshLimit,&stats_.surface);
  contact_.emplace(ContactContext{*index_,remote_});
  std::array<size_t,PatchRefusalCount> result{};
  size_t fixed=0, eligible=0, moved=0, calls=0, evaluations=0, saturated=0, stationary=0;
  double saved=0, largest=0;
  std::ofstream record("moves.csv");
  record.exceptions(std::ios::badbit|std::ios::failbit);
  record<<"old,new,step,distance,cost,trial,first_before,first_after,long_before,long_after,shape_before,shape_after\n"
        <<std::setprecision(17);
  for (const Id id:failed) {
    const Slot center=slots.at(id);
    const auto old=points.at(center);
    std::vector<Slot> star;
    if (old.removed || old.node.id!=id || !old.surface) throw std::logic_error("Lost star");
    if (old.border || old.unresolved || geometry_.FrozenSeamPoint(id) || geometry_.Dimension(id)!=2 ||
        !CollectStars({center},PatchMaximumCells,star) || star.empty()) {
      ++fixed;
      continue;
    }
    std::sort(star.begin(),star.end());
    int support=-1;
    double tol=0;
    bool ok=true;
    std::vector<Ids> panels;
    std::vector<balance::Element> model;
    for (auto sc:star) {
      const auto& row=cells[sc];
      for (unsigned k=0;k<4;++k) {
        if (row.neighbors[k]!=Physical || row.vertices[k]==center) continue;
        const auto f=mesh_.SurfaceFaceAt({sc,k});
        const int cad=geometry_.CADFaceForFacet(f.facet);
        if (cad<0 || (support>=0 && (cad!=support || tol!=geometry_.Tolerance(f.facet)))) {
          ok=false;
          break;
        }
        support=cad;
        tol=geometry_.Tolerance(f.facet);
        Ids ids=f.v;
        const auto at=std::find(ids.begin(),ids.end(),id);
        if (at==ids.end()) throw std::logic_error("Incomplete surface ring");
        std::rotate(ids.begin(),at,ids.end());
        for (auto v:{ids[1],ids[2]}) {
          const auto key=EdgeOf(id,v);
          if (geometry_.Feature(key) || geometry_.FrozenSeamEdge(key) || geometry_.FindTrace(key)) ok=false;
        }
        if (!ok) break;
        panels.push_back(ids);
        model.emplace_back(old,get(ids[1]),get(ids[2]));
        model.emplace_back(column.at(id).skin,column.at(ids[1]).skin,column.at(ids[2]).skin);
      }
      if (!ok) break;
    }
    Point foot{},normal{};
    double u=0,v=0,d=0;
    bool inside=false;
    if (!ok || panels.size()<3 || !geometry_.CADProjectOnFace(old.node.p,support,foot,u,v,d,&normal,inside) ||
        !inside || d>tol) {
      ++fixed;
      continue;
    }
    ++eligible;
    const auto tangent=balance::frame(normal);
    balance::System system;
    for (const auto& e:model) e.add(system,tangent);
    size_t work=1;
    const auto change=balance::optimize(model,tangent,system,work);
    evaluations+=work;
    saturated+=work==PatchOptimizerWork;
    if (!(balance::dot(change,change)>0.)) { ++stationary; continue; }
    const std::vector<int> chart{support};
    const auto move=[&](double step) -> PatchRefusal {
      const auto query=balance::translate(old.node.p,balance::combine(step,change,0.,{}));
      Point target{};
      if (!geometry_.CADProjectOnFace(query,support,target,u,v,d,nullptr,inside) || !inside)
        return PatchRefusal::NoGeometry;
      const auto delta=balance::diff(target,old.node.p);
      balance::System trial;
      for (const auto& e:model) e.add(trial,tangent,delta);
      if (!(trial.cost<system.cost)) return PatchRefusal::NoGain;
      Attempt patch;
      patch.region=star;
      patch.kind=Attempt::Kind::Move;
      const auto scope=geometry_.OpenPatchScope(LiveBytes());
      Transaction transaction(mesh_,geometry_);
      const auto copied=Copy(patch);
      if (copied!=PatchRefusal::None) return copied;
      patch.report.relabel[id]=PatchTemporaryIds;
      BoundaryPoint bp{};
      bp.node={PatchTemporaryIds,target};
      bp.binding={Id(support),SU2NativeGeometry::kCADBindingVersion,2,u,v};
      patch.proposal.cells=patch.input.cells;
      patch.proposal.surface=patch.input.surface;
      patch.proposal.parameters=patch.input.parameters;
      patch.proposal.parameters.erase(id);
      patch.proposal.parameters.emplace(bp.node.id,bp);
      for (auto& row:patch.proposal.cells) for (auto& a:row.v) if (a.id==id) a=bp.node;
      for (auto& f:patch.proposal.surface) for (auto& a:f.v) if (a==id) a=bp.node.id;
      auto why=Relabel(patch);
      if (why!=PatchRefusal::None) return why;
      why=Interface(patch);
      if (why!=PatchRefusal::None) return why;
      transaction.OpenPoints();
      StageSurfaceCells(patch,transaction);
      why=Screen(patch);
      if (why!=PatchRefusal::None) return why;
      if (patch.publish.size()!=1) throw std::logic_error("Unexpected number of moved points");
      const auto& projection=patch.publish.front();
      const Id next=projection.node.id;
      const auto& children=patch.fresh.front();
      const auto staged=std::find_if(children.begin(),children.end(),[&](Slot i){return points[i].node.id==next;});
      if (staged==children.end()) throw std::logic_error("No carrier cell");
      const auto replacement=*staged;
      size_t bad=0,new_bad=0;
      double prior=BadMargin,after=BadMargin;
      for (auto sc:star) {
        const double q=mesh_.Margin(cells[sc].vertices);
        bad+=q<BadMargin;
        prior=std::min(prior,q);
      }
      for (const auto& child:patch.fresh) {
        const double q=mesh_.Margin(child);
        new_bad+=q<BadMargin;
        after=std::min(after,q);
      }
      if (new_bad>bad || after<prior) return PatchRefusal::WorseBad;
      auto updated=column.at(id);
      updated.wall=target;
      updated.mid=balance::translate(updated.mid,delta);
      updated.first=balance::translate(updated.first,delta);
      updated.skin.node.p=balance::translate(updated.skin.node.p,delta);
      updated.skin.tensor=points[replacement].tensor;
      const auto n=balance::unit(updated.area);
      forecast::Constrain(updated.skin.tensor,n,std::max(2.*updated.last,5.e-4));
      size_t first0=0,first1=0,long0=0,long1=0;
      for (const auto& t:panels) {
        first0+=first(t)>1;
        long0+=end_load(t)>1;
        first1+=forecast::first_row({&get(t[2]),&get(t[1]),&points[replacement]},
                                    {&column.at(t[2]),&column.at(t[1]),&updated})>1;
        const auto& r=column.at(t[1]).skin;
        const auto& s=column.at(t[2]).skin;
        long1+=std::max({Mesh::TrialLength(updated.skin,r),Mesh::TrialLength(r,s),
                         Mesh::TrialLength(s,updated.skin)})>SU2Native3D::MaximumMetricEdge;
      }
      if (first1>first0 || long1>long0) return PatchRefusal::NoChange;
      for (const auto& t:panels) {
        const auto b=get(t[1]).node.p,c=get(t[2]).node.p;
        Point outward{};
        if (!CADUnitNormal(target,b,c,outward)) return PatchRefusal::Geometry;
        bool valid=false;
        const auto lim=SurfaceDistanceFactor*tol;
        const auto error=CADTriDefect(geometry_,support,target,b,c,valid,&calls,lim,&chart,&outward);
        if (!valid || !(error<=lim)) return PatchRefusal::Geometry;
      }
      transaction.OpenTrial(1);
      if (!CandidateCall([&]{
        SurfacePlacement placement;
        placement.point=projection;
        geometry_.Accept(std::move(placement));
      })) return PatchRefusal::SubError;
      for (const auto& face:patch.final_faces)
        if (!geometry_.OnEntityFace({face.ids,face.binding.facet})) return PatchRefusal::Geometry;
      Install(patch,transaction);
      if (geometry_.Find(id) || !geometry_.Find(next) || points[replacement].node.id!=next)
        throw std::logic_error("Stale binding after movement");
      slots.erase(id);
      column.erase(id);
      slots.emplace(next,replacement);
      column.emplace(next,updated);
      const auto length=std::sqrt(balance::dot(delta,delta));
      largest=std::max(largest,length);
      saved+=system.cost-trial.cost;
      record<<id<<','<<next<<','<<step<<','<<length<<','<<system.cost<<','<<trial.cost<<','
            <<first0<<','<<first1<<','<<long0<<','<<long1<<','<<bad<<','<<new_bad<<'\n';
      return PatchRefusal::None;
    };
    for (double step:SurfaceMoveSteps) {
      const auto code=move(step);
      ++result.at(static_cast<size_t>(code));
      if (code==PatchRefusal::None) { ++moved; break; }
    }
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
  std::cout<<"WALL_OPTIMIZER evaluations="<<evaluations<<" saturation="<<saturated<<" stationary="<<stationary<<std::endl;
  std::cout<<"WALL_STEP fixed="<<fixed<<" eligible="<<eligible<<" moved="<<moved<<" max="<<largest
           <<" reduction="<<saved<<" calls="<<calls<<" first="<<fa<<" front="<<fl<<" panels="<<final<<std::endl;
  for (size_t i=0;i<result.size();++i)
    if (result[i]) std::cout<<"WALL_OUTCOME code="<<i<<" trials="<<result[i]<<std::endl;
  if (final!=initial || fa>ia || fl>il || moved!=result[0]) throw std::logic_error("Bad sweep");
  return moved;
}
