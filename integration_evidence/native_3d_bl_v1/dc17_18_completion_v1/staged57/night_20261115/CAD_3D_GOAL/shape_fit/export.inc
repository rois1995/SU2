      const auto current=bl::BuildBLWallFrame(wall,specs);
      if (frame.h0_loc!=prior.h0_loc || frame.miter_scale!=prior.miter_scale || frame.normal!=prior.normal ||
          frame.growth_dir!=prior.growth_dir || frame.crease_kind!=prior.crease_kind || frame.tangent1!=prior.tangent1 ||
          frame.tangent2!=prior.tangent2 || current.h0_loc!=fixed.h0_loc || frame.k1!=current.k1 || frame.k2!=current.k2)
        throw std::logic_error("Changed first heights, directions or curvature dependence on height");
      std::ofstream output("frames.csv");
      output.exceptions(std::ios::failbit|std::ios::badbit);
      output << "id,kind,old_k1,old_k2,old_raw,old_T,old_rows,old_nominal,k1,k2,raw,T,rows,nominal_rows,nominal_T,"
                "nx,ny,nz,px,py,pz,cad_nx,cad_ny,cad_nz,cad_k1,cad_k2\n" << std::setprecision(17);
      size_t changed=0;
      for (size_t i=0;i<wall.coords.size();++i) {
        changed+=frame.t_loc[i]!=prior.t_loc[i];
        output << wall.vertex_ids[i] << ',' << int(frame.crease_kind[i])
               << ',' << prior.k1[i] << ',' << prior.k2[i] << ',' << prior.t_raw[i] << ',' << prior.t_loc[i] << ',' << prior.rows[i] << ',' << fixed.rows[i]
               << ',' << frame.k1[i] << ',' << frame.k2[i] << ',' << frame.t_raw[i] << ',' << frame.t_loc[i] << ',' << frame.rows[i]
               << ',' << current.rows[i] << ',' << current.t_loc[i];
        for (auto v:frame.normal[i]) output << ',' << v;
        for (auto v:wall.plane_normal[i]) output << ',' << v;
        for (auto v:wall.cad_normal[i]) output << ',' << v;
        output << ',' << wall.cad_k1[i] << ',' << wall.cad_k2[i] << '\n';
      }
      output.close();
      std::cout << "WALL_FRAME fixed_equal=1 count=" << wall.coords.size() << " changed=" << changed
                << " curvature caps " << prior.curvature_limited_vertices << ' ' << frame.curvature_limited_vertices << std::endl;
