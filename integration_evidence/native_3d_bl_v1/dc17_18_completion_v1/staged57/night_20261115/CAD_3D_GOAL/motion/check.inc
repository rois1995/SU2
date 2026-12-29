  if (bl_diag_on) {
    std::array<Point,4> p{{{.1,0.,0.},{1.,.2,0.},{0.,1.4,.15},{-.1,.28,1.9}}};
    for (unsigned orientation = 0; orientation < 2; ++orientation) {
      if (orientation) std::swap(p[1],p[2]);
      for (const double tau : {0., .004, .2}) {
        const auto row = OuterClearance(p,tau);
        const auto r = TetHeightRatio(p[0],p[1],p[2],p[3]);
        if ((row.value > 0.) != (r > tau && !orientation)) throw std::logic_error("Motion sign");
        for (unsigned i = 0; i < 4; ++i) {
          for (unsigned j = 0; j < 3; ++j) {
            Vec3 step{};
            step[j] = 1.e-5;
            auto plus = p, minus = p;
            plus[i] = Add(p[i],step);
            minus[i] = Add(p[i],Scale(step,-1.));
            const double fd = (OuterClearance(plus,tau).value-OuterClearance(minus,tau).value)/(2.*step[j]);
            if (std::abs(fd-row.gradient[i][j]) > 1.e-8) throw std::logic_error("Motion derivative");
          }
        }
      }
    }
  }
