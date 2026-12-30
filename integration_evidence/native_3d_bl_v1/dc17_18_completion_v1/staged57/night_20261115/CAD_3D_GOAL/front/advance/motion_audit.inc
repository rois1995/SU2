    size_t adjusted = 0;
    double drift = 0., reach = 0.;
    std::vector<uint64_t> signatures;
    for (size_t v=0; v<nv; ++v) {
      if (!step_active[v] || wall_dx[v]==prescribed[v]) continue;
      if (layer==1 || anchored[v] || !actual_step[v] || collides(v,cand_top[v]))
        throw std::logic_error("Invalid tangential support");
      const auto dx=Sub(cand_top[v],front.coords[v]);
      const auto deviation=Sub(dx,prescribed[v]);
      const double scale=Norm(Sub(cand_top[v],Point{}))+Norm(Sub(front.coords[v],Point{}))+Norm(prescribed[v]);
      const double limit=128.*std::numeric_limits<double>::epsilon()*scale;
      const double shifted=Norm(deviation), error=std::abs(Dot(deviation,frame.growth_dir[v]));
      if (!(error <= limit && shifted <= actual_step[v]+limit)) throw std::logic_error("BL projected increment");
      drift=std::max(drift,error);
      reach=std::max(reach,shifted/actual_step[v]);
      const auto pos=pid_to_local.find(wall.vertex_ids[v]);
      if (pos!=pid_to_local.end() && du[pos->second]!=wall_dx[v]) throw std::logic_error("Different exterior shift");
      signatures.push_back(new_ids[v]);
      for (double d:dx) {
        uint64_t bits;
        std::memcpy(&bits,&d,sizeof(bits));
        signatures.push_back(bits);
      }
      ++adjusted;
    }
    if (world.size>1) {
      auto canonical=signatures;
      CPassiveComm::Bcast(canonical,0,world.comm);
      if (world.reduce<unsigned>(canonical!=signatures,CPassiveComm::Op::MAX)) throw std::logic_error("MPI wall shift");
    }
    if (!world.rank) shifts << layer << ',' << adjusted << ',' << drift << ',' << reach << '\n';
