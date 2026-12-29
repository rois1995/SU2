  std::shared_ptr<const SU2NativeCAD::CADModel3D> model;
  std::vector<BLWallSpec> specs;
  std::vector<WallH0Sample> samples;
  struct FrameData {
    Id id;
    double altitude;
    Vector plane,cad;
    double k1,k2;
    unsigned diff;
    int chart;
    double u,v;
  };
  std::vector<FrameData> data;
  void readFrame() {
    std::ifstream in("frame.dat");
    if(!in) return;
    in.exceptions(std::ios::failbit|std::ios::badbit);
    std::string file,unit;
    unsigned n,m;
    in>>file>>unit>>n>>m;
    model=SU2NativeCAD::CADModel3D::Load(file,unit);
    if(!model || !n || !m) throw std::runtime_error("Invalid model or sample count");
    specs.resize(n);
    for(auto& spec:specs)
      in>>spec.marker>>spec.h0>>spec.growth>>spec.thickness>>spec.hgrad>>spec.crease_angle_deg
        >>spec.hmin>>spec.hmax>>spec.hausd>>spec.h0_max;
    samples.resize(m);
    for(auto& s:samples) in>>s.p.x>>s.p.y>>s.p.z>>s.h0;
    data.resize(sites.size());
    for(auto& d:data)
      in>>d.id>>d.altitude>>d.plane[0]>>d.plane[1]>>d.plane[2]>>d.cad[0]>>d.cad[1]>>d.cad[2]
        >>d.k1>>d.k2>>d.diff>>d.chart>>d.u>>d.v;
  }

  // Rebuild from the actual coordinates, samples and charts. Keep volume altitudes as independent inputs.
  void wallFrame(const std::string& tag) const {
    if(!model) return;
    WallSurfaceMesh wall;
    std::vector<unsigned> active,rank(sites.size(),UINT_MAX);
    std::vector<double> alt;
    for(unsigned a=0;a<sites.size();++a) if(!star[a].empty()) {
      rank[a]=active.size();
      active.push_back(a);
      const auto& d=data[a];
      wall.vertex_ids.push_back(d.id);
      wall.coords.push_back(x(a));
      alt.push_back(d.altitude);
      wall.plane_normal.push_back(d.plane);
      wall.cad_normal.push_back(d.cad);
      wall.cad_k1.push_back(d.k1);
      wall.cad_k2.push_back(d.k2);
      wall.cad_has_diff.push_back(d.diff);
    }
    for(const auto& f:faces) if(f.t!=Panel{}) {
      const auto t=f.t;
      wall.triangles.push_back({rank[t[0]],rank[t[1]],rank[t[2]]});
      wall.tri_spec.push_back(specs.size()==1 ? 0:f.patch);
    }
    wall.BuildIndex();
    const auto fixed=BuildBLWallFrame(wall,specs);
    auto copies=samples;
    for(auto& s:copies) s.h0=specs[0].h0;
    const auto equal=BuildBLWallFrame(wall,specs,&copies,&alt);
    if(fixed.h0_loc!=equal.h0_loc || fixed.growth_dir!=equal.growth_dir || fixed.miter_scale!=equal.miter_scale ||
       fixed.t_loc!=equal.t_loc || fixed.rows!=equal.rows || fixed.k1!=equal.k1 || fixed.k2!=equal.k2)
      throw std::logic_error("Fixed and equivalent fields disagree");
    const auto actual=BuildBLWallFrame(wall,specs,&samples,&alt);
    std::ofstream out(tag+".csv");
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out<<std::setprecision(17);
    for(unsigned i=0;i<active.size();++i) {
      auto a=active[i];
      auto p=x(a);
      out<<a<<','<<data[a].id<<','<<p.x<<','<<p.y<<','<<p.z<<','<<actual.h0_loc[i]<<','<<actual.t_loc[i];
      for(auto d:actual.growth_dir[i]) out<<','<<d;
      auto m=sites[a].m;
      out<<','<<actual.miter_scale[i]<<','<<m.xx<<','<<m.xy<<','<<m.xz<<','<<m.yy<<','<<m.yz<<','<<m.zz
         <<','<<fixed.t_loc[i]<<','<<actual.t_raw[i]<<','<<int(actual.crease_kind[i])<<'\n';
    }
    out.close();
    std::cout<<tag<<" points="<<active.size()<<" triangles="<<wall.triangles.size()
             <<" concave="<<actual.concave_crease_vertices<<" equivalent=1 gap="<<actual.gap_limited_vertices<<" corner="<<actual.corner_limited_vertices
             <<" curvature="<<actual.curvature_limited_vertices<<std::endl;
  }
