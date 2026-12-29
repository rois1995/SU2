namespace SU2NativeLocal3D {
void CheckCuts(World& world, const SU2Native3D::BoundaryParameterState& original,
               const SU2Native3D::BoundaryParameterState& current, StateSurfaceGeometry& geometry) {
  const auto& attachment = *current.CADAttachment();
  const auto& model = *attachment.model;
  struct Segment { SurfaceEdge ids; std::array<SurfaceFace,2> faces; size_t depth; };
  std::ofstream out("chain-"+std::to_string(world.rank)+".csv");
  out << "i,j,a,b,depth,inserted,mid,side,facet,face,hausd,limit,len,move,projection,trim,sample,largest,da,db\n";
  out << std::setprecision(17);
  int offset=0;
  auto distance=[](Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);};
  for (const auto& entry : original.Coverage().traces) {
    const auto initial=entry.first;
    if (!original.FrozenSeamEdge(initial) || offset++%world.size!=world.rank) continue;
    const auto faces=original.IncidentFaces(initial);
    const auto& owners=attachment.facet_to_cad_face;
    if (!owners.count(faces[0]->facet) || !owners.count(faces[1]->facet)) continue;
    std::vector<Segment> todo{{initial,{*faces[0],*faces[1]},0}};
    std::set<SurfaceEdge> seen;
    while (!todo.empty()) {
      auto seg=todo.back();
      todo.pop_back();
      auto ids=seg.ids;
      if (!seen.insert(ids).second) throw std::runtime_error("Repeated interval");
      const auto* a=current.Find(ids[0]);
      const auto* b=current.Find(ids[1]);
      if (!a || !b) throw std::runtime_error("Missing frozen endpoint");
      const Point p=a->node.p, q=b->node.p, mid{.5*(p.x+q.x),.5*(p.y+q.y),.5*(p.z+q.z)};
      auto candidate=SU2NativeCAD::ProjectCurveSplit(current,*a,*b,seg.faces[0].facet,seg.faces[1].facet,{0,mid});
      const bool leaf=current.Coverage().traces.count(ids);
      const auto* actual=candidate.point && !leaf ? current.Find(candidate.point->node.p) : nullptr;
      const double move=candidate.point ? distance(mid,candidate.point->node.p) : -1.;
      for (size_t side=0;side<2;++side) {
        const auto& face=seg.faces[side];
        const int support=owners.at(face.facet);
        if (support<0) continue;
        const double len=distance(p,q), tol=geometry.Tolerance(face.facet);
        const auto projected=model.ProjectOnSpecificFace(mid,support,false,false);
        const double surface=projected.valid&&projected.in_trim ? projected.distance : -1.;
        const auto trim=[&](Point point) {return model.TrimDistance(point,support,len+tol,nullptr);};
        double sampled=-1, largest=-1;
        if (std::all_of(face.v.begin(),face.v.end(),[&](Id id){return current.Find(id)!=nullptr;})) {
          const auto samples=geometry.Samples(face);
          largest=*std::max_element(samples.distances.begin(),samples.distances.end());
          for (int k=0;k<3;++k) if (face.v[(k+2)%3]!=ids[0] && face.v[(k+2)%3]!=ids[1])
            sampled=samples.distances[k+1];
        }
        out<<initial[0]<<','<<initial[1]<<','<<ids[0]<<','<<ids[1]<<','<<seg.depth<<','<<!leaf<<','
           <<(actual?actual->node.id:0)<<','<<side<<','<<face.facet<<','<<support<<','<<tol<<','
           <<geometry.Limit(face)<<','<<len<<','<<move<<','<<surface<<','<<trim(mid)<<','
           <<sampled<<','<<largest<<','<<trim(p)<<','<<trim(q)<<'\n';
      }
      if (!actual) continue;
      for (Id v:ids) {
        const Id id=actual->node.id;
        const Id other=v==ids[0]?ids[1]:ids[0];
        auto children=seg.faces;
        for (auto& f:children) *std::find(f.v.begin(),f.v.end(),v)=id;
        todo.push_back({{std::min(other,id),std::max(other,id)},children,seg.depth+1});
      }
    }
  }
  out.close();
  if (!out) throw std::runtime_error("Seam table");
}
}  // namespace SU2NativeLocal3D
