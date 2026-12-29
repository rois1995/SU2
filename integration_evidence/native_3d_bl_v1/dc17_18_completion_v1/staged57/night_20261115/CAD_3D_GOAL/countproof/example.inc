  // Over the small central panel z=40*k*u*(1-u). A planar envelope loses the remaining clearance.
  Net hump{};
  hump.box={0,Q,0,Q};
  for (int i=0;i<6;++i)
    for (int j=0;j<6;++j) hump.c[i][j]={20*i*k,20*j*k,2*i*(5-i)*k};
  for (I z : {105*k,111*k}) {
    const Target src{{P{40*k,40*k,z},P{60*k,40*k,z},P{40*k,60*k,z}},0};
    const Grid grid(100.);
    Atlas atlas(grid,tree,k);
    bool along=false;
    const auto bound=hump.error(false,along);
    assert(bound==12*k);
    atlas.Proxy(hump,bound,1);
    bool reloaded=false,proved=false;
    try {
      atlas.Forward(1,[&](size_t){ return src; },[&](size_t){ return 100*k; },[&]{
        assert(!reloaded && atlas.pending);
        reloaded=true;
        atlas.Tile(hump,true);
      });
      proved=true;
    } catch (Incomplete&) {}
    assert(reloaded && proved==(z==105*k));
  }
  std::cout<<"Curve, reserve, diagonals and trim controls passed"<<std::endl;
