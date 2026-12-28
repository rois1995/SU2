// Private checkpoint reader, compiled outside the production tree.
if (!loaded_prebl) {
  trial.detail = "M6 requires its original pre-BL checkpoint.";
  return false;
}
{
  auto surface = BeginLocalSurface(preparation, working, trial);
  CLocalFailure failure;
  if (workers.rank == 0) try {
    const auto& original = *preparation.pending->state.original;
    const auto* params = original.Parameters();
    if (!params || !params->CADAttachment() || !params->CADAttachment()->model)
      throw std::runtime_error("M6 lost its CAD attachment.");
    const auto& model = *params->CADAttachment()->model;
    size_t invalid = 0, walls = 0;
    for (const auto& row : params->Surface()) {
      if (marker_to_spec.count(original.Get(row.second.facet).marker)) ++walls;
      if (!surface->OnEntityFace(row.second)) ++invalid;
    }
    std::cout << "M6_SUPPORT_STATE faces=" << params->Surface().size() << " walls=" << walls
              << " invalid=" << invalid << " CAD=" << model.NumFaces() << " ar_ext=" << ar_ext
              << " minimum_ratio=" << min_tet_ratio << std::endl;
    if (workers.size != 6 || params->Surface().size() != 21288 || walls != 15833 || model.NumFaces() != 8 || invalid)
      throw std::runtime_error("Unexpected M6 boundary state.");
    std::ifstream input("queries.txt");
#ifdef M6_PRIVATE_STAGE
    std::ofstream projection("projection.csv");
    projection << "tri,face,trim,dface,closest,in_trim,dglobal,edge,dedge,place_reason\n" << std::setprecision(17);
#endif
    std::ofstream out("support.csv");
    out << "tri,facet,cad0,cad1,smooth,tol,limit,err,midpoint,unconverged,a,b,feature,frozen,trace,refusal,walk,"
           "dim,version,dim0,dim1,sign\n" << std::setprecision(17);
    Id tri, a, b, c;
    unsigned edge;
    std::set<bl::SurfaceEdge> targets;
    size_t tested = 0;
    while (input >> tri >> a >> b >> c >> edge) {
      const std::array<Id,3> ids{a,b,c};
      auto sorted = ids;
      std::sort(sorted.begin(), sorted.end());
      const auto& face = params->Surface().at(sorted);
      const auto samples = surface->Samples(face);
      bl::SurfaceEdge ab{ids.at(edge), ids.at((edge+1)%3)};
      std::sort(ab.begin(), ab.end());
      targets.insert(ab);
      unsigned j = 0;
      for (; j < 3; ++j) {
        bl::SurfaceEdge test{face.v[j],face.v[(j+1)%3]};
        std::sort(test.begin(), test.end());
        if (test == ab) break;
      }
      const auto parents = params->IncidentFaces(ab);
      if (!parents[0] || !parents[1]) throw std::runtime_error("Missing surface neighbor.");
      const auto* other = parents[0]->v == face.v ? parents[1] : parents[0];
      const int cf = surface->CADFaceForFacet(face.facet), nf = surface->CADFaceForFacet(other->facet);
      const auto proposal = surface->Place({params->Find(ab[0])->node, params->Find(ab[1])->node},
                                           {face, *other}, Id(1000000000) + tri);
      const auto& bind = proposal.point.binding;
#ifdef M6_PRIVATE_STAGE
      const auto p = params->Find(ab[0])->node.p, q = params->Find(ab[1])->node.p;
      const Point mid{(p.x+q.x)/2, (p.y+q.y)/2, (p.z+q.z)/2};
      const auto on_face = model.ProjectOnSpecificFace(mid, cf, false, false);
      const auto nearest = model.ProjectToFace(mid, -1, nullptr, 25., true);
      Point projected{};
      double distance = std::numeric_limits<double>::infinity();
      const auto curve = model.ProjectToAnyEdge(mid, 25., projected, distance);
      projection << tri << ',' << cf << ',' << (on_face.valid && on_face.in_trim) << ',' << on_face.distance
                 << ',' << nearest.face_id << ',' << (nearest.valid && nearest.in_trim) << ',' << nearest.distance
                 << ',' << curve << ',' << distance << ',' << std::quoted(proposal.reason) << std::endl;
#endif
      out << tri << ',' << face.facet << ',' << cf << ',' << nf << ',' << model.FacesSmoothAdjacent(cf,nf)
          << ',' << surface->Tolerance(face.facet) << ',' << surface->Limit(face) << ','
          << *std::max_element(samples.distances.begin(), samples.distances.end()) << ','
          << samples.distances.at(j+1) << ',' << samples.unconverged << ',' << ab[0] << ',' << ab[1] << ','
          << surface->Feature(ab) << ',' << surface->FrozenSeamEdge(ab) << ',' << bool(surface->FindTrace(ab))
          << ',' << int(proposal.refusal) << ',' << int(proposal.walk) << ',' << int(bind.dimension)
          << ',' << bind.version << ',' << surface->Dimension(ab[0]) << ',' << surface->Dimension(ab[1])
          << ',' << surface->CADFaceNormalSign(cf) << '\n';
      ++tested;
    }
    out.close();
    if (tested != 18 || !out || targets.size() != 12 || surface->SkinEdits())
      throw std::runtime_error("Incomplete or mutating M6 support query.");

    // A single owner can exercise the entire saved star without an MPI frontier.
    World serial(MPI_COMM_SELF);
    bl::BLFreeBase full;
    std::string reason;
    if (!bl::ReadBLFreeBase(serial, prebl_load, preparation.pending->state.original,
                            trial.kernel.memory_ceiling, full, reason)) throw std::runtime_error(reason);
    bl::CoreOptions opts;
    opts.surface_splits = opts.wall_collapses = opts.surface_collapses = opts.cap_repair = true;
    opts.distance_error_cut = opts.outward_collapses = opts.skip_legacy_patch_optimizer = true;
    opts.surface_hausd_aniso = config.GetAdap_Hausd_Aniso();
    opts.surface_geom_angle_deg = SU2_TYPE::GetValue(config.GetAdap_Geom_Angle());
    opts.min_euclidean_tet_ratio = min_tet_ratio;
#ifdef M6_PRIVATE_STAGE
    if (!projection) throw std::runtime_error("M6 projection report failed.");
    const auto held = transfer_memory::Add(trial.kernel.caller_bytes, surface->ResidentBytes(),
                                           OwnedStorageBytes(working), OwnedStorageBytes(full.working));
    const auto cost = sizeof(Owned::value_type) + 4*sizeof(void*) + bl::Mesh::BytesPerCell +
                      bl::Mesh::SurfaceArrayBytes(1, true);
    const auto limit = (trial.kernel.memory_ceiling - std::min(trial.kernel.memory_ceiling, held)) / cost;
    if (limit <= full.working.size()) throw std::runtime_error("Insufficient M6 replay memory.");
    bl::SurfaceFixtureAccess::Replay(full.working, opts, *surface, model, targets, limit,
        [&](Id facet) { return marker_to_spec.count(original.Get(facet).marker) != 0; });
    if (!WithinTime()) throw std::runtime_error("M6 stage out of time.");
#else
    std::ofstream split("split.csv");
    split << "a,b,star,length,short,result\n" << std::setprecision(17);
    const auto pending = surface->PendingCounts();
    for (const auto& ab : targets) {
      if (!WithinTime()) throw std::runtime_error("M6 probe out of time.");
      bl::Mesh mesh(full.working, false, opts);
      bl::Slot seed = bl::NoSlot;
      bl::Edge slots{};
      size_t star = 0;
      for (bl::Slot i = 0; i < mesh.Cells().size(); ++i) {
        if (!mesh.Cells()[i].live) continue;
        unsigned count = 0;
        for (auto v : mesh.Cells()[i].vertices) {
          const auto id = mesh.Points()[v].node.id;
          for (unsigned j = 0; j < 2; ++j) if (id == ab[j]) {
            slots[j] = v;
            ++count;
          }
        }
        if (count == 2) { seed = i; ++star; }
      }
      if (!star) throw std::runtime_error("M6 star missing in complete volume.");
      const auto length = mesh.Length(slots);
      bl::IdSequence ids(1000000000);
      bl::SurfaceCounters counts;
      surface->ReserveTrial(4);
      surface->BeginTrial();
      const auto result = mesh.SplitSurface(slots, seed, *surface, ids, 1,
                                             mesh.Cells().size()+SU2Native3D::MaximumReplacementCells,
                                             counts, false, true, nullptr, bl::HandoverMetricEdge);
      mesh.Check();
      surface->EndTrial(false);
      if (surface->PendingCounts() != pending || surface->SkinEdits())
        throw std::runtime_error("M6 point journal changed after undo.");
      split << ab[0] << ',' << ab[1] << ',' << star << ',' << length << ','
            << (length < 2*bl::HandoverMetricEdge) << ',' << int(result) << std::endl;
    }
    split.close();
    if (!split) throw std::runtime_error("M6 split report write failed.");
#endif
    std::cout << "M6_SUPPORT_DONE queries=" << tested << " edges=" << targets.size()
              << " volume=" << full.working.size() << std::endl;
  } catch (const std::exception& e) {
    std::cout << "M6_SUPPORT_ERROR " << e.what() << std::endl;
    failure.Set(2, 0, e.what());
  }
  if (const auto elected = workers.elect(failure); elected.any) throw elected;
}
trial.detail = "Stopped at the support diagnostic, before BL.";
return false;
