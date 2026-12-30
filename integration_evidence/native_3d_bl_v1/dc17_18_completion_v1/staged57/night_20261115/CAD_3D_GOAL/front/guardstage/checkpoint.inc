  if (!world.rank) {
    std::cout << "BL_JOIN center=" << center.size() << " active=" << active.size()
              << " stars=" << incident.size() << " variables=" << x.size() << std::endl;
    // Private experiment. Reconstruct the entire ordered system without another growth run.
    std::ofstream out("stars.bin", std::ios::binary);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    const auto write = [&](const auto& value) {
      static_assert(sizeof(value) == 8);
      out.write(reinterpret_cast<const char*>(&value), 8);
    };
    write(uint64_t(2));
    write(uint64_t(x.size()));
    write(uint64_t(incident.size()));
    write(phase.first_cap);
    write(uint64_t(chords.size()));
    for (const auto& v : solver.variables) {
      write(v.id);
      const auto site = phase.sites.find(v.id);
      write(site == phase.sites.end() ? uint64_t(-1) : uint64_t(site->second.column));
      write(uint64_t(skin.id_to_index.count(v.id)));
      write(v.start.x);
      write(v.start.y);
      write(v.start.z);
      for (auto a : v.axis) write(a);
      write(v.scale);
    }
    for (size_t t = 0; t < incident.size(); ++t) {
      write(incident[t].cell.id);
      for (auto v : solver.bounds[t].site) write(uint64_t(v));
      write(uint64_t(incident[t].layer));
      write(incident[t].ratio);
      write(solver.bounds[t].ratio);
    }
    for (auto v : chords) {
      write(uint64_t(index.at(v)));
      write(uint64_t(index.at(v + 1)));
    }
    out.close();
  }
