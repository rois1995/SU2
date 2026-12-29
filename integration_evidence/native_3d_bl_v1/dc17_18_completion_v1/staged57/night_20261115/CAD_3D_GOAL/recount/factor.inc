  const long double a=m.xx, b=m.xy, c=m.xz;
  const long double d=m.yy-b*(b/a), e=m.yz-b*(c/a), f=m.zz-c*(c/a);
  if (!(a>0 && d>0)) throw std::runtime_error("Nonpositive pivot in mean metric");
  const double det=static_cast<double>(a*d*(f-e*(e/d)));
  if (!(det>0)) throw std::runtime_error("Nonpositive mean metric determinant");
