        std::ofstream markers("panels-" + event + ".csv");
        markers.exceptions(std::ios::badbit | std::ios::failbit);
        for (auto index : wall.tri_spec) markers << index << '\n';
        markers.close();
        std::ofstream names("markers-" + event + ".csv");
        names.exceptions(std::ios::badbit | std::ios::failbit);
        for (const auto& spec : specs)
          names << spec.marker << ',' << spec.thickness << ',' << spec.hausd << '\n';
        names.close();
        if (samples && std::all_of(specs.begin(), specs.end(), [&](const auto& spec) { return spec.h0 == specs.front().h0; })) {
          auto constant = all_h0_samples;
          for (auto& sample : constant) sample.h0 = specs.front().h0;
          const auto same = bl::BuildBLWallFrame(wall, specs, &constant, &altitudes);
          const bool equal = nominal.h0_loc == same.h0_loc && nominal.growth_dir == same.growth_dir &&
            nominal.normal == same.normal && nominal.t_loc == same.t_loc && nominal.miter_scale == same.miter_scale &&
            nominal.rows == same.rows && nominal.ridges == same.ridges && nominal.rim == same.rim &&
            nominal.crease_dir == same.crease_dir && nominal.crease_kind == same.crease_kind &&
            nominal.vertex_spec == same.vertex_spec && nominal.tangent1 == same.tangent1 && nominal.tangent2 == same.tangent2;
          std::cout << "WALL_PLANS event=" << event << " equal=" << equal << " sites=" << nominal.rows.size()
                    << " samples=" << constant.size() << std::endl;
        }
