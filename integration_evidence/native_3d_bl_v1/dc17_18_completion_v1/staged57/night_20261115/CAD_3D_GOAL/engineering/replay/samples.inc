    // Reconstruct the driver's original Allgatherv order, retaining every marker occurrence.
    std::ifstream src(path+"/height-"+event+"-"+std::to_string(workers.rank)+".bin",std::ios::binary);
    std::array<double,4> sample;
    std::vector<bl::WallH0Sample> part;
    while(src.read(reinterpret_cast<char*>(sample.data()),sizeof(sample)))
      part.push_back({{sample[0],sample[1],sample[2]},sample[3]});
    if(!src.eof() || src.gcount()) throw std::runtime_error("Truncated sample");
    const auto all_h0_samples = CPassiveComm::Allgatherv(part,nullptr,workers.comm);
