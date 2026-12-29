static void CheckDerivative() {
  const auto require = [](const NormalDerivative& fit, double hi, double lo) {
    const auto k = fit.PrincipalCurvatures();
    if (!(std::abs(k[0]-hi)<1.e-12 && std::abs(k[1]-lo)<1.e-12))
      throw std::logic_error("Incorrect principal curvatures");
  };
  require({},0,0);
  for (const double angle : {0.,1.e-7,.3,1.1,2.4}) {
    const double c=std::cos(angle),s=std::sin(angle);
    NormalDerivative fit,flat,single;
    // Rotate the directions and normal derivatives together with their basis.
    for (const auto& pair:std::array<Vec3,3>{{{1.,0.,0.},{-1.,1.e-7,0.},{1.e-7,1.,0.}}}) {
      const auto x=pair[0],y=pair[1];
      const double u=c*x-s*y,v=s*x+c*y;
      flat.Add(u,v,0.,0.);
      fit.Add(u,v,3*c*x+2*s*y,3*s*x-2*c*y);
    }
    require(fit,3.,-2.);
    require(flat,0.,0.);
    single.Add(c,s,-3*c,-3*s);
    single.Add(-c,-s,3*c,3*s);
    require(single,0.,-3.);
  }
}
