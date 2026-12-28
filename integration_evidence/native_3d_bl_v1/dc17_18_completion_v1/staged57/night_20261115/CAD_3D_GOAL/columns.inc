      if (control.timings && workers.rank == 0) {
        const auto nominal = bl::BuildBLWallFrame(wall, specs);
        const auto sampled = bl::BuildBLWallFrame(wall, specs, &all_h0_samples);
        std::ofstream out("columns.csv");
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out << "wall,front,x,y,z,nominal,pred_fixed,pred_sampled,pred_actual,h0_no_altitude,h0,altitude,"
               "target_T,layers,top_x,top_y,top_z,dx,dy,dz,miter,growth\n" << std::setprecision(17);
        for (size_t i = 0; i < wall.vertex_ids.size(); ++i) {
          const auto& p = wall.coords[i];
          const auto& q = ms.extrusion.outer_skin.coords.at(i);
          const auto& direction = frame.growth_dir.at(i);
          out << wall.vertex_ids[i] << ',' << ms.extrusion.outer_skin.vertex_ids.at(i) << ','
              << p.x << ',' << p.y << ',' << p.z << ',' << nominal.h0_loc[i] << ',' << nominal.rows[i] << ','
              << sampled.rows[i] << ',' << frame.rows[i] << ',' << sampled.h0_loc[i] << ',' << frame.h0_loc[i] << ','
              << (wall_vol_alt_cap.empty() ? -1. : wall_vol_alt_cap.at(i)) << ',' << frame.t_loc[i] << ','
              << unsigned(ms.extrusion.vertex_layers.at(i)) << ',' << q.x << ',' << q.y << ',' << q.z << ','
              << direction[0] << ',' << direction[1] << ',' << direction[2] << ',' << frame.miter_scale[i] << ','
              << specs[frame.vertex_spec[i]].growth << '\n';
        }
        out.close();
        std::ofstream samples("source.csv");
        samples.exceptions(std::ios::failbit | std::ios::badbit);
        samples << "x,y,z,h0\n" << std::setprecision(17);
        for (const auto& s : all_h0_samples)
          samples << s.p.x << ',' << s.p.y << ',' << s.p.z << ',' << s.h0 << '\n';
        samples.close();
        std::ofstream tris("triangles.csv");
        tris.exceptions(std::ios::failbit | std::ios::badbit);
        for (const auto& f : wall.triangles) tris << f[0] << ',' << f[1] << ',' << f[2] << '\n';
        tris.close();
      }
