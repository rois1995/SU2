    const auto start=world.seconds();
    constexpr size_t ceiling=size_t(19073)<<20;
    bl::MemoryBudget budget{ceiling,0,sizeof(Owned::value_type)+4*sizeof(void*)};
    size_t limit=0;
    std::ifstream caps("limits.txt");
    for (int i=0;i<=world.rank;++i)
      if (!(caps>>limit)) throw std::runtime_error("Missing H8 limit");
    for (unsigned round=0;round<bl::FocusShiftRounds;++round) {
      auto f=bl::FocusBorders(world,cells,budget,true,SIZE_MAX,true);
      std::cout << "focus rank=" << world.rank << " round=" << round << " bad=" << f.bad
                << " long=" << f.long_marked << " out=" << f.shift.sent << " in=" << f.shift.received
                << " cells=" << cells.size() << std::endl;
    }
    audit("shifted");
    {
      const auto meeting=bl::MeetBorderPoints(world,cells,budget);
      budget.Require(world,transfer_memory::Add(budget.OwnedBytes(cells.size()),meeting.Bytes(),
                                                bl::Mesh::ArrayBytes(cells.size())),"Outer work exceeds admission");
      if (cells.size()>limit) throw std::runtime_error("Focused cells exceed H8 allowance");
      bl::Mesh mesh(cells,true);
      mesh.MarkBorderSurface(meeting);
      mesh.Check();
      bl::CoreOptions opts;
      opts.cap_repair=true;
      opts.min_euclidean_tet_ratio=1./(50*5);
      opts.patch_only=opts.closure=opts.port1_split=true;
      const auto stats=mesh.RunPass(pids,limit,true,opts);
      mesh.Check();
      mesh.WriteBack(cells,cids);
      if (cells.size()>limit) throw std::runtime_error("Exceeded H8 cell budget");
      const auto& port=stats.port1;
      std::cout << "closure rank=" << world.rank << " cells=" << cells.size() << " limit=" << limit
                << " tried=" << port.split_tried << " split=" << port.split_done << " spoke=" << port.spoke
                << " positivity=" << port.positivity << " other=" << port.split_other
                << " physical=" << port.left_physical << " border=" << port.left_border
                << " blocked=" << port.left_blocked << " refused=" << port.left_refused
                << " swaps=" << stats.face_swaps << " moves=" << stats.moves
                << " time=" << world.seconds()-start << std::endl;
    }
