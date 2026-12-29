  if (bl_diag_on) {
    auto plane=[](Id cid,Id point,Vec3 v,double b) {
      clearance::Plane p{cid,{point,10,11,12},{},b};
      p.gradient[0]=v;
      return p;
    };
    // Two coupled constraints, a weaker duplicate, a second free component and an infeasible pair.
    std::vector<clearance::Plane> rows{
        plane(3,0,{1.,0.,0.},.5),plane(2,0,{-.6,.8,0.},1.),plane(1,0,{1.,0.,0.},1.),
        plane(4,1,{0.,1.,0.},3.),plane(5,2,{-1.,0.,0.},1.),plane(6,2,{1.,0.,0.},1.)};
    size_t count=0,failed=0,pivots=0;
    const auto x=clearance::Solve(rows,count,failed,pivots);
    if (count!=3 || failed!=1 || x.size()!=2 || Norm(Sub(x.at(0),Vec3{1.,2.,0.}))>1.e-13 ||
        x.at(1)!=Vec3{0.,3.,0.}) throw std::logic_error("Coupled displacement");
    // Contact on x+y is released when the other two constraints bind.
    const double h=std::sqrt(.5);
    rows={plane(1,0,{h,h,0.},1.1),plane(2,0,{1.,0.,0.},1.),plane(3,0,{0.,1.,0.},1.)};
    count=failed=pivots=0;
    const auto y=clearance::Solve(rows,count,failed,pivots);
    if (count!=1 || failed || pivots!=4 || Norm(Sub(y.at(0),Vec3{1.,1.,0.}))>1.e-13)
      throw std::logic_error("Release constraint");
    std::cout << "CONTACT_CONTROL rank=" << world.rank << " release=1 conflict=1" << std::endl;
  }
