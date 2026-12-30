struct Profiles {
  StateSurfaceGeometry& geometry;
  const SU2Native3D::BoundaryParameterState& current;
  const SU2NativeCAD::CADModel3D& model;
  std::set<std::pair<int,SU2Native3D::BoundaryParameterState::EntityKey>> owners;

  Profiles(StateSurfaceGeometry& geo, const SU2Native3D::BoundaryParameterState& state)
      : geometry(geo), current(state), model(*state.CADAttachment()->model) {
    for (const auto& [facet,face] : state.CADAttachment()->facet_to_cad_face)
      if (face >= 0 && !state.Geometry().Reference().Affine().count(facet))
        owners.emplace(face, state.Entity(facet));
    if (owners.empty()) throw std::runtime_error("Need surface owners");
  }
  std::pair<double,int> Bound(Id facet, Point mid, double old) const {
    const auto primary = geometry.CADFaceForFacet(facet);
    const double tol = geometry.Tolerance(facet);
    if (primary < 0 || !(tol > 0) || std::isnan(old)) throw std::runtime_error("Unknown chart");
    int selected = -1;
    if (old > SurfaceDistanceFactor * tol) {
      const auto owner = current.Entity(facet);
      for (int face : model.SmoothAdjacentFaces(primary, mid)) {
        const double radius = std::min(old,tol);
        if (face == primary || !owners.count({face, owner}) || !model.FaceInRange(mid, face, radius)) continue;
        const double trial = geometry.CADRimDistance(face, mid, radius);
        if (trial < old) {
          old = trial;
          selected = face;
        }
      }
    }
    return {old,selected};
  }
  void CheckWall(World& world) {
    size_t n = 0, count = 0, before = 0, after = 0, rescued = 0;
    for (const auto& [key,tri] : current.Surface()) {
      if (geometry.CADFaceForFacet(tri.facet)<0 || n++%world.size!=world.rank) continue;
      const auto samples=geometry.Samples(tri);
      const double limit=geometry.Limit(tri);
      bool changed=false, left=false;
      for (int j=0;j<4;++j) {
        const double old=samples.distances[j];
        if (old<=limit) continue;
        changed=true;
        Point q{};
        for (int k=0;k<3;++k) {
          if (j && k==(j+1)%3) continue;
          const Point p=current.Find(tri.v[k])->node.p;
          const double w=j?.5:1./3.;
          q.x+=w*p.x; q.y+=w*p.y; q.z+=w*p.z;
        }
        const auto candidate=Bound(tri.facet,q,old);
        if (!(candidate.first<=old)) throw std::runtime_error("Nonmonotone trial");
        if (candidate.first>limit) left=true;
        else ++rescued;
      }
      before+=changed;
      after+=left;
      ++count;
    }
    std::ostringstream line;
    line<<"WALL rank="<<world.rank<<" count="<<count<<" before="<<before<<" after="<<after<<" rescued="<<rescued;
    std::cout<<line.str()<<std::endl;
  }
};
