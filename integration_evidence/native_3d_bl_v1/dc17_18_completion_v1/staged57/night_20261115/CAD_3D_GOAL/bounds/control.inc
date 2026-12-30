namespace SU2NativeCAD {
void checkBox() {
  FaceRecord face;
  face.umax = face.vmax = 1.;
  size_t count = 0;
  for (int periodic : {0, 1, 2, 3}) {
    face.u_periodic = periodic & 1;
    face.v_periodic = periodic & 2;
    for (double c : {-.99, -.5, 0., .5, .99})
      for (double u : {0., .1, 1.})
        for (double v : {0., .8, 1.})
          for (double b0 : {-3., -.2, 0., .2, 3.})
            for (double b1 : {-2., -.1, 0., .1, 2.}) {
              double x = (b0 - c*b1)/(1.-c*c), y = (b1 - c*b0)/(1.-c*c);
              BoundNewtonStep(face, u, v, 1., c, 1., b0, b1, x, y);
              auto kkt = [](double z, double r, bool periodic) {
                if (!std::isfinite(z+r)) return false;
                if (periodic) return std::abs(r) < 1e-10;
                return z >= -1e-12 && z <= 1.+1e-12 && (z <= 1e-12 || r <= 1e-10) &&
                       (z >= 1.-1e-12 || r >= -1e-10);
              };
              if (!kkt(u+x, x+c*y-b0, face.u_periodic) || !kkt(v+y, c*x+y-b1, face.v_periodic))
                throw std::runtime_error("Box-constrained step fails KKT");
              ++count;
            }
  }
  std::cout << "box tests=" << count << std::endl;
}
}
