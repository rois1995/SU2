struct EdgeMark {
  unsigned n=0;
  bool active=false,blocked=false;
};
struct Stacks {
  std::vector<Row> left,right;
  std::vector<Trio> edges;
  unsigned edge_count=0,level=0;
  void begin(const WallSurfaceMesh& wall) {
    std::map<std::array<unsigned,2>,unsigned> keys;
    for(const auto& f:wall.triangles) {
      Trio t{};
      for(unsigned i=0;i<3;++i) {
        const auto j=next(i);
        t[i]=keys.emplace(std::array<unsigned,2>{std::min(f[i],f[j]),std::max(f[i],f[j])},keys.size()).first->second;
      }
      edges.push_back(t);
    }
    edge_count=keys.size();
    left.resize(edges.size()); right.resize(edges.size());
  }
  std::vector<unsigned> seen;
  void start(const WallSurfaceMesh& wall,int k) {
    if(k==1) begin(wall);
    if(edges.size()!=wall.triangles.size() || k!=int(++level)) throw std::logic_error("Layer order");
    auto& rows=k%2?left:right;
    std::fill(rows.begin(),rows.end(),Row{});
    seen.assign(rows.size(),0);
  }
  void add(unsigned f,const int* labels,const Tetrahedron& tet,const std::array<Tensor,4>& field,MetricMeasures shape,double L) {
    Row& r=(level%2?left:right).at(f);
    unsigned& count=seen.at(f);
    ++count;
    if(count>3 || labels[3]>2 || labels[0]!=0 || labels[1]!=1 || labels[2]!=2) {
      r.full=false;
      return;
    }
    const unsigned i=labels[3];
    if(count==1) for(unsigned j=0;j<3;++j) r.p[j]={tet[j],field[j]};
    r.p[3+i]={tet[3],field[3]};
    if(count==1) r.earlier=1u<<i;
    if(count==2 && !(r.earlier&(1u<<next(i)))) r.earlier|=1u<<i;
    r.bad+=shape.mean_ratio<MinimumMeanRatio || shape.minimum_scaled_jacobian<MinimumScaledJacobian || L>MaximumMetricEdge;
    if(count==3) {
      r.full=true;
      if(level%2==0) for(unsigned j=0;j<3;++j) std::swap(r.p[j],r.p[j+3]);
      for(unsigned j=0;j<3;++j) r.p[6+j]=middle(r.p[3+j],r.p[3+next(j)]);
    }
  }

  void finish(const WallSurfaceMesh& wall,const BLWallFrame& frame) {
    if(level%2) return;
    std::vector<EdgeMark> marks(edge_count);
    unsigned total=0,eligible=0,candidate=0;
    for(unsigned f=0;f<edges.size();++f) {
      const auto& a=left[f]; const auto& b=right[f];
      if(!a.full || !b.full) continue;
      for(unsigned i=0;i<3;++i) if(Norm(Sub(a.p[3+i].x,b.p[3+i].x))!=0.)
        throw std::logic_error("Mismatch at middle section");
      total+=a.bad+b.bad;
      const auto mask=a.Long(false)|b.Long(true);
      for(unsigned i=0;i<3;++i) {
        auto& m=marks[edges[f][i]];
        if(++m.n>2) throw std::logic_error("Nonmanifold edge");
        if(mask&(1u<<i)) m.active=true;
      }
    }
    for(auto& m:marks) {
      candidate+=m.active;
      m.active=m.active && m.n==2;
      eligible+=m.active;
    }
    struct Plan { Trial trial; unsigned mask=8,hub=3; };
    std::vector<Plan> plans(edges.size());
    unsigned pass=0,removed=0;
    std::array<unsigned,4> rejected{};
    for(;;) {
      ++pass;
      bool changed=false;
      for(unsigned f=0;f<edges.size();++f) {
        auto& record=plans[f];
        auto& a=left[f]; auto& b=right[f];
        if(!a.full || !b.full) continue;
        unsigned mask=0;
        for(unsigned i=0;i<3;++i) mask|=unsigned(marks[edges[f][i]].active)<<i;
        if(record.mask==mask) continue;
        record.mask=mask;
        if(!mask) continue;
        const auto& tri=wall.triangles[f];
        const double h=level==2?(frame.h0_loc[tri[0]]+frame.h0_loc[tri[1]]+frame.h0_loc[tri[2]])/3.:0.;
        record.trial=choose(a,b,mask,h,record.hub);
        if(!record.trial.valid()) {
          for(unsigned i=0;i<4;++i) rejected[i]+=bool(record.trial.reason&(1u<<i));
          for(unsigned e:edges[f]) if(marks[e].active) marks[e].blocked=true;
        }
      }
      for(auto& m:marks) if(m.active && m.blocked) {m.active=false;changed=true;++removed;}
      if(!changed) break;
    }
    unsigned recovered=0,add=0,edits=0,uses=0;
    double hmin=1,hmax=1,load=0.;
    for(unsigned f=0;f<edges.size();++f) {
      if(!left[f].full || !right[f].full) continue;
      const auto& plan=plans[f];
      if(!plan.mask) continue;
      if(!plan.trial.valid() || !(plan.mask&(1u<<plan.hub))) throw std::logic_error("Invalid pair");
      for(unsigned i=0;i<3;++i) {
        if(bool(plan.mask&(1u<<i))!=marks[edges[f][i]].active) throw std::logic_error("Split disagreement");
        uses+=marks[edges[f][i]].active;
      }
      ++edits;
      recovered+=left[f].bad+right[f].bad;
      add+=plan.trial.cells-6;
      hmin=std::min(hmin,plan.trial.ratio);
      hmax=std::max(hmax,plan.trial.ratio);
      load=std::max(load,plan.trial.load);
    }
    if(uses!=2*(eligible-removed)) throw std::logic_error("Missing adjacent fan");
    std::cout<<"PAIRED layer="<<level<<" old="<<total<<" long="<<candidate<<" interior="<<eligible
             <<" passes="<<pass<<" sign="<<rejected[0]<<" shape="<<rejected[1]<<" length="<<rejected[2]
             <<" height="<<rejected[3]<<" points="<<(eligible-removed)<<" panels="<<edits<<" extra="<<add
             <<" recovered="<<recovered<<" hmin="<<hmin<<" hmax="<<hmax<<" load="<<load<<std::endl;
  }
};
static Stacks stacks;
