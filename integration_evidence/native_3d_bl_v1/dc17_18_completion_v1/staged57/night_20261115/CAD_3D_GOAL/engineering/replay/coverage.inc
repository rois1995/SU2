        std::ofstream markers("panels.csv");
        markers.exceptions(std::ios::badbit | std::ios::failbit);
        for (auto index : wall.tri_spec) markers << index << '\n';
        markers.close();
        std::ofstream names("markers.csv");
        names.exceptions(std::ios::badbit | std::ios::failbit);
        for (const auto& spec : specs)
          names << spec.marker << ',' << spec.thickness << ',' << spec.hausd << '\n';
        names.close();
