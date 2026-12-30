void CheckMotion(World& world) {
  using namespace rows::equilibrium;
  {
    BLWallFrame frame;
    frame.growth_dir = {{0.,0.,1.}};
    frame.vertex_spec = {0};
    frame.h0_loc = {.01};
    frame.miter_scale = {2.};
    frame.t_loc = {1.};
    WallSurfaceMesh wall;
    wall.coords = {Point{}};
    BLExtrusionResult x;
    x.vertex_layers = {3};
    x.released = {3};
    study::first = 0;
    study::level = {0,1,2,3,3};
    study::rays[3].axis = study::rays[4].axis = {1.,0.,0.};
    BLWallSpec s;
    s.growth = 1.2;
    rows::March audit;
    audit.Init(1,{s});
    audit.See(wall,frame,x,0,{1,{0.,0.,.02}});
    audit.See(wall,frame,x,0,{2,{0.,0.,.044}});
    audit.See(wall,frame,x,0,{3,{.0144,.001,.044}});
    if (audit.marks[0] != 7 || audit.errors[0].scale > 1. || audit.errors[1].scale > 1.)
      throw std::logic_error("Missed station or incorrect inherited increment");
    audit.See(wall,frame,x,0,{4,{.01,.001,.044}});
    if (!(audit.errors[1].relative > .30 && audit.errors[1].scale > 128.))
      throw std::logic_error("Undetected reset of a BL branch");
    study::rays.clear();
    study::level.clear();
  }
  OwnedCell row;
  row.sensor_present = true;
  row.cell.id = 8;
  row.cell.v = {Node{1,{0.,0.,0.}}, Node{2,{2.2,0.,0.}}, Node{3,{.17,.8,0.}}, Node{4,{1.39,.36,.004}}};
  for (unsigned i = 0; i < 4; ++i) row.sensor[i] = {1.+i*.07,.04,-.05,1.3,-.03,1.7};
  for (unsigned i = 0; i < 4; ++i) {
    Score start;
    rows::equilibrium::Direction dir;
    start.Count(row,i,&dir);
    if (!start.strict.q || !start.strict.jac || !start.strict.large) throw std::logic_error("Inactive motion test");
    for (unsigned j = 0; j < 3; ++j) {
      auto a = row, b = row;
      Vec3 d{};
      d[j] = 1.e-7;
      a.cell.v[i].p = Add(row.cell.v[i].p, d);
      b.cell.v[i].p = Add(row.cell.v[i].p, Scale(d,-1.));
      Score upper, lower;
      upper.Count(a,i,nullptr);
      lower.Count(b,i,nullptr);
      const auto finite = (upper.cost-lower.cost)/(2.*d[j]);
      if (!(std::abs(finite-dir.gradient[j]) < 1.e-5 * std::max(1.,std::abs(finite))))
        throw std::logic_error("BL motion derivative");
    }
  }

  // A second incidence on a different rank can fix the only free corner.
  row.sensor = {};
  row.cell.v[1].p.x = 1.;
  row.cell.v[3].p.x = .33;
  for (bool pin : {false,true}) {
    Stars motion;
    if (!world.rank) motion.needed = {1,2,3,4};
    motion.Prepare(world,.004);
    std::array<Vec3,4> axes{};
    axes[3] = {1.,0.,0.};
    if (!world.rank) motion.Route(row,2,.15,axes,7);
    if (world.rank == world.size-1) {
      auto neighbor = row;
      neighbor.cell.id++;
      std::swap(neighbor.cell.v[1], neighbor.cell.v[2]);
      neighbor.cell.v[0] = {5,{0.,0.,1.}};
      if (pin) neighbor.physical[0].present = true;
      if (!IsPositiveTet(neighbor.cell.v[0].p,neighbor.cell.v[1].p,neighbor.cell.v[2].p,neighbor.cell.v[3].p))
        throw std::logic_error("Invalid BL motion test");
      motion.Route(neighbor,4,1.,{},7);
    }
    motion.Solve(world);
    const auto now = motion.Current(row.cell.v[3]);
    if (now.x != row.cell.v[3].p.x || (pin ? now.z != .004 : !(now.z > .004)))
      throw std::logic_error("BL tangent or cross-owner constraint");
  }
  if (!world.rank) std::cout << "BL_CONTROL gradient=12 tangent=1 remote_pin=1 stations=3 reset_detected=1" << std::endl;
}
