    const auto& original=*ref->Parameters();
    const auto attachment=original.CADAttachment();
    if (attachment->model->FacesSmoothAdjacent(6,17)) throw std::runtime_error("Missed fuselage crease");
    bl::BLFreeBase base;
    if (!bl::ReadBLFreeBase(world,"../goal_curve1/input.bin",ref,ceiling,base,reason)) throw std::runtime_error(reason);
    const auto payload=original.Payload();
    if (payload!=base.reference->Parameters()->Payload()) throw std::runtime_error("Sidecar boundary mismatch");
    std::cout << "SEAM_INPUT version=" << original.Mobility().version << " work=" << base.working.size()
              << " points=" << original.Records().size() << " tol=" << original.GeometryTolerance()
              << " protected=" << original.Mobility().features.size() << std::endl;
    if (original.Mobility().version!=1 || original.Mobility().angle!=60 || !original.EntityGeometry())
      throw std::runtime_error("Missing sealed policy");
    SU2NativeGeometry::AtlasBudget budget;
    budget.maximum_bytes=ceiling;
    budget.maximum_integer_bits=bl::SurfaceAtlasIntegerBits();
    budget.maximum_work=65ull*1224216*SU2NativeGeometry::MappedFacetReference::ClearanceWork;
    BoundaryPoints points;
    std::vector<SurfaceFace> surface;
    for (const auto& pair:original.Records()) points.emplace(pair.first,pair.second.point);
    for (const auto& pair:original.Surface()) surface.push_back(pair.second);
    auto bare=std::make_shared<BoundaryParameterState>(original.Authority(),points,surface,original.Revision(),ceiling);
    auto mapped=bare->WithCADAttachment(attachment)->WithMobilityPolicy(60,original.Mobility().roles,budget,ceiling);
    if (mapped->Mobility().identity!=original.Mobility().identity)
      throw std::runtime_error("Reference policy changed before CAD protection");
    auto next=mapped->WithEntityGeometry(original.GeometryTolerance(),budget,ceiling,0);
    const auto& policy=next->Mobility();
    std::cout << "SEAM_POLICY version=" << policy.version << " features=" << policy.features.size()
              << " corners=" << policy.corners.size() << " traces=" << next->Coverage().traces.size()
              << " budget=" << budget.work << std::endl;
    if (policy.version!=2 || policy.roles!=original.Mobility().roles || policy.angle!=60 ||
        policy.bodies!=original.Mobility().bodies) throw std::runtime_error("Policy contract");
    for (const auto& pair:original.Mobility().features)
      if (!policy.features.count(pair.first)) throw std::runtime_error("Lost original feature");
    std::map<Edge,std::vector<Id>> active;
    for (const auto& pair:policy.features)
      if (!original.Mobility().features.count(pair.first)) active.emplace(pair.first,std::vector<Id>{});
    for (const auto& f:surface) for (unsigned j=0;j<3;j++) {
      Edge e{f.v[j],f.v[(j+1)%3]};
      std::sort(e.begin(),e.end());
      const auto it=active.find(e);
      if (it!=active.end()) it->second.push_back(f.facet);
    }
    std::ofstream edges("recovered.csv");
    edges.exceptions(std::ios::failbit|std::ios::badbit);
    edges << std::setprecision(17) << "a,b,f,g,edge,t0,t1,t,dx,dy,dz,trace,split\n";
    size_t failures=0;
    for (const auto& pair:active) {
      const auto& e=pair.first;
      const auto& parents=pair.second;
      if (parents.size()!=2) throw std::runtime_error("Missing parents");
      const auto& a=points.at(e[0]);
      const auto& b=points.at(e[1]);
      const Point mid{.5*(a.node.p.x+b.node.p.x),.5*(a.node.p.y+b.node.p.y),.5*(a.node.p.z+b.node.p.z)};
      const auto cut=SU2NativeCAD::ProjectCurveSplit(*next,a,b,parents[0],parents[1],{0,mid});
      if (!cut.interval || !cut.interval->is_cad) throw std::runtime_error("No curve interval");
      const auto& r=*cut.interval;
      const auto& owners=attachment->facet_to_cad_face;
      const bool traced=next->Coverage().traces.count(e);
      const bool ok=cut.point && r.ContainsInterior(cut.point->binding);
      const auto p=ok?cut.point->node.p:mid;
      edges << e[0] << ',' << e[1] << ',' << owners.at(parents[0]) << ',' << owners.at(parents[1]) << ','
            << r.edge << ',' << r.first << ',' << r.last << ',' << (ok?cut.point->binding.u:0.) << ','
            << p.x-mid.x << ',' << p.y-mid.y << ',' << p.z-mid.z << ',' << traced << ',' << ok << '\n';
      failures+=!traced || !ok;
    }
    edges.close();
    std::cout << "SEAM_RECOVER extra=" << active.size() << " failures=" << failures << std::endl;
    state.original=ref->WithParameterState(next);
    Inspect(state.original,"restored",ceiling);
    WriteReference("updated.native_ref",state,ceiling);
    ReferenceState copy;
    if (!LoadReference("updated.native_ref",copy,loaded,reason,ceiling,0,peak,true) || !loaded)
      throw std::runtime_error("Disk "+reason);
    bool rejected=false;
    try { copy.original->Parameters()->WithCADAttachment(nullptr); }
    catch (const std::invalid_argument&) { rejected=true; }
    if (!rejected) throw std::runtime_error("Accepted CAD policy without model");
    auto validated=copy.original->Parameters()->WithCADAttachment(attachment);
    const auto replacement=next->Payload();
    if (validated->Payload()!=replacement) throw std::runtime_error("Reattached payload");
    copy.original=copy.original->WithParameterState(validated);
    WriteReference("reloaded.native_ref",copy,ceiling);
    std::cout << "SEAM_DISK negative=1 rebuilt=" << replacement.size() << " reference=" << payload.size() << std::endl;
    {
      std::ifstream in("../goal_curve1/input.bin",std::ios::binary|std::ios::ate);
      in.exceptions(std::ios::failbit|std::ios::badbit);
      const auto length=size_t(in.tellg());
      if (length<payload.size()+48 || length>ceiling) throw std::runtime_error("Checkpoint length");
      std::vector<char> bytes(length);
      in.seekg(0);
      in.read(bytes.data(),length);
      uint64_t tail=0;
      std::memcpy(&tail,bytes.data()+40,sizeof(tail));
      if (tail!=payload.size() || !std::equal(payload.begin(),payload.end(),bytes.end()-tail))
        throw std::runtime_error("Original encoded boundary");
      const uint64_t size=replacement.size();
      std::memcpy(bytes.data()+40,&size,sizeof(size));
      std::ofstream out("updated.bin",std::ios::binary);
      out.exceptions(std::ios::failbit|std::ios::badbit);
      out.write(bytes.data(),length-tail);
      out.write(replacement.data(),replacement.size());
      out.close();
    }
    bl::BLFreeBase check;
    if (!bl::ReadBLFreeBase(world,"updated.bin",copy.original,ceiling,check,reason) ||
        check.reference->Parameters()->Payload()!=replacement || check.working.size()!=base.working.size())
      throw std::runtime_error("Volume reload "+reason);
    if (failures || active.empty()) throw std::runtime_error("Lost curve split");
