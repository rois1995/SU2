    // Private ledger. Native coordinates and decisions are read only.
    static unsigned calls = 0;
    const auto tag = std::to_string(++calls) + "-" + std::to_string(world.rank);
    std::ofstream phases("growth-" + tag + ".csv");
    phases.exceptions(std::ios::failbit | std::ios::badbit);
    phases << "layer,retry,field,n,checksum\n";
    const auto record = [&](unsigned layer, unsigned retry, const char* field, const auto& data) {
      using Entry = typename std::decay_t<decltype(data)>::value_type;
      static_assert(std::is_arithmetic_v<Entry> ||
                    ((std::is_same_v<Entry, Vec3> || std::is_same_v<Entry, Point>) && sizeof(Entry)==24));
      uint64_t value=14695981039346656037ULL;
      for (const auto& entry : data) {
        const auto* p = reinterpret_cast<const unsigned char*>(&entry);
        for (size_t j=0; j<sizeof(entry); ++j) value=(value^p[j])*1099511628211ULL;
      }
      phases << layer << ',' << retry << ',' << field << ',' << data.size() << ',' << value << '\n';
    };
    record(0,0,"wall",wall.vertex_ids);
    record(0,0,"normal",frame.normal);
    record(0,0,"direction",frame.growth_dir);
    record(0,0,"miter",frame.miter_scale);
    record(0,0,"height",frame.h0_loc);
    record(0,0,"thickness",frame.t_loc);
    record(0,0,"order",order);
    record(0,0,"local",local_pids);
    record(0,0,"coordinates",cur_pos);
    record(0,0,"constraints",is_fixed);
    record(0,0,"slip",slip_n);
    std::ofstream stops("stops-" + tag + ".csv");
    stops.exceptions(std::ios::failbit | std::ios::badbit);
    stops << "layer,retry,reason,id\n";
    const auto stopped = [&](unsigned layer, unsigned retry, char reason, const std::vector<uint8_t>& flags) {
      for (size_t j=0; j<flags.size(); ++j)
        if (flags[j]) stops << layer << ',' << retry << ',' << reason << ',' << wall.vertex_ids[j] << '\n';
    };
