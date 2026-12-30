  {
    // Stretch a prism corner in one direction. Each incident triangle must
    // use every subdivision and the resulting volumes must sum exactly.
    const std::array<Point,4> xyz{{{0,0,0},{9,0,0},{0,1,0},{0,0,1}}};
    Children test;
    for (unsigned i=0;i<4;++i) {
      Lift v{{i,xyz[i],{1,0,0,1,0,1}}};
      if (i) v.p[i-1]=Cut::D;
      test.points.push_back(v);
    }
    Id last=0;
    for (Edge e : {Edge{1,2},Edge{1,3},Edge{0,1}}) {
      Cut c;
      c.ends=e;
      const double r=e[0]?82.:81.;
      c.rates.push_back({r,r});
      c.length=std::sqrt(r);
      c.place(last);
      test.split(e,c);
    }
    Id vol=0;
    std::set<unsigned> used;
    for (auto t:test.cells) {
      if (!(test.orient(t)>0)) throw std::runtime_error("Fold in test prism");
      vol+=test.orient(t);
      used.insert(t.begin(),t.end());
    }
    if (vol!=Id(1)<<60 || used.size()!=4+last || last<12) throw std::runtime_error("Incomplete test prism");
  }
