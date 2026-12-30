    // Measure separately what the width and propagation constraints change.
    if (!SU2_MPI::GetRank()) {
      size_t possible = 0, delayed = 0, early = 0, short_arc = 0, kept = 0;
      std::ofstream out("opening.csv");
      out.exceptions(std::ios::failbit | std::ios::badbit);
      out << "v,station,first,reach,cut,support,room,required,stopped\n" << std::setprecision(17);
      for (size_t v = 0; v < n; ++v) {
        const auto i = layout.line[v];
        if (i == UINT32_MAX || result.vertex_layers[v] < 2) continue;
        if (v < wall.plane_normal.size() && Norm(wall.plane_normal[v]) > .5) continue;
        const auto& arc = layout.sector[i];
        if (reach[v] * arc.opening < 1.) continue;
        ++possible;
        double height = 0., h = First(v);
        unsigned first = 0, eligible = 0;
        for (unsigned k = 1; k <= result.vertex_layers[v]; ++k) {
          const double next = height + ColumnStep(h, frame.t_loc[v] - height);
          if (k > 1 && next * arc.opening >= 1.) {
            if (!first) first = k;
            const auto r = reach[v] - height;
            if (!eligible && r * arc.opening >= 1. && r <= distance[v] / Support(v)) {
              eligible = k;
              if (height != cut[v]) throw std::logic_error("Skipped admissible split.");
            }
          }
          h *= specs[frame.vertex_spec[v]].growth;
          height = next;
        }
        if (!first || bool(eligible) != bool(open[v]) || height != reach[v])
          throw std::logic_error("Split support accounting.");
        kept += eligible != 0;
        delayed += eligible > first;
        const bool ended = study::reason.at(v) > 1;
        if (ended && open[v]) throw std::logic_error("Opening on a blocked end.");
        early += ended;
        short_arc += !ended && !open[v];
        out << wall.vertex_ids[v] << ',' << eligible << ',' << first << ',' << reach[v] << ',' << cut[v]
            << ',' << Support(v) << ',' << distance[v] << ',' << 1. / arc.opening << ',' << ended << '\n';
      }
      out.close();
      std::cout << "BL_SUPPORT candidates=" << possible << " stopped=" << early << " short=" << short_arc
                << " kept=" << kept << " delayed=" << delayed << std::endl;
    }
