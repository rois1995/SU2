  // Isolated inputs from the disk enumeration, applied only in this private executable.
  {
    std::ifstream input("proposals.dat");
    input.exceptions(std::ios::badbit | std::ios::failbit);
    using Tet = std::array<Id,4>;
    using Wall = std::array<Id,3>;
    const auto sorted = [](auto v) {
      std::sort(v.begin(),v.end());
      return v;
    };
    const auto read = [&](auto& v) { for (auto& i : v) input >> i; };
    const auto edges = [&](const std::set<Wall>& faces) {
      std::set<SurfaceEdge> e;
      for (const auto& f : faces)
        for (size_t j=0; j<3; ++j) e.insert(EdgeOf(f[j],f[(j+1)%3]));
      return e;
    };
    size_t n, installed = 0;
    input >> n;
    if ((n != 3 && n != 2) || !index_) throw std::runtime_error("Rim inputs or contact index missing.");
    for (size_t ordinal=0; ordinal<n; ++ordinal) {
      int tag, fid;
      size_t old_count,new_count,remove_count,add_count;
      input >> tag >> fid >> old_count >> new_count >> remove_count >> add_count;
      if (old_count > SU2Native3D::MaximumCavityCells || new_count > SU2Native3D::MaximumReplacementCells ||
          !remove_count || remove_count>old_count*4 || remove_count!=add_count)
        throw std::runtime_error("Unexpected disk dimensions.");
      std::set<Tet> old;
      for (size_t j=0; j<old_count; ++j) {
        Tet ids{};
        read(ids);
        old.insert(sorted(ids));
      }
      std::vector<Tet> fresh(new_count);
      for (auto& t : fresh) read(t);
      std::set<Wall> remove, new_keys;
      for (size_t j=0; j<remove_count; ++j) {
        Wall ids{};
        read(ids);
        remove.insert(sorted(ids));
      }
      std::vector<Wall> add(add_count);
      for (auto& w : add) {
        read(w);
        new_keys.insert(sorted(w));
      }
      std::vector<Slot> star;
      std::map<Id,Node> nodes;
      std::vector<SurfaceFace> best_surf;
      std::map<Wall,Id> source;
      std::set<int> supports;
      for (Slot slot=0; slot<mesh_.cells_.size(); ++slot) {
        const auto& row = mesh_.cells_[slot];
        if (!row.live) continue;
        Tet t{};
        for (int j=0; j<4; ++j) t[j]=mesh_.points_[row.vertices[j]].node.id;
        if (!old.count(sorted(t))) continue;
        star.push_back(slot);
        for (unsigned j=0; j<4; ++j) {
          nodes.emplace(t[j],mesh_.points_[row.vertices[j]].node);
          if (row.neighbors[j] == Border) throw std::runtime_error("Partial star.");
          if (row.neighbors[j] != Physical) continue;
          const auto f = mesh_.SurfaceFaceAt({slot,j});
          if (remove.count(sorted(f.v))) {
            source.emplace(sorted(f.v),f.facet);
            supports.insert(geometry_.CADFaceForFacet(f.facet));
          } else best_surf.push_back(f);
        }
      }
      if (star.size()!=old_count || source.size()!=remove_count || new_keys.size()!=add_count)
        throw std::runtime_error("Wrong cavity or face count.");
      std::cout << "CAD_RIM tag=" << tag << " fid=" << fid << " cells=" << star.size()
                << " fresh=" << new_count << " supports=";
      for (int s : supports) std::cout << s << ',';
      if (supports != std::set<int>{fid}) {
        std::cout << " reason=mixed_support" << std::endl;
        continue;
      }
      const auto new_edges = edges(new_keys);
      bool locked = false;
      for (const auto& e : edges(remove))
        if (!new_edges.count(e) &&
            (geometry_.Feature(e) || geometry_.FrozenSeamEdge(e) || geometry_.FindTrace(e))) locked=true;
      if (locked) {
        std::cout << " reason=protected_edge" << std::endl;
        continue;
      }
      double min_dot=1, max_d=0;
      bool ok=true;
      for (const auto& w : add) {
        Id facet = 0;
        size_t common = 0;
        for (const auto& s : source) {
          size_t overlap=0;
          for (auto v : w) overlap += std::count(s.first.begin(),s.first.end(),v);
          if (overlap>common) { facet=s.second; common=overlap; }
        }
        const auto a=nodes.at(w[0]).p, b=nodes.at(w[1]).p, c=nodes.at(w[2]).p;
        bool trim=false, inside=false;
        const double dot = CADTriSignedDot(geometry_,fid,geometry_.CADFaceNormalSign(fid),a,b,c,inside,nullptr);
        const double d = CADTriDefect7Pt(geometry_,fid,a,b,c,trim,nullptr);
        min_dot=std::min(min_dot,dot);
        max_d=std::max(max_d,d);
        ok = ok && common>=1 && trim && inside && dot>.05 && d<=geometry_.Tolerance(facet);
        best_surf.push_back({w,facet});
      }
      std::cout << " min_signed=" << min_dot << " worst=" << max_d;
      if (!ok) {
        std::cout << " reason=trim_distance_or_orientation" << std::endl;
        continue;
      }
      std::vector<Cell> best_cells;
      for (const auto& t : fresh) {
        Cell c;
        c.id=star.size()+best_cells.size();
        for (size_t j=0;j<4;++j) c.v[j]=nodes.at(t[j]);
        const auto& v=c.v;
        if (SU2Native3D::Orientation(v[0].p,v[1].p,v[2].p,v[3].p)<=0)
          throw std::runtime_error("Wrong new tet winding.");
        best_cells.push_back(c);
      }
// PRODUCTION TRANSACTION
          ++installed;
        }
      }
      std::cout << " refusal=" << int(refusal) << std::endl;
      transaction.Undo();
    }
    return installed;
  }
