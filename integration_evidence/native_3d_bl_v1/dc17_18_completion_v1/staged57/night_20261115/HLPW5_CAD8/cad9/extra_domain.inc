  const auto plane = CADModel3D::Load("active.stp", "MM");
  const auto id = plane->ProjectToFace({10.,10.,0.}, -1, nullptr, .05, true);
  if (!id.valid || !id.in_trim) throw std::runtime_error("No planar support.");
  const std::set<int> selected{id.face_id};
  Mesh wall;
  Square(wall,0.,64.);
  const auto valid = plane->CertifyHausdorff(wall, {.05,.05}, .05, 0., &selected);
  if (!valid.within_tolerance) throw std::runtime_error("Complete square rejected.");
  for (auto& t : wall) for (auto& p : t) p.z = .025;
  const auto loose = plane->CertifyHausdorff(wall, {.05,.05}, .05, 0., &selected);
  const auto fine = plane->CertifyHausdorff(wall, {.02,.05}, .05, 0., &selected);
  const std::map<int,double> low{{id.face_id,.02}};
  const auto inverse = plane->CertifyHausdorff(wall, {.05,.05}, .05, 0., &selected, &low);
  if (!loose.within_tolerance || fine.within_tolerance || fine.mesh_exceeding_tol != 1 ||
      inverse.within_tolerance || !inverse.cad_exceeding_tol)
    throw std::runtime_error("Directional tolerances not respected.");
  wall.resize(1);
  const auto gap = plane->CertifyHausdorff(wall, {.05}, .05, 0., &selected);
  if (gap.within_tolerance || !gap.cad_exceeding_tol)
    throw std::runtime_error("Missing half-plane was not detected.");
  std::cout << "planar closed=" << valid.within_tolerance << " offset=" << loose.within_tolerance
            << " forward_local=" << fine.mesh_exceeding_tol << " inverse_local=" << inverse.cad_exceeding_tol
            << " missing_half=" << gap.cad_exceeding_tol << std::endl;
