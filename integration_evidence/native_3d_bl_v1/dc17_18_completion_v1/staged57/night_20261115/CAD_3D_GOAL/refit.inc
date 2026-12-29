  // A coarse chord can give PN endpoint derivatives which face away from an
  // actual, positively oriented subdivision. Test the trimmed foot before
  // changing any shared control. Keep the existing net for all other cases.
  const auto normal = [](Point a, Point b, Point c) { return Cross(Sub(b, a), Sub(c, a)); };
  const auto follows = [](Point n, Point m) { return Dot(n, m) > 0.05 * Norm(n) * Norm(m); };
  const auto attached_to = [&](Id id, int edge) {
    const auto it = vertex_associations.find(id);
    if (it == vertex_associations.end() || !it->second.Valid()) return false;
    const auto& a = it->second;
    if (a.dim == 1) return a.entity_id == edge;
    if (a.dim != 0) return false;
    const auto ends = cad->EdgeVertices(edge);
    return ends.first == a.entity_id || ends.second == a.entity_id;
  };
  const auto interior = [&](const EdgeInfo& e) {
    if (e.inc_facets.size() != 2) return -1;
    const auto a = e.inc_facets[0], b = e.inc_facets[1];
    const int cf = facet_cad_face.at(a);
    if (cf < 0 || cf != facet_cad_face.at(b) || fitted_ref->Affine().count(a) || fitted_ref->Affine().count(b) ||
        fitted_ref->Get(a).marker != fitted_ref->Get(b).marker) return -1;
    for (int id : cad->FaceIncidentEdges(cf))
      if (attached_to(e.id0, id) && attached_to(e.id1, id)) return -1;
    return cf;
  };
  using Net = SU2NativeGeometry::MappedFacetReference::CubicNet;
  const auto midpoint = [](const Net& net, unsigned k) {
    return Scale(Add(Add(net[k],net[(k+1)%3]),Scale(Add(net[3+2*k],net[4+2*k]),3.)),.125);
  };
  const auto compatible = [&](int cf, const EdgeInfo& edge, const Facet& f, Point foot, bool& conflict) {
    const auto& net = curves.at(f.id);
    unsigned k = 0;
    while (k < 3 && (f.v[k].id != edge.id0 && f.v[k].id != edge.id1 ||
                     f.v[(k+1)%3].id != edge.id0 && f.v[(k+1)%3].id != edge.id1)) ++k;
    if (k==3) throw std::logic_error("Missing chord in incident facet");
    const unsigned j = (k+1)%3, h = (k+2)%3;
    const Point a = net[k], b = net[j], c = net[h];
    const auto face = normal(a,b,c), left = normal(a,foot,c), right = normal(foot,b,c);
    if (!follows(face,left) || !follows(face,right)) return false;
    const auto tangent = [&](unsigned t) {
      return normal(net[t],net[3+2*t],net[4+2*((t+2)%3)]);
    };
    const bool opposed = Dot(tangent(k),left)<=0 || Dot(tangent(j),right)<=0 ||
                         Dot(tangent(h),left)<=0 || Dot(tangent(h),right)<=0;
    conflict = conflict || opposed;
    if (opposed && !mpi_rank) std::cout << "OPPOSED " << edge.id0 << ' ' << edge.id1 << ' ' << f.id << std::endl;
    return Norm(Sub(midpoint(net,k),foot)) > declared_error;
  };
  const auto on_sheet = [&](const EdgeInfo& edge, int cf, Id fid, Point foot) {
    const auto& f = fitted_ref->Get(fid);
    unsigned k = 0;
    while (k < 3 && (f.v[k].id == edge.id0 || f.v[k].id == edge.id1)) ++k;
    if (k == 3) return false;
    const Point a = f.v[(k+1)%3].p, b = f.v[(k+2)%3].p, c = f.v[k].p;
    const auto project = [&](Point l, Point r) {
      return cad->ProjectOnSpecificFace(Scale(Add(Add(l,r),c),1./3.),cf,false,true);
    };
    const auto parent = project(a,b), l = project(a,foot), r = project(foot,b);
    for (const auto* p : {&parent,&l,&r})
      if (!p->valid || !p->in_trim || !(Norm(p->normal)>.5)) return false;
    const double sign = Dot(normal(a,b,c),parent.normal);
    if (sign==0.) return false;
    const auto signed_normal = [&](Point n) { return sign<0. ? Scale(n,-1.) : n; };
    return follows(normal(a,foot,c),signed_normal(l.normal)) &&
           follows(normal(foot,b,c),signed_normal(r.normal));
  };
  std::fill(loc_edge_buf.begin(),loc_edge_buf.end(),0.);
  std::fill(loc_edge_flags.begin(),loc_edge_flags.end(),0);
  std::ofstream record("fit-"+std::to_string(mpi_rank)+".csv");
  record << "a,b,fid,error,old,fit,signed\n" << std::setprecision(17);
  for (size_t ei = size_t(mpi_rank); ei < ne; ei += size_t(mpi_size)) {
    const auto& e = *edge_list[ei];
    const int cf = interior(e);
    if (cf < 0) continue;
    const auto center = Lerp(e.p0,e.p1,.5);
    const auto pr = cad->ProjectOnSpecificFace(center,cf,false,false);
    const auto L = Norm(Sub(e.p1,e.p0));
    if (!pr.valid || !pr.in_trim || !(pr.distance>declared_error && pr.distance<=.5*L)) continue;
    bool conflict = false;
    if (!compatible(cf,e,fitted_ref->Get(e.inc_facets[0]),pr.point,conflict) ||
        !compatible(cf,e,fitted_ref->Get(e.inc_facets[1]),pr.point,conflict) || !conflict) continue;
    const auto offset = Scale(Sub(pr.point,center),std::min(4./3.,.30*L/pr.distance));
    const auto previous = Scale(Add(Add(e.p0,e.p1),Scale(Add(e.ctrl[0],e.ctrl[1]),3.)),.125);
    const double before = Norm(Sub(pr.point,previous)), after = Norm(Sub(pr.point,Add(center,Scale(offset,.75))));
    const bool ok = on_sheet(e,cf,e.inc_facets[0],pr.point) && on_sheet(e,cf,e.inc_facets[1],pr.point);
    record << e.id0 << ',' << e.id1 << ',' << cf << ',' << pr.distance << ',' << before << ',' << after << ',' << ok << '\n';
    if (!ok || !(after<before)) continue;
    loc_edge_buf[6*ei] = offset.x;
    loc_edge_buf[6*ei+1] = offset.y;
    loc_edge_buf[6*ei+2] = offset.z;
    loc_edge_flags[ei] = 1;
  }
  record.close();
  if (!record) throw std::runtime_error("Missing fit decisions");
