    // Reconstruct the driver's original Allgatherv order, retaining every marker occurrence.
    std::ifstream src("../goal_crm1/height-2-"+std::to_string(workers.rank)+".bin",std::ios::binary);
    std::array<double,4> sample;
    std::vector<bl::WallH0Sample> part;
    while(src.read(reinterpret_cast<char*>(sample.data()),sizeof(sample)))
      part.push_back({{sample[0],sample[1],sample[2]},sample[3]});
    if(!src.eof() || src.gcount()) throw std::runtime_error("Truncated sample");
    const auto all_h0_samples = CPassiveComm::Allgatherv(part,nullptr,workers.comm);
    if(all_h0_samples.size()!=88126 || wall.vertex_ids.size()!=128301 || wall.triangles.size()!=255987)
      throw std::runtime_error("Wrong checkpoint");
    const auto alt=bl::WallVertexAltitudes(workers,working,wall);
    auto flat=all_h0_samples;
    for(auto& h:flat) h.h0=specs.front().h0;
    const auto a=bl::BuildBLWallFrame(wall,specs);
    const auto b=bl::BuildBLWallFrame(wall,specs,&flat,&alt);
    const auto c=bl::BuildBLWallFrame(wall,specs,&all_h0_samples,&alt);
    const auto uncapped=bl::BuildBLWallFrame(wall,specs,&all_h0_samples);
    if (std::tie(a.normal,a.growth_dir,a.tangent1,a.tangent2,a.k1,a.k2,a.t_raw,a.t_loc,a.h0_loc,
                 a.rows,a.miter_scale,a.crease_kind,a.crease_dir,a.vertex_spec)!=
        std::tie(b.normal,b.growth_dir,b.tangent1,b.tangent2,b.k1,b.k2,b.t_raw,b.t_loc,b.h0_loc,
                 b.rows,b.miter_scale,b.crease_kind,b.crease_dir,b.vertex_spec))
      throw std::runtime_error("Height provenance affects the wall frame");
    if(!workers.rank) {
      std::ofstream out(argv[4],std::ios::binary);
      out.exceptions(std::ios::badbit|std::ios::failbit);
      size_t capped=0;
      double fixed=0.,var=0.;
      for(size_t v=0;v<wall.vertex_ids.size();++v) {
        const auto id=wall.vertex_ids[v];
        const auto p=wall.coords[v];
        const auto& d=c.growth_dir[v];
        const auto& n=c.normal[v];
        const auto& plane=wall.plane_normal[v];
        const auto& normal=wall.cad_normal[v];
        std::array<double,30> row{double(id),p.x,p.y,p.z,double(wall.cad_has_diff[v]),
          normal[0],normal[1],normal[2],wall.cad_k1[v],wall.cad_k2[v],plane[0],plane[1],plane[2],
          n[0],n[1],n[2],d[0],d[1],d[2],c.k1[v],c.k2[v],c.miter_scale[v],c.h0_loc[v],c.t_raw[v],
          c.t_loc[v],c.rows[v],a.rows[v],uncapped.h0_loc[v],alt[v],double(c.vertex_spec[v])};
        if(Id(row[0])!=id || !(row[22]>=.0005 && row[22]<=.02)) throw std::runtime_error("Height or ID");
        out.write(reinterpret_cast<const char*>(row.data()),sizeof(row));
        fixed+=a.rows[v]; var+=c.rows[v]; capped+=c.h0_loc[v]!=uncapped.h0_loc[v];
      }
      out.close();
      std::cout << "WALL_FRAME matched_fixed=" << wall.vertex_ids.size() << " samples=" << all_h0_samples.size()
                << std::setprecision(17) << " avg_fixed=" << fixed/wall.vertex_ids.size()
                << " avg_local=" << var/wall.vertex_ids.size() << " affected_by_altitude=" << capped << std::endl;
    }
    receipt(workers,"wall",start);
