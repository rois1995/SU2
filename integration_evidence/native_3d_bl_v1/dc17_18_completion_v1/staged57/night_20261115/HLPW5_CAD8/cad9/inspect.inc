  unsigned affine = 0, curves = 0, joined = 0, placed = 0, guide = 0;
  const auto& cad = *params->CADAttachment();
  const auto inspect = [&](Edge e) {
    const auto* a = params->Find(e[0]);
    const auto* b = params->Find(e[1]);
    auto parents = params->IncidentFaces(e);
    if (!a || !b || !parents[0] || !parents[1]) throw std::runtime_error("incomplete edge");
    const auto f = parents[0]->facet, g = parents[1]->facet;
    if (ref->Affine().count(f) == ref->Affine().count(g)) return;
    ++affine;
    const auto u = a->node.p, v = b->node.p;
    Node mid{1000000000+e[0],{(u.x+v.x)/2,(u.y+v.y)/2,(u.z+v.z)/2}};
    const auto interval = params->ResolveCADCurveInterval(*a,*b,f,g);
    const bool target = e == Edge{1473,1474};
    const bool cross = interval && interval->edge >= cad.model->NumEdges();
    if (interval) ++curves;
    if (!cross && !target) return;
    if (cross) ++joined;
    auto proposal = surface.Place({a->node,b->node},{*parents[0],*parents[1]},mid.id);
    std::cout << "seed " << e[0] << " " << e[1] << " base=" << surface.CADFaceForFacet(f) << "/" << surface.CADFaceForFacet(g)
              << " joined=" << cross << " accepted=" << proposal.Accepted()
              << " refusal=" << int(proposal.refusal) << " reason=" << std::quoted(proposal.reason) << std::endl;
    if (!proposal.Accepted() || !cross) return;
    const auto& p = proposal.point;
    const auto l = params->ResolveCADCurveInterval(*a,p,f,g);
    const auto r = params->ResolveCADCurveInterval(p,*b,g,f);
    if (!SU2NativeGeometry::IsCADBinding(p.binding) || p.binding.dimension!=1 || !l || !r ||
        l->edge!=interval->edge || r->edge!=interval->edge || l->first!=interval->first ||
        r->last!=interval->last || l->last!=r->first || p.node.p.y!=0.)
      throw std::runtime_error("invalid child, off plane or inconsistent parameters");
    ++placed;
    if (!target) return;
    ++guide;
    std::vector<std::pair<BoundaryPoint,BoundaryPoint>> todo{{*a,*b}};
    size_t splits=0, leaves=0;
    double worst=0;
    while (!todo.empty()) {
      const auto [left,right]=todo.back();
      todo.pop_back();
      auto x=left.node.p, y=right.node.p;
      Node q{1000001000+splits,{(x.x+y.x)/2,(x.y+y.y)/2,(x.z+y.z)/2}};
      const auto split=SU2NativeCAD::ProjectCurveSplit(*params,left,right,f,g,q);
      if (!split.point || split.point->node.p.y!=0.) throw std::runtime_error("curve projection failed");
      auto m=split.point->node.p;
      double d=std::hypot(q.p.x-m.x,q.p.y-m.y,q.p.z-m.z);
      if (!std::isfinite(d) || splits>=1024) throw std::runtime_error("subdivision stalled");
      if (d>surface.Tolerance()) {
        todo.emplace_back(left,*split.point);
        todo.emplace_back(*split.point,right);
        ++splits;
      } else {
        worst=std::max(worst,d);
        ++leaves;
      }
    }
    std::cout << "guide splits=" << splits << " leaves=" << leaves << " worst_mid=" << worst << std::endl;
  };
  for (const auto& entry : params->Coverage().traces) inspect(entry.first);
  std::cout << "affine=" << affine << " resolved=" << curves << " joined=" << joined << " valid=" << placed
            << " guide=" << guide << std::endl;
  if (guide!=1 || placed!=joined || surface.SkinEdits()) throw std::runtime_error("incomplete guide test");
}
