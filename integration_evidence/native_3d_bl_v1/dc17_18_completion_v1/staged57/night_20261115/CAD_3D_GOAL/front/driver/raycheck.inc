    if (!world.rank) {
      struct Line {
        unsigned last = 0, count = 0;
        double depth = 0., radius = 0., h = 0.;
      };
      struct Stats {
        size_t active = 0, births = 0, sites = 0, reversed = 0;
        double height = 0., displacement = 0., radius = 0., chord = std::numeric_limits<double>::max();
      };
      std::map<unsigned, Stats> rows;
      std::map<unsigned, Line> line;
      size_t extras = 0, births = 0;
      for (auto& entry : study::rays) {
        const auto id = entry.first;
        const auto& r = entry.second;
        const auto& s = phase.sites.at(id);
        const auto v = s.column;
        auto& p = line[v];
        const unsigned k = study::level.at(id - study::first);
        auto& row = rows[k];
        if (!r.j) {
          if (!p.last) {
            if (k < 2 || k != res.released.at(v)) throw std::logic_error("Incorrect birth level");
            p.h = frame.h0_loc.at(v);
            for (unsigned j = 1; j < k; ++j) {
              p.depth += ColumnStep(p.h, frame.t_loc[v] - p.depth);
              p.h *= specs[frame.vertex_spec[v]].growth;
            }
          } else {
            if (k != p.last + 1) throw std::logic_error("Missing fan level");
            p.h *= specs[frame.vertex_spec[v]].growth;
          }
          const auto change = ColumnStep(p.h, frame.t_loc[v] - p.depth);
          p.depth += change;
          p.radius += change;
          if (!(change > 0.) || r.n < p.count) throw std::logic_error("Invalid angular advance");
          ++row.active;
          row.births += r.n - p.count;
          births += r.n - p.count;
          extras += r.n;
          p.count = r.n;
          p.last = k;
        } else {
          const auto& prev = study::rays.at(id - 1);
          const auto& site = phase.sites.at(id - 1);
          if (prev.j + 1 != r.j || site.column != v) throw std::logic_error("Non-contiguous arc");
          const auto chord = Sub(s.p, site.p);
          const auto factor = Dot(Sub(r.p, prev.p), chord) / Dot(chord, chord);
          if (!std::isfinite(factor)) throw std::logic_error("Undefined angular chord");
          row.chord = std::min(row.chord, factor);
          row.reversed += factor <= 0.;
        }
        if (p.h != s.step || p.radius != r.radius || p.last != k || p.count != r.n)
          throw std::logic_error("Inconsistent inherited growth");
        ++row.sites;
        const auto dx = Sub(r.p, r.center);
        const auto error = std::abs(Dot(dx,s.normal) - p.radius);
        const auto scale = Norm(Sub(r.center, Point{})) + Norm(dx);
        if (!(error <= 128. * std::numeric_limits<double>::epsilon() * scale))
          throw std::logic_error("Loss of prescribed angular offset");
        row.height = std::max(row.height, error / p.h);
        row.displacement = std::max(row.displacement, Norm(Sub(r.p,s.p)) / p.h);
        row.radius = std::max(row.radius, Norm(dx) / p.radius);
      }
      if (extras != res.extra_sites || births + nv != res.outer_skin.coords.size())
        throw std::logic_error("Incorrect angular point count");
      for (const auto& pair : line)
        if (pair.second.last != res.vertex_layers.at(pair.first) || pair.second.depth != height_so_far[pair.first])
          throw std::logic_error("Incomplete angular line");
      std::ofstream out("rays.csv");
      out.exceptions(std::ios::failbit | std::ios::badbit);
      out << std::setprecision(17)
          << "k,columns,lines_born,sites,max_axial_error_h,max_slide_h,max_radius_ratio,min_chord_ratio,reversed\n";
      for (const auto& pair : rows) {
        const auto& r = pair.second;
        out << pair.first << ',' << r.active << ',' << r.births << ',' << r.sites << ',' << r.height << ','
            << r.displacement << ',' << r.radius << ',' << r.chord << ',' << r.reversed << '\n';
      }
      out.close();
    }
