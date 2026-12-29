    if (workers.rank==0) {
      const auto fixed=bl::BuildBLWallFrame(wall,specs);
      std::ofstream out("plan-"+path.substr(path.rfind('/')+1)+".csv");
      out.exceptions(std::ios::failbit|std::ios::badbit);
      out << std::setprecision(17) << "id,x,y,z,alt,fixed_T,h0,T,miter,dx,dy,dz,diff\n";
      for (size_t i=0;i<wall.coords.size();i++) {
        const auto& p=wall.coords[i];
        out << wall.vertex_ids[i] << ',' << p.x << ',' << p.y << ',' << p.z << ',' << altitudes[i]
            << ',' << fixed.t_loc[i] << ',' << frame.h0_loc[i] << ',' << frame.t_loc[i] << ',' << frame.miter_scale[i];
        for (const auto d:frame.growth_dir[i]) out << ',' << d;
        out << ',' << int(wall.cad_has_diff[i]) << '\n';
      }
      out.close();
    }