#ifdef HAVE_MPI
  if (mpi_size > 1) {
    MPI_Allreduce(MPI_IN_PLACE,loc_edge_buf.data(),int(ne*6),MPI_DOUBLE,MPI_SUM,MPI_COMM_WORLD);
    MPI_Allreduce(MPI_IN_PLACE,loc_edge_flags.data(),int(ne),MPI_INT,MPI_SUM,MPI_COMM_WORLD);
  }
#endif
  std::map<Id,size_t> index;
  for (size_t fi = 0; fi < nf; ++fi) index.emplace(facets[fi].id,fi);
  for (size_t ei = 0; ei < ne; ++ei) {
    if (!loc_edge_flags[ei]) continue;
    auto& e = *edge_list[ei];
    const auto old = e.ctrl;
    const Point offset{loc_edge_buf[6*ei],loc_edge_buf[6*ei+1],loc_edge_buf[6*ei+2]};
    e.ctrl = {Add(Lerp(e.p0,e.p1,1./3.),offset),Add(Lerp(e.p0,e.p1,2./3.),offset)};
    const Id a = e.inc_facets[0], b = e.inc_facets[1];
    const auto left = build_facet_net(index.at(a),false), right = build_facet_net(index.at(b),false);
    if (SU2NativeGeometry::MappedFacetReference::ValidCubicNet(left) &&
        SU2NativeGeometry::MappedFacetReference::ValidCubicNet(right)) {
      curves.at(a)=left;
      curves.at(b)=right;
      e.curved=true;
      if (!mpi_rank) std::cout << "REFIT " << e.id0 << ' ' << e.id1 << ' ' << a << ' ' << b << std::endl;
    } else e.ctrl = old;
  }
