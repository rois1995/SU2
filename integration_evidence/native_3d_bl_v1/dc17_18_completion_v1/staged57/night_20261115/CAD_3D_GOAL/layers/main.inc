static void receipt(World& world,const char* stage,double start) {
  struct rusage usage{};
  if (getrusage(RUSAGE_SELF,&usage)) throw std::runtime_error("getrusage");
  const auto kib=world.reduce<uint64_t>(usage.ru_maxrss,CPassiveComm::Op::SUM);
  const double elapsed=world.reduce<double>(MPI_Wtime()-start,CPassiveComm::Op::MAX);
  std::cout << "LAYER_COST stage=" << stage << " rank=" << world.rank << " peak_kib=" << usage.ru_maxrss
            << " sum_kib=" << kib << " elapsed=" << elapsed << std::endl;
  if (kib>19073*1024 || elapsed>5400) throw std::runtime_error("Layer resources");
}

int main(int argc,char** argv) {
  SU2_MPI::Init(&argc,&argv);
  try {
    World workers(MPI_COMM_WORLD);
    if (argc!=4 || workers.size!=6) throw std::runtime_error("Need model, base directory and unit");
    const double start=MPI_Wtime();
    const std::string path=argv[2],units=argv[3];
    if (units!="IN" && units!="M") throw std::runtime_error("Unexpected unit");
    const bool metric=units=="M";
    const size_t ceiling=size_t(metric?16384:196608)<<20;
    size_t peak=0;
    bool loaded=false;
    ReferenceState state;
    std::string reason;
    if (!LoadReference(path+"/initial.native_ref",state,loaded,reason,ceiling,0,peak,true) || !loaded)
      throw std::runtime_error("Reference "+reason);
    std::set<int> planes,excluded;
    for (size_t i=0;i<state.marker_names.size();++i) {
      if (state.marker_names[i]==(metric?"SYMMETRY":"Symmetry")) planes.insert(i);
      if (state.marker_names[i]==(metric?"FARFIELD":"Farfield")) excluded.insert(i);
    }
    if (planes.size()!=1 || excluded.size()!=1) throw std::runtime_error("Boundary masks");
    std::unordered_set<int> sym_markers(planes.begin(),planes.end());
    state.original=SU2NativeCAD::AttachCADToExistingReference(state.original,state.facets,planes,argv[1],units,excluded);
    double maximum=0;
    for (const auto& f:state.facets) for (const auto& v:f.v)
      maximum=std::max({maximum,std::abs(v.p.x),std::abs(v.p.y),std::abs(v.p.z)});
    std::unique_ptr<MarkerTolerance3D> table;
    std::vector<bl::BLWallSpec> specs;
    std::unordered_map<int,uint32_t> marker_to_spec;
    const auto add=[&](const std::string& tag,double tol) {
      const auto i=std::find(state.marker_names.begin(),state.marker_names.end(),tag);
      if (i==state.marker_names.end()) throw std::runtime_error(tag);
      marker_to_spec.emplace(int(i-state.marker_names.begin()),specs.size());
      specs.push_back({tag,metric?1.e-6:.0005,1.2,metric?.01:4.,1.6,60.,metric?.0001:.0005,
                       metric?100.:15000.,tol,metric?5.e-5:.02});
    };
    if (metric) add("WING3D",1.e-4);
    else {
      table.reset(new MarkerTolerance3D({{"Fuselage", .05}, {"WingLower", .02}, {"WingUpper", .02},
                    {"WingTEIB", .005}, {"WingTEOB", .005}, {"WingTip", .01}, {"Farfield", 50.}, {"Symmetry", 1.}},
                    state.marker_names,maximum));
      active_marker_tolerance=table.get();
      add("Fuselage",.05);
      add("WingLower",.02);
      add("WingUpper",.02);
      add("WingTEIB",.005);
      add("WingTEOB",.005);
      add("WingTip",.01);
    }
    if (!bl::ValidateBLWallSpecs(specs,reason)) throw std::runtime_error(reason);
    bl::BLFreeBase base;
    if (!bl::ReadBLFreeBase(workers,path+"/prebl.bin",state.original,ceiling,base,reason))
      throw std::runtime_error("Base "+reason);
    auto& working=base.working;
    state.original=base.reference;
    receipt(workers,"base",start);
    // solver wall
    if (wall.triangles.size()!=base.wall_faces || wall.cad_has_diff.size()!=wall.coords.size() ||
        std::count(wall.cad_has_diff.begin(),wall.cad_has_diff.end(),1)==0)
      throw std::runtime_error("Incomplete CAD wall");
    const auto all_h0_samples=Samples(path,metric?1:workers.size);
    const auto altitudes=bl::WallVertexAltitudes(workers,working,wall);
    auto constant=all_h0_samples;
    for (auto& s:constant) s.h0=specs.front().h0;
    {
      const auto fixed=bl::BuildBLWallFrame(wall,specs);
      const auto same=bl::BuildBLWallFrame(wall,specs,&constant,&altitudes);
      if (fixed.h0_loc!=same.h0_loc || fixed.growth_dir!=same.growth_dir || fixed.normal!=same.normal ||
          fixed.t_loc!=same.t_loc || fixed.miter_scale!=same.miter_scale || fixed.rows!=same.rows)
        throw std::runtime_error("Different plans at equal input height");
    }
    const auto frame=bl::BuildBLWallFrame(wall,specs,&all_h0_samples,&altitudes);
    const auto normal=bl::study::Normals(wall,frame,specs);
    bl::study::height_tolerance=.10;
    receipt(workers,"frame",start);
    if (!workers.rank)
      std::cout << "LAYER_WALL fixed_equal=1 count=" << wall.triangles.size() << " columns=" << wall.coords.size()
                << " samples=" << all_h0_samples.size() << std::endl;
    Id p_base=0,c_base=0;
    for (const auto& [cid,row]:working) {
      c_base=std::max(c_base,cid);
      for (const auto& pt:row.cell.v) p_base=std::max(p_base,pt.id);
    }
    constexpr double min_tet_ratio=1./(50.*5.);
    // solver growth
    if (!ms.valid || ms.stitch.non_positive_volume_cells)
      throw std::runtime_error("Coupled growth "+ms.reason);
    receipt(workers,"growth",start);
    // solver columns
    auto& records=bl::study::interior;
    const auto& protection=ms.stitch.protection;
    if (workers.reduce<uint64_t>(ms.stitch.inserted_bl_tets,CPassiveComm::Op::SUM)!=ms.generated_tets)
      throw std::runtime_error("Incomplete layer ownership");
    if (records.cells.size()+protection.cell_layer.size()<ms.stitch.inserted_bl_tets)
      throw std::runtime_error("Missing protected rows");
    decltype(records.slot)().swap(records.slot);
    std::unordered_map<Id,size_t> root_column;
    std::unordered_map<Id,double> outer_skin_h;
    for (size_t i=0;i<wall.coords.size();i++) {
      const auto id=ms.extrusion.outer_skin.vertex_ids.at(i);
      const auto growth=specs.at(frame.vertex_spec[i]).growth;
      const auto n=std::max<unsigned>(1,ms.extrusion.vertex_layers.at(i));
      outer_skin_h.emplace(id,std::max(2.*frame.h0_loc[i]*std::pow(growth,double(n-1)),5.e-4));
      root_column.emplace(id,i);
    }
    // solver transition
    receipt(workers,"transition",start);
    const auto audit=bl::VerifyBLFirstHeights(workers,working,wall,specs,protection,.10,&frame);
    if (!workers.rank)
      std::cout << std::setprecision(17) << "LAYER_H9 pass=" << audit.passed << " n=" << audit.total_wall_faces
                << " failed=" << audit.failed_faces << " min=" << audit.min_ratio << " max=" << audit.max_ratio
                << " layers=" << ms.extrusion.layers_built << " emitted=" << ms.generated_tets << std::endl;
    std::cout << "LAYER_STORE rank=" << workers.rank << " points=" << records.nodes.size()
              << " indexed=" << records.cells.size() << " explicit=" << working.size()
              << " outer=" << outer_cells.size() << " last=" << records.last << " owned_bytes="
              << SU2Native3D::OwnedStorageBytes(working) << std::endl;
    records.Save(workers.rank,"vertices",records.nodes);
    records.Save(workers.rank,"interior",records.cells);
    auto save=[&](const char* file,Owned& rows) {
      bl::BLFreeBase snapshot;
      snapshot.working.swap(rows);
      if (!bl::WriteBLFreeBase(workers,file,snapshot,reason)) throw std::runtime_error(reason);
    };
    save("explicit.bin",working);
    save("outer.bin",outer_cells);
    receipt(workers,"saved",start);
    if (!audit.passed || audit.total_wall_faces!=wall.triangles.size()) throw std::runtime_error("Height gate");
    active_marker_tolerance=nullptr;
  } catch (const std::exception& e) {
    std::cerr << "LAYER_ERROR " << e.what() << std::endl;
    MPI_Abort(MPI_COMM_WORLD,1);
  }
  SU2_MPI::Finalize();
}
