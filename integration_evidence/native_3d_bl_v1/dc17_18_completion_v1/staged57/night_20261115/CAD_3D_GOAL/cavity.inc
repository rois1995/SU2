    // Keep every edited face and every neighbour which could be nearer to a recorded CAD sample.
    using Tri = std::array<Point,3>;
    struct Sample { Point p; double tol; };
    std::vector<Sample> samples;
    std::set<size_t> hit;
    for (const auto& name : {"witness","inverse"}) {
      for (int r=0; r<6; ++r) {
        std::ifstream in(std::string("../goal_join1/")+name+"-"+std::to_string(r)+".csv");
        std::string line;
        while (std::getline(in,line)) {
          std::replace(line.begin(),line.end(),',',' ');
          std::istringstream row(line);
          size_t i;
          if (std::string(name)=="inverse") {
            int face;
            Sample s;
            double d;
            if (!(row>>face>>s.tol>>d>>s.p.x>>s.p.y>>s.p.z>>i) || !(d>s.tol))
              throw std::runtime_error("Inverse observation");
            samples.push_back(s);
          } else if (!(row>>i)) throw std::runtime_error("Forward observation");
          hit.insert(i);
        }
        if (!in.eof()) throw std::runtime_error("Missing observations");
      }
    }
    std::set<SurfaceFaceKey> original;
    std::set<Id> region;
    std::ifstream wall("../goal_join1/prebl.csv");
    std::string line;
    std::getline(wall,line);
    while (std::getline(wall,line)) {
      std::replace(line.begin(),line.end(),',',' ');
      std::istringstream row(line);
      SurfaceFaceKey key;
      size_t i;
      if (!(row>>i>>key[0]>>key[1]>>key[2]) || i!=original.size()) throw std::runtime_error("Wall order");
      std::sort(key.begin(),key.end());
      original.insert(key);
      if (hit.count(i)) region.insert(key.begin(),key.end());
    }
    if (!wall.eof() || hit.size()!=17 || samples.size()!=96 || original.size()!=168044)
      throw std::runtime_error("Check the witness archive");
    CoreOptions opts;
    opts.surface_splits=opts.distance_error_cut=opts.surface_hausd_aniso=opts.cap_repair=true;
    opts.min_euclidean_tet_ratio=1./(50*5);
    opts.cad_wall=CADWallStage::Close;
    auto& cells=base.working;
    Mesh mesh(cells,false,opts);
    IdSequence ids(Id(1)<<40),new_cells(Id(1)<<40);
    PassStats stats;
    stats.report=true;
    const auto fixed=geometry.ResidentBytes()+Mesh::PatchReserveBytes()+SU2Native3D::OwnedStorageBytes(cells);
    const auto per=Mesh::BytesPerCell+Mesh::SurfaceArrayBytes(1,true)+sizeof(Owned::value_type)+4*sizeof(void*);
    const auto admission=AdmittedContactPass(modeled,fixed,per);
    if (admission.cell_limit<=cells.size() || admission.peak_bytes>modeled)
      throw std::runtime_error("Insufficient replay room");
    geometry.SetCallerBytes(SU2Native3D::OwnedStorageBytes(cells)+admission.contact_bytes);
    LocalContactIndex index(mesh,ContactFreshLimit,&stats.surface);
    ContactContext contact{index,nullptr};
    std::ofstream edits("edits.csv"),done("working.csv");
    for (auto out : {&edits,&done}) {
      out->exceptions(std::ios::failbit|std::ios::badbit);
      *out<<std::setprecision(17);
    }
    edits<<"round,a,b,before,after,operation,refusal\n";
    done<<"round,a,b,c,forward,inverse\n";
    struct Row {
      SurfaceFace face;
      Face v;
      Slot cell;
      double tol;
    };
    struct Offer {
      SurfaceEdge key;
      Edge e;
      size_t a,b,first;
      double before,after;
    };
    const auto ratio=[](const Sample& s,const Tri& p) {
      return std::sqrt(SU2NativeCAD::PointToTriangleDistSq(s.p,p[0],p[1],p[2]))/s.tol;
    };
    const auto start=MPI_Wtime();
    for (unsigned round=0;;++round) {
      std::vector<Row> rows;
      std::vector<Tri> tris;
      std::vector<double> limits;
      std::map<SurfaceEdge,std::vector<size_t>> adjacent;
      size_t wall_count=0;
      auto edge=[](Id a, Id b){return SurfaceEdge{std::min(a,b),std::max(a,b)};};
      for (const auto parent:mesh.PhysicalFaces()) {
        const auto f=mesh.SurfaceFaceAt(parent);
        if (geometry.CADFaceForFacet(f.facet)<0) continue;
        ++wall_count;
        auto key=f.v;
        std::sort(key.begin(),key.end());
        if (original.count(key) && std::none_of(key.begin(),key.end(),[&](Id p){return region.count(p);})) continue;
        const auto v=OrientedFace(mesh.Cells()[parent.cell].vertices,parent.face);
        for (unsigned j=0;j<3;++j) adjacent[edge(f.v[j],f.v[(j+1)%3])].push_back(rows.size());
        rows.push_back({f,v,parent.cell,geometry.Tolerance(f.facet)});
        limits.push_back(rows.back().tol);
        tris.push_back({mesh.Points()[v[0]].node.p,mesh.Points()[v[1]].node.p,mesh.Points()[v[2]].node.p});
      }
      if (!round && wall_count!=original.size()) throw std::runtime_error("Wrong wall");
      base.wall_faces=wall_count;
      auto scan=[&] {
        ::values.clear();
        const auto cert=cad.CertifyHausdorff(tris,limits,.005,0.,&active,&tolerances,MPI_COMM_SELF);
        if (cert.failed_projections || ::values.size()!=tris.size()) throw std::runtime_error("Missing projection");
        return ::values;
      };
      auto error=scan();
      std::vector<double> rev(rows.size());
      size_t nf=0,ni=0;
      double mf=0,mi=0;
      for (const auto& s:samples) {
        size_t closest=0;
        double best=std::numeric_limits<double>::infinity();
        for (size_t i=0;i<rows.size();++i) {
          const double d=ratio(s,tris[i]);
          if (d<best) {closest=i;best=d;}
        }
        rev[closest]=std::max(rev[closest],best);
        ni+=best>1;
        mi=std::max(mi,best*s.tol);
      }
      std::set<SurfaceEdge> queue;
      for (size_t i=0;i<rows.size();++i) {
        const auto key=rows[i].face.v;
        nf+=error[i]>rows[i].tol;
        mf=std::max(mf,error[i]);
        error[i]/=rows[i].tol;
        done<<round<<','<<key[0]<<','<<key[1]<<','<<key[2]<<','<<error[i]<<','<<rev[i]<<'\n';
        error[i]=std::max(error[i],rev[i]);
        if (error[i]>1)
          for (int j=0;j<3;++j) queue.insert(edge(key[j],key[(j+1)%3]));
      }
      std::cout<<std::setprecision(17)<<"live step="<<round<<" wall="<<wall_count<<" local="<<rows.size()
               <<" forward="<<nf<<" inverse="<<ni<<" max_f="<<mf<<" max_i="<<mi<<" time="<<MPI_Wtime()-start<<std::endl;
      if (!round && (nf!=12 || ni!=96 || mf!=0.065825064942872949 ||
                     std::abs(mi-.09415223529549327)>1e-11)) throw std::runtime_error("Wrong archived witnesses");
      if (queue.empty() || round==40) break;
      // Include both parents, all four children and the unchanged local surroundings in the comparison.
      std::vector<Offer> trial;
      for (const auto key:queue) {
        const auto& group=adjacent.at(key);
        if (group.size()!=2) continue;
        const size_t a=group[0],b=group[1];
        Edge e{};
        const auto& row=rows[a];
        for (int j=0;j<2;++j)
          e[j]=row.v[std::find(row.face.v.begin(),row.face.v.end(),key[j])-row.face.v.begin()];
        const auto p=mesh.Points()[e[0]].node,q=mesh.Points()[e[1]].node;
        const double before=std::max(error[a],error[b]);
        if (std::hypot(p.p.x-q.p.x,p.p.y-q.p.y,p.p.z-q.p.z)<2*geometry.Limit() ||
            mesh.DistanceMetricTooShort(e,stats)) {
          edits<<round<<','<<key[0]<<','<<key[1]<<','<<before<<",,floor,0\n";
          continue;
        }
        const auto proposal=geometry.Place({p,q},{row.face,rows[b].face},ids.Peek());
        if (!proposal.Accepted()) {
          edits<<round<<','<<key[0]<<','<<key[1]<<','<<before<<",,place,"<<int(proposal.refusal)<<'\n';
          continue;
        }
        trial.push_back({key,e,a,b,tris.size(),before,0.});
        for (auto i:group) for (auto id:key) {
          Tri child=tris[i];
          const auto& v=rows[i].face.v;
          child[std::find(v.begin(),v.end(),id)-v.begin()]=proposal.point.node.p;
          tris.push_back(child);
          limits.push_back(rows[i].tol);
        }
      }
      if (trial.empty()) break;
      const auto predicted=scan();
      for (auto& offer:trial) {
        for (size_t j=offer.first;j<offer.first+4;++j)
          offer.after=std::max(offer.after,predicted[j]/limits[j]);
        for (const auto& s:samples) {
          const double old=std::min(ratio(s,tris[offer.a]),ratio(s,tris[offer.b]));
          double best=std::numeric_limits<double>::infinity();
          for (size_t i=0;i<rows.size();++i)
            if (i!=offer.a && i!=offer.b) best=std::min(best,ratio(s,tris[i]));
          if (best<old) continue;
          for (size_t j=offer.first;j<offer.first+4;++j) best=std::min(best,ratio(s,tris[j]));
          offer.after=std::max(offer.after,best);
        }
      }
      std::sort(trial.begin(),trial.end(),[](const auto& x,const auto& y) {
        return std::make_tuple(-x.before,x.after,x.key)<std::make_tuple(-y.before,y.after,y.key);
      });
      bool changed=false;
      for (const auto& offer:trial) {
        edits<<round<<','<<offer.key[0]<<','<<offer.key[1]<<','<<offer.before<<','<<offer.after;
        if (!(offer.after<offer.before)) {
          edits<<",gain,0\n";
          continue;
        }
        const auto result=mesh.SplitSurface(offer.e,rows[offer.a].cell,geometry,ids,++mesh.sweep_,admission.cell_limit,
                                            stats.surface,false,true,nullptr,HandoverMetricEdge,&contact);
        edits<<",split,"<<int(result)<<std::endl;
        if (result==SurfaceRefusal::None) {
          for (auto i:{offer.a,offer.b}) region.insert(rows[i].face.v.begin(),rows[i].face.v.end());
          changed=true;
          break;
        }
      }
      if (!changed) break;
    }
    edits.close();
    done.close();
    mesh.Check();
    std::vector<SurfaceFace> skin;
    for (auto face:mesh.PhysicalFaces()) skin.push_back(mesh.SurfaceFaceAt(face));
    geometry.CheckSeam(geometry.GatherEdits(skin));
    mesh.WriteBack(cells,new_cells);
