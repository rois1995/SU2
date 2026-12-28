{
  // Report only after the production admission predicate has rejected the point.
  const auto& b = p.binding;
  const auto& ref = geometry->Reference();
  std::ostringstream s;
  s.precision(17);
  s << "RESTORE_DIAG id=" << row.first << " node=" << p.node.id << " dim=" << b.dimension
    << " version=" << b.version << " feature=" << b.feature << " u=" << b.u << " v=" << b.v
    << " xyz=" << p.node.p.x << ',' << p.node.p.y << ',' << p.node.p.z;
  if (!IsDirectSurfaceBinding(b))
    s << " error=" << geometry->ErrorBound(b,p.node.p) << " allowed=" << geometry->MaximumError(b);
  if (b.dimension == 2 && !IsCADBinding(b)) {
    const auto& face = ref.Get(b.feature);
    s << " affine=" << ref.Affine().count(b.feature) << " marker=" << face.marker << " tri=";
    for (const auto& v : face.v) s << v.id << ',';
    size_t matches = 0;
    for (const auto& row : ref.Facets()) {
      if (row.first == b.feature) continue;
      auto candidate = b;
      candidate.feature = row.first;
      if (BindingAdmissible(geometry,cad_attachment,candidate,p.node.p,false,tolerance)) {
        if (matches == 0) {
          s << " alternate=" << row.first << " marker=" << row.second.marker << " tri=";
          for (const auto& v : row.second.v) s << v.id << ',';
        }
        ++matches;
      }
    }
    s << " matches=" << matches;
  }
  std::map<Face,Id> ids;
  for (const auto& row : ref.Facets()) {
    const auto& v = row.second.v;
    ids.emplace(FaceKey({v[0].id,v[1].id,v[2].id}),row.first);
  }
  size_t common = 0, changed = 0;
  for (const auto& f : surface) {
    auto iter = ids.find(FaceKey(f.v));
    if (iter == ids.end()) continue;
    ++common;
    if (f.facet != iter->second) ++changed;
  }
  s << " common=" << common << " changed_facet_id=" << changed;
  throw std::invalid_argument(s.str());
}
