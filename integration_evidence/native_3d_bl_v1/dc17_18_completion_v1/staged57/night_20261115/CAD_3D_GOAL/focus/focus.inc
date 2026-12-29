    const auto entry=world.seconds();
    std::ifstream limits("limits.txt");
    size_t limit=0;
    for(int r=0;r<=world.rank;++r)
      if(!(limits>>limit)) throw std::runtime_error("Missing initial volume budget");
    for(const auto& item:cells) {
      if(item.first>max_cell) throw std::runtime_error("Cell bound");
      for(const auto& v:item.second.cell.v) if(v.id>max_point) throw std::runtime_error("Point bound");
    }
    const bool shift=std::getenv("SHIFT")!=nullptr;
    bl::FixedFaces fixed;
    std::ifstream in("fixed.txt");
    size_t count;
    if(!(in>>count) || !count) throw std::runtime_error("No interface");
    for(size_t i=0;i<count;++i) {
      std::array<Id,3> f;
      if(!(in>>f[0]>>f[1]>>f[2]) || !(f[0]<f[1] && f[1]<f[2]) || !fixed.insert(f).second)
        throw std::runtime_error("Invalid interface");
    }
    bl::MemoryBudget budget{size_t(16384)<<20, count*(sizeof(bl::FixedFaces::value_type)+4*sizeof(void*)),
                            sizeof(Owned::value_type)+4*sizeof(void*)};
    if(shift) {
      for(unsigned k=0;k<bl::FocusShiftRounds;++k) {
        const auto stats=bl::FocusBorders(world,cells,budget,true,SIZE_MAX,true,false,false,fixed);
        std::cout << "PULL rank=" << world.rank << " round=" << k << " pulled=" << stats.pull
                  << " long=" << stats.long_marked << " out=" << stats.shift.sent
                  << " in=" << stats.shift.received << " seconds=" << world.seconds()-entry << std::endl;
      }
      if(!bl::WriteBLFreeBase(world,"../shifted.bin",base,err)) throw std::runtime_error(err);
    }
    if(cells.size()>limit) throw std::runtime_error("Ownership exceeds H8 budget");
