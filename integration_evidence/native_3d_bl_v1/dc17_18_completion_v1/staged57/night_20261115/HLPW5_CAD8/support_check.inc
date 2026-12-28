// Private diagnostic inserted after ReadBLFreeBase. Leave the checkpoint and working cells unchanged.
if (!loaded_prebl) {
  trial.detail = "No pre-BL checkpoint loaded for the private support test.";
  return false;
}
{
  auto surface = BeginLocalSurface(preparation, working, trial);
  if (workers.rank == 0) {
    const auto& original = *preparation.pending->state.original;
    const auto* params = original.Parameters();
    if (!params || !params->CADAttachment()) throw std::runtime_error("Missing restored CAD parameters");
    size_t invalid = 0, walls = 0;
    for (const auto& row : params->Surface()) {
      if (marker_to_spec.count(original.Get(row.second.facet).marker)) ++walls;
      if (!surface->OnEntityFace(row.second)) {
        if (invalid < 4) std::cout << "INVALID_BND facet=" << row.second.facet << std::endl;
        ++invalid;
      }
    }
    std::cout << "SUPPORT_STATE faces=" << params->Surface().size() << " walls=" << walls
              << " invalid=" << invalid << std::endl;
    std::ifstream input("queries.txt");
    std::ofstream out("support.csv");
    out << "tri,facet,cad0,cad1,tol,err,unconverged,a,b,trace,frozen,refusal,walk,dim,feature,version\n"
        << std::setprecision(17);
    Id tri, a, b, c;
    unsigned edge;
    size_t tested = 0;
    while (input >> tri >> a >> b >> c >> edge) {
      const std::array<Id, 3> ids{a,b,c};
      auto sorted = ids;
      std::sort(sorted.begin(), sorted.end());
      const auto& face = params->Surface().at(sorted);
      const auto samples = surface->Samples(face);
      const double err = *std::max_element(samples.distances.begin(), samples.distances.end());
      SU2NativeLocal3D::SurfaceEdge ab{ids.at(edge), ids.at((edge+1)%3)};
      std::sort(ab.begin(), ab.end());
      const auto parents = params->IncidentFaces(ab);
      if (!parents[0] || !parents[1]) throw std::runtime_error("Missing parent at witness");
      const auto* other = parents[0]->v == face.v ? parents[1] : parents[0];
      const auto proposal = surface->Place({params->Find(ab[0])->node, params->Find(ab[1])->node},
                                           {face, *other}, Id(1000000000) + tri);
      const auto& bind = proposal.point.binding;
      out << tri << ',' << face.facet << ',' << surface->CADFaceForFacet(face.facet) << ','
          << surface->CADFaceForFacet(other->facet) << ',' << surface->Tolerance(face.facet) << ','
          << err << ',' << samples.unconverged << ',' << ab[0] << ',' << ab[1] << ','
          << surface->Feature(ab) << ',' << surface->FrozenSeamEdge(ab) << ',' << int(proposal.refusal)
          << ',' << int(proposal.walk) << ',' << int(bind.dimension) << ',' << bind.feature << ',' << bind.version << '\n';
      ++tested;
    }
    out.close();
    if (tested != 404 || !out || walls != 394194 || invalid)
      throw std::runtime_error("Incomplete support audit");
    std::cout << "SUPPORT_DONE queries=" << tested << std::endl;
  }
}
trial.detail = "Stopped at the support diagnostic, before BL.";
return false;
