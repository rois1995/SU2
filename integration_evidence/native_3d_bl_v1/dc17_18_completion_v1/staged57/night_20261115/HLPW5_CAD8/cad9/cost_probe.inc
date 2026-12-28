  namespace local = SU2NativeLocal3D;
  namespace cost = SU2NativeCAD::cost;
  local::BLFreeBase base;
  World world;
  if (!local::ReadBLFreeBase(world, "../prefix1/after1.bin", ref, job.rlim_cur, base, reason))
    throw std::runtime_error(reason);
  if (base.wall_faces != 318743 || base.working.size() != 2896724) throw std::runtime_error("Wrong pass");
  base.working.clear();
  const auto* evolved = base.reference->Parameters();
  if (!evolved || !evolved->CADAttachment()) throw std::runtime_error("Lost attachment");
  const auto& model = *evolved->CADAttachment()->model;
  SU2NativeGeometry::AtlasBudget budget;
  budget.maximum_work = size_t(1224216) * SU2NativeGeometry::MappedFacetReference::ClearanceWork;
  budget.maximum_bytes = job.rlim_cur;
  budget.maximum_integer_bits = local::SurfaceAtlasIntegerBits();
  local::StateSurfaceGeometry surface(base.reference,budget);
  if (surface.Tolerance()!=0.005) throw std::runtime_error("Unexpected reference tolerance");
  const std::map<std::string,double> tol{{"Fuselage",0.05},{"WingUpper",0.02},{"WingLower",0.02},
                                        {"WingTip",0.01},{"WingTEIB",0.005},{"WingTEOB",0.005}};
  auto configured = tol;
  configured.emplace("Farfield", 50.);
  configured.emplace("Symmetry", 1.);
  MarkerTolerance3D table(configured, state.marker_names, model.Diagonal());
  geometry_certificates::ScopedValue<const MarkerTolerance3D*> scope(active_marker_tolerance, &table);
  using WallKey = std::pair<int, std::string>;
  struct Counts { size_t faces=0, failed=0, interior=0, boundary=0, valid=0; double time=0; };
  std::map<WallKey, Counts> by_face;
  struct Miss { WallKey key; Point p; };
  std::vector<Miss> missing;
  const auto init = model.ProfileStats();
  std::cout << std::setprecision(12) << "begin " << evolved->Surface().size() << std::endl;
  cost::active = true;
  size_t wf = 0;
  for (const auto& entry : evolved->Surface()) {
    const auto& face = entry.second;
    const auto& marker = state.marker_names.at(ref->Get(face.facet).marker);
    if (!tol.count(marker)) continue;
    const int cf = surface.CADFaceForFacet(face.facet);
    if (cf < 0) throw std::runtime_error("Unknown CAD face");
    const WallKey key{cf, marker};
    auto& count = by_face[key];
    ++count.faces;
    ++wf;
    const auto t = cost::Clock::now();
    if (surface.Tolerance(face.facet) != tol.at(marker)) throw std::runtime_error("Wrong marker limit");
    const auto s = surface.Samples(face);
    count.time += std::chrono::duration<double>(cost::Clock::now()-t).count();
    if (!s.unconverged) continue;
    count.failed += s.unconverged;
    size_t errors = 0;
    for (unsigned i=0; i<4; ++i) {
      if (std::isfinite(s.distances[i])) continue;
      ++errors;
      count.interior += i == 0;
      Point q{};
      for (unsigned j=0;j<3;++j) {
        if (i && j == (i+1)%3) continue;
        const double weight = i ? 0.5 : 1./3.;
        const auto& p = evolved->Records().at(face.v[j]).point.node.p;
        q.x += weight*p.x; q.y += weight*p.y; q.z += weight*p.z;
      }
      missing.push_back({key,q});
    }
    if (errors != s.unconverged) throw std::runtime_error("Unaccounted failures");
  }
  cost::active = false;
  if (wf != base.wall_faces) throw std::runtime_error("Incomplete surface");
  const auto ps = model.ProfileStats();
#define STAT(x) << " " #x "=" << ps.x-init.x
  std::cout << "wall=" << wf << " misses=" << missing.size() STAT(proj_local_calls) STAT(cache_hits)
            STAT(cache_misses) STAT(ref_normal_bypass) STAT(l0_accept) STAT(l0b_global_calls) STAT(l1_ring_calls)
            STAT(l2_ring_calls) STAT(dim1_calls) STAT(dim0_calls) STAT(t_l0) STAT(t_l0b) STAT(t_l1)
            STAT(t_l2) STAT(t_dim10) << std::endl;
#undef STAT
  std::cout << "specific=" << cost::total << " repeated=" << cost::repeats << " changed=" << cost::changes
            << " out=" << cost::out_trim << " fallback=" << cost::fallback
            << " fallback_repeats=" << cost::fallback_repeats << " seconds=" << cost::seconds
            << " repeated_seconds=" << cost::duplicate_seconds << " calls_with_fallback_seconds=" << cost::fallback_seconds
            << std::endl;
  size_t witnessed = 0, near = 0;
  for (const auto& m : missing) {
    double d = std::numeric_limits<double>::infinity();
    for (int edge : model.FaceIncidentEdges(m.key.first)) {
      Point p;
      double dist = 0;
      if (model.ProjectOnSpecificEdge(m.p,edge,p,dist)) d = std::min(d,dist);
    }
    auto& count = by_face.at(m.key);
    if (std::isfinite(d)) { ++count.boundary; ++witnessed; }
    if (d <= tol.at(m.key.second)) { ++count.valid; ++near; }
  }
  for (const auto& [key, c] : by_face)
    std::cout << key.first << ' ' << key.second << " tri=" << c.faces << " seconds=" << c.time
              << " missed=" << c.failed << " centroids=" << c.interior << " edge_found=" << c.boundary
              << " edge_near=" << c.valid << '\n';
  std::cout << "witnessed=" << witnessed << " near=" << near << std::endl;
  std::cout << "trim=" << cost::trim << " finite=" << cost::finite << " work=" << budget.work << std::endl;
  if (cost::trim != 18930 || cost::finite != 18911 || missing.size() != 19 || near)
    throw std::runtime_error("Mismatch with reference witness counts");
  if (surface.SkinEdits()) throw std::runtime_error("Unexpected mutation");
}
