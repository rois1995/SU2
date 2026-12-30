    // Match the exact growth inputs even if reconstruction of the CAD normal differs in the last bit.
    std::ifstream pinned(argv[8]);
    std::string line;
    std::getline(pinned,line);
    double max_delta = 0.;
    const auto restore = [&](double& value,double expected) {
      if (!std::isfinite(expected) || std::abs(value-expected)>1.e-10*std::max(1.,std::abs(expected)))
        throw std::runtime_error("Different growth input");
      max_delta = std::max(max_delta,std::abs(value-expected));
      value=expected;
    };
    for (size_t i=0;i<wall.coords.size();++i) {
      if(!std::getline(pinned,line)) throw std::runtime_error("Short column list");
      std::replace(line.begin(),line.end(),',',' ');
      std::istringstream input(line);
      std::array<double,22> data{};
      for(auto& d:data) if (!(input>>d)) throw std::runtime_error("Incomplete column");
      const auto p=wall.coords[i];
      if(data[0]!=wall.vertex_ids[i] || p.x!=data[2] || p.y!=data[3] || p.z!=data[4] ||
         data[21]!=specs[frame.vertex_spec[i]].growth) throw std::runtime_error("Wall mismatch");
      restore(frame.h0_loc[i],data[10]);
      restore(frame.t_loc[i],data[12]);
      for(unsigned j=0;j<3;++j)restore(frame.growth_dir[i][j],data[17+j]);
      restore(frame.miter_scale[i],data[20]);
    }
    if (std::getline(pinned,line)) throw std::runtime_error("Long column list");
    if (!workers.rank) std::cout << "BL_PIN largest_difference=" << std::setprecision(17) << max_delta << std::endl;
